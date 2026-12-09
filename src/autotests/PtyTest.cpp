/*
    SPDX-FileCopyrightText: 2008 Robert Knight <robertknight@gmail.com>

    SPDX-License-Identifier: GPL-2.0-or-later
*/

// Own
#include "PtyTest.h"

// Qt
#include <QSize>
#include <QStringList>
#include <QTest>

using namespace Konsole;

void PtyTest::init()
{
}

void PtyTest::cleanup()
{
}

void PtyTest::testFlowControl()
{
    Pty pty;
    const bool input = true;
    pty.setFlowControlEnabled(input);
    const bool output = pty.flowControlEnabled();
    QCOMPARE(output, input);
}

void PtyTest::testEraseChar()
{
    Pty pty;
    const char input = 'x';
    pty.setEraseChar(input);
    const char output = pty.eraseChar();
    QCOMPARE(output, input);
}

void PtyTest::testUseUtmp()
{
    Pty pty;
    const bool input = true;
    pty.setUseUtmp(input);
    const bool output = pty.isUseUtmp();
    QCOMPARE(output, input);
}

void PtyTest::testWindowSize()
{
    Pty pty;
    QSize input(80, 40);
    QSize pxInput(80 * 8, 40 * 16);
    pty.setWindowSize(input.width(), input.height(), pxInput.width(), pxInput.height());
    QSize output = pty.windowSize();
    QCOMPARE(output, input);
    QSize pxOutput = pty.pixelSize();
    QCOMPARE(pxOutput, pxInput);
}

void PtyTest::testRunProgram()
{
    Pty pty;
    QString program = QStringLiteral("sh");
    QStringList arguments;
    arguments << program;
    QStringList environments;
    const int result = pty.start(program, arguments, environments);

    QCOMPARE(result, 0);
    // FIXME: This often fails on multiple CIs
    // auto fpg = pty.foregroundProcessGroup();
    // auto pid = pty.processId();
    //  Actual   (fpg): 100000; Expected (pid): 28534
    //  Actual   (fpg): 0; Expected (pid): 3487
    // QSKIP("This often fails on multiple CIs", SkipSingle);
    //QCOMPARE(fpg, pid);
    pty.close();
}

// Stream a large amount of output through a real pty and make sure no data is
// lost or reordered.
void PtyTest::testLargeOutput()
{
    constexpr qsizetype size = 64 * 1024 * 1024;

    Pty pty;
    qsizetype received = 0;
    bool valid = true;
    connect(&pty, &Pty::receivedData, this, [&](const char *buffer, int length) {
        // The output is "0123456789" repeated, verify each byte is where it belongs
        for (int i = 0; i < length && valid; ++i) {
            valid = buffer[i] == char('0' + (received + i) % 10);
        }
        received += length;
    });

    const QString script = QStringLiteral("yes 0123456789 | tr -d '\\n' | head -c %1; sleep 1").arg(size);
    QCOMPARE(pty.start(QStringLiteral("sh"), {QStringLiteral("-c"), script}, {}), 0);

    QTRY_VERIFY_WITH_TIMEOUT(received >= size || !valid, 60000);
    QVERIFY2(valid, qPrintable(QStringLiteral("unexpected data after %1 bytes").arg(received)));
    QCOMPARE(received, size);
    pty.close();
}

QTEST_GUILESS_MAIN(PtyTest)

#include "moc_PtyTest.cpp"
