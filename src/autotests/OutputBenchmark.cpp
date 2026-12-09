/*
    SPDX-License-Identifier: GPL-2.0-or-later

    Throughput benchmark for the "cat a big file" path:
    raw bytes -> Vt102Emulation (decode + parse) -> Screen -> history.

    throughput() feeds the emulation directly in 4 KiB pieces, ptyThroughput()
    runs cat in a real pty, so it includes reading from the pty and the event
    loop (but not painting).
*/

#include <QElapsedTimer>
#include <QEventLoop>
#include <QHash>
#include <QTemporaryFile>
#include <QTest>
#include <QTimer>

#include <ctime>

#include "Pty.h"
#include "Screen.h"
#include "Vt102Emulation.h"
#include "history/HistoryTypeFile.h"
#include "history/HistoryTypeNone.h"
#include "history/compact/CompactHistoryType.h"

using namespace Konsole;

class OutputBenchmark : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void throughput_data();
    void throughput();
    void ptyThroughput_data();
    void ptyThroughput();
};

static QByteArray makeAscii(qsizetype size)
{
    QByteArray line;
    QByteArray out;
    out.reserve(size + 200);
    int n = 0;
    while (out.size() < size) {
        line = "line " + QByteArray::number(n) + ": ";
        const int len = 20 + (n * 37) % 100; // lines 20..120 wide, some wrap at 80 cols
        while (line.size() < len) {
            line += char('a' + (line.size() + n) % 26);
            if (line.size() % 7 == 0)
                line += ' ';
        }
        out += line + "\r\n";
        n++;
    }
    return out;
}

static QByteArray makeColored(qsizetype size)
{
    QByteArray out;
    out.reserve(size + 200);
    int n = 0;
    while (out.size() < size) {
        out += "\x1b[3" + QByteArray::number(n % 8) + "mword" + QByteArray::number(n) + "\x1b[0m ";
        if (n % 10 == 9)
            out += "\r\n";
        n++;
    }
    return out;
}

static QByteArray makeUtf8(qsizetype size)
{
    QByteArray out;
    const QByteArray chunk = QStringLiteral("Grüße, ÆØÅ æøå — ελληνικά кириллица 日本語テキスト\r\n").toUtf8();
    while (out.size() < size)
        out += chunk;
    return out;
}

void OutputBenchmark::throughput_data()
{
    QTest::addColumn<QByteArray>("kind");
    QTest::addColumn<int>("columns");
    QTest::addColumn<int>("history"); // -1 = unlimited (file), 0 = none, >0 compact

    QTest::newRow("ascii-80-hist1000") << QByteArray("ascii") << 80 << 1000;
    QTest::newRow("ascii-200-hist1000") << QByteArray("ascii") << 200 << 1000;
    QTest::newRow("ascii-80-hist100000") << QByteArray("ascii") << 80 << 100000;
    QTest::newRow("ascii-80-nohist") << QByteArray("ascii") << 80 << 0;
    QTest::newRow("ascii-80-unlimited") << QByteArray("ascii") << 80 << -1;
    QTest::newRow("color-80-hist1000") << QByteArray("color") << 80 << 1000;
    QTest::newRow("utf8-80-hist1000") << QByteArray("utf8") << 80 << 1000;
}

static const QByteArray &benchmarkData(const QByteArray &kind)
{
    // Generating the data is slow compared to processing it, so cache it between rows
    static QHash<QByteArray, QByteArray> cache;
    const int sizeMb = qEnvironmentVariableIntValue("KONSOLE_BENCH_MB");
    const qsizetype size = qsizetype(sizeMb > 0 ? sizeMb : 256) * 1024 * 1024;
    QByteArray &data = cache[kind];
    if (data.isEmpty()) {
        data = kind == "ascii" ? makeAscii(size) : kind == "color" ? makeColored(size) : makeUtf8(size);
    }
    return data;
}

static void setupEmulation(Vt102Emulation &emu, int columns, int history)
{
    emu.reset();
    emu.setCodec(QByteArrayLiteral("UTF-8"));
    emu.setImageSize(50, columns);
    if (history < 0)
        emu.setHistory(HistoryTypeFile());
    else if (history == 0)
        emu.setHistory(HistoryTypeNone());
    else
        emu.setHistory(CompactHistoryType(history));
}

// CPU time of the calling (GUI) thread
static qint64 cpuNow()
{
    timespec ts;
    clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts);
    return qint64(ts.tv_sec) * 1000000000 + ts.tv_nsec;
}

void OutputBenchmark::throughput()
{
    QFETCH(QByteArray, kind);
    QFETCH(int, columns);
    QFETCH(int, history);

    const QByteArray &data = benchmarkData(kind);
    Vt102Emulation emu;
    setupEmulation(emu, columns, history);

    const qint64 cpuStart = cpuNow();
    QElapsedTimer t;
    t.start();
    // A single read() from a Linux pty returns at most 4 KiB
    constexpr qsizetype chunk = 4096;
    for (qsizetype off = 0; off < data.size(); off += chunk) {
        const int len = int(std::min<qsizetype>(chunk, data.size() - off));
        emu.receiveData(data.constData() + off, len);
    }
    const qint64 ns = t.nsecsElapsed();
    const qint64 cpuNs = cpuNow() - cpuStart;
    const double mb = data.size() / (1024.0 * 1024.0);
    qInfo("%-20s %8.1f MB/s wall  %8.1f MB/s cpu", QTest::currentDataTag(), mb / (ns / 1e9), mb / (cpuNs / 1e9));
}

void OutputBenchmark::ptyThroughput_data()
{
    throughput_data();
}

void OutputBenchmark::ptyThroughput()
{
    QFETCH(QByteArray, kind);
    QFETCH(int, columns);
    QFETCH(int, history);

    const QByteArray &data = benchmarkData(kind);
    QTemporaryFile file;
    QVERIFY(file.open());
    QCOMPARE(file.write(data), data.size());
    file.close();

    Vt102Emulation emu;
    setupEmulation(emu, columns, history);

    Pty pty;
    qsizetype received = 0;
    qint64 chunks = 0;
    QEventLoop loop;
    connect(&pty, &Pty::receivedData, &emu, [&](const char *buffer, int length) {
        emu.receiveData(buffer, length);
        received += length;
        ++chunks;
        if (received >= data.size()) {
            loop.quit();
        }
    });
    QTimer::singleShot(600000, &loop, &QEventLoop::quit);

    // Raw mode: the output arrives exactly as in the file
    const QString script = QStringLiteral("stty raw -echo; exec cat '%1'").arg(file.fileName());
    const qint64 cpuStart = cpuNow();
    QElapsedTimer t;
    t.start();
    QCOMPARE(pty.start(QStringLiteral("sh"), {QStringLiteral("-c"), script}, {}), 0);
    loop.exec();
    const qint64 ns = t.nsecsElapsed();
    const qint64 cpuNs = cpuNow() - cpuStart;
    pty.close();

    QCOMPARE(received, data.size());
    const double mb = data.size() / (1024.0 * 1024.0);
    qInfo("%-20s %8.1f MB/s wall  %8.1f MB/s cpu  %8.1f KiB/read", QTest::currentDataTag(), mb / (ns / 1e9), mb / (cpuNs / 1e9), data.size() / 1024.0 / chunks);
}

QTEST_GUILESS_MAIN(OutputBenchmark)

#include "OutputBenchmark.moc"
