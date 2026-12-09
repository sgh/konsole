/*
    SPDX-FileCopyrightText: 2020 Lukasz Kotula <lukasz.kotula@gmx.com>

    SPDX-License-Identifier: GPL-2.0-or-later
*/

// Own
#include "ScreenTest.h"

// Qt
#include <QString>
#include <QRandomGenerator>
#include <QTest>

#include "../RingVector.h"
#include "../history/compact/CompactHistoryType.h"

using namespace Konsole;

void ScreenTest::doLargeScreenCopyVerification(const QString &putToScreen, const QString &expectedSelection)
{
    Screen screen(largeScreenLines, largeScreenColumns);

    for (const auto &lineCharacter : putToScreen) {
        screen.displayCharacter(lineCharacter.toLatin1());
    }

    screen.setSelectionStart(0, 0, false);
    screen.setSelectionEnd(largeScreenColumns, 0, false);
    QCOMPARE(screen.selectedText(Screen::PlainText), expectedSelection);
}

void ScreenTest::testLargeScreenCopyShortLine()
{
    const QString putToScreen = QStringLiteral("0123456789abcde");
    const QString expectedSelection = QStringLiteral("0123456789abcde\n");
    doLargeScreenCopyVerification(putToScreen, expectedSelection);
}

void ScreenTest::testBlockSelection()
{
    Screen screen(largeScreenLines, largeScreenColumns);

    const QString reallyBigTextForReflow = QStringLiteral("abcd efgh ijkl mnop qrst uvxz ABCD EFGH IJKL MNOP QRST UVXZ");

    for (const QChar &c : reallyBigTextForReflow) {
        screen.displayCharacter(c.toLatin1());
    }

    // this breaks the lines in `abcd efgh `
    // reflowing everything to the lines below.
    screen.setReflowLines(true);

    // reflow does not reflows cursor line, so let's move it a bit down.
    screen.cursorDown(1);
    screen.resizeImage(largeScreenLines, 10);

    // True here means block selection.
    screen.setSelectionStart(0, 0, true);
    screen.setSelectionEnd(3, 1, false);

    // after the resize, the string should be:
    // abcd efgh
    // ijkl mnop
    // ...
    // I'm selecting the first two lines of the first column of strings,
    // so, abcd ijkl.
    QCOMPARE(screen.selectedText(Screen::PlainText), QStringLiteral("abcd ijkl"));
}

void ScreenTest::testCJKBlockSelection()
{
    Screen screen(largeScreenLines, largeScreenColumns);

    const QString reallyBigTextForReflow = QStringLiteral(
        // Precomposed Hangul (NFC, each syllable block is a codepoint)
        "챠트 피면 술컵"
        "01234567890123"
        " 도 유효작    "
        "01234567890123"
        // Decomposed Hangul (NFD, syllables are made of several jamos)
        "챠트 피면 술컵"
        "01234567890123"
        " 도 유효작    "
        // Iroha (a pangrammic Japanese poem)
        "いろはにほへと"
        "01234567890123"
        " ちりぬるを   "
        "01234567890123"
        "わかよたれそ  "
        "01234567890123"
        " つねならむ   "
        "01234567890123"
        "うゐのおくやま"
        "01234567890123"
        " けふこえて   "
        "01234567890123"
        "あさきゆめみし"
        "01234567890123"
        "ゑひもせす");

    for (const QChar &c : reallyBigTextForReflow) {
        screen.displayCharacter(c.unicode());
    }

    // this breaks the text so it looks like above
    screen.setReflowLines(true);

    // reflow does not reflows cursor line, so let's move it a bit down.
    screen.cursorDown(1);
    screen.resizeImage(32, 14);

    // True here means block selection.
    screen.setSelectionStart(2, 0, true);
    screen.setSelectionEnd(6, 15, false);

    // Do a block selection and compare the result to a known good result
    QCOMPARE(screen.selectedText(Screen::PlainText),
             QStringLiteral("\uD2B8 \uD53C 23456  \uC720\uD6A8 23456 \u1110\u1173 \u1111\u1175 23456  \u110B\u1172\u1112\u116D \u308D\u306F\u306B 23456 "
                            "\u308A\u306C 23456 \u304B\u3088\u305F 23456 \u306D\u306A 23456 \u3090\u306E\u304A"));
}

void ScreenTest::testLargeScreenCopyEmptyLine()
{
    const QString putToScreen;
    const QString expectedSelection = QStringLiteral("\n");

    doLargeScreenCopyVerification(putToScreen, expectedSelection);
}

void ScreenTest::testLargeScreenCopyLongLine()
{
    QString putToScreen;

    // Make the line longer than screen size (1300 characters)
    for (int i = 0; i < 130; ++i) {
        putToScreen.append(QStringLiteral("0123456789"));
    }
    const QString expectedSelection = putToScreen.left(1200);

    doLargeScreenCopyVerification(putToScreen, expectedSelection);
}

void ScreenTest::doComparePosition(Screen *screen, int y, int x)
{
    QCOMPARE(screen->getCursorY(), y);
    QCOMPARE(screen->getCursorX(), x);
}

// Test: setCursorYX, setCursorX, setCursorY, cursorDown, cursorUp,
// cursorRight, cursorLeft, cursorNextLine and cursorPreviousLine
void ScreenTest::testCursorPosition()
{
    Screen *screen = new Screen(largeScreenLines, largeScreenColumns);

    // setCursorYX will test setCursorX and setCursorY too
    screen->setCursorYX(6, 6);
    doComparePosition(screen, 5, 5);

    screen->setCursorYX(2147483647, 2147483647);
    doComparePosition(screen, largeScreenLines - 1, largeScreenColumns - 1);

    screen->setCursorYX(-1, -1);
    doComparePosition(screen, 0, 0);

    screen->setCursorYX(0, 0);
    doComparePosition(screen, 0, 0);

    screen->setCursorYX(1, 1);
    doComparePosition(screen, 0, 0);

    screen->cursorDown(2147483647);
    doComparePosition(screen, largeScreenLines - 1, 0);

    screen->cursorUp(2147483647);
    doComparePosition(screen, 0, 0);

    screen->cursorDown(4);
    doComparePosition(screen, 4, 0);

    screen->cursorDown(-1);
    doComparePosition(screen, 5, 0);

    screen->cursorDown(0);
    doComparePosition(screen, 6, 0);

    screen->cursorUp(0);
    doComparePosition(screen, 5, 0);

    screen->cursorUp(-1);
    doComparePosition(screen, 4, 0);

    screen->cursorUp(4);
    doComparePosition(screen, 0, 0);

    screen->cursorRight(-1);
    doComparePosition(screen, 0, 1);

    screen->cursorRight(3);
    doComparePosition(screen, 0, 4);

    screen->cursorRight(0);
    doComparePosition(screen, 0, 5);

    screen->cursorLeft(0);
    doComparePosition(screen, 0, 4);

    screen->cursorLeft(2);
    doComparePosition(screen, 0, 2);

    screen->cursorLeft(-1);
    doComparePosition(screen, 0, 1);

    screen->cursorRight(2147483647);
    doComparePosition(screen, 0, largeScreenColumns - 1);

    screen->cursorLeft(2147483647);
    doComparePosition(screen, 0, 0);

    screen->cursorNextLine(4);
    doComparePosition(screen, 4, 0);

    screen->cursorNextLine(-1);
    doComparePosition(screen, 5, 0);

    screen->cursorNextLine(0);
    doComparePosition(screen, 6, 0);

    screen->cursorPreviousLine(0);
    doComparePosition(screen, 5, 0);

    screen->cursorPreviousLine(2);
    doComparePosition(screen, 3, 0);

    screen->cursorPreviousLine(-1);
    doComparePosition(screen, 2, 0);

    screen->cursorPreviousLine(2147483647);
    doComparePosition(screen, 0, 0);

    screen->cursorNextLine(2147483647);
    doComparePosition(screen, largeScreenLines - 1, 0);

    delete screen;
}

// displayAsciiRun() and displayCharacters() must give the same result as calling displayCharacter()
// for each character: when wrapping into history, with wrapping disabled, on
// double-width lines, when overwriting a selection and when ignoring wcwidth.
void ScreenTest::testDisplayCharacters()
{
    // Characters that are written directly and ones that need
    // displayCharacter(): wide, combining, Brahmic, emoji, Hangul, ...
    const uint special[] =
        {0xA0, 0xAD, 0xE9, 0x3B1, 0x416, 0x4E2D, 0x301, 0x903, 0x915, 0x93F, 0x1CE1, 0x1100, 0x1161, 0xAC00, 0x200D, 0xFE0F, 0x1F600, 0x2764, 0x4DC0};
    QRandomGenerator rng(4711);
    for (int iteration = 0; iteration < 2000; ++iteration) {
        const int lines = rng.bounded(2, 8);
        const int columns = rng.bounded(1, 30);
        const int option = rng.bounded(5);
        const int x = rng.bounded(columns);
        const int y = rng.bounded(lines);
        Screen a(lines, columns);
        Screen b(lines, columns);
        for (Screen *s : {&a, &b}) {
            s->setScroll(CompactHistoryType(lines));
            s->setCursorYX(y + 1, x + 1);
            if (option == 1) {
                s->resetMode(MODE_Wrap);
            } else if (option == 2) {
                s->setLineProperty(LINE_DOUBLEWIDTH, true);
            } else if (option == 3) {
                s->setSelectionStart(0, y, false);
                s->setSelectionEnd(columns - 1, y, false);
            } else if (option == 4) {
                s->setIgnoreWcWidth(true);
            }
        }

        // Two runs in different colors, so the second one may start at a pending
        // wrap and overwrites cells. repeatChars() checks the last drawn character.
        for (int run = 0; run < 2; ++run) {
            const bool onlyAscii = rng.bounded(2);
            QVector<uint> text(rng.bounded(2 * lines * columns));
            for (uint &c : text) {
                c = onlyAscii || rng.bounded(4) ? rng.bounded(0x20, 0x7F) : special[rng.bounded(int(std::size(special)))];
            }
            for (Screen *s : {&a, &b}) {
                s->setForeColor(COLOR_SPACE_SYSTEM, run);
            }
            if (onlyAscii) {
                a.displayAsciiRun(text.constData(), text.size());
            } else {
                a.displayCharacters(text.constData(), text.size());
            }
            for (uint c : std::as_const(text)) {
                b.displayCharacter(c);
            }
            a.repeatChars(1);
            b.repeatChars(1);
        }

        QCOMPARE(a.getCursorX(), b.getCursorX());
        QCOMPARE(a.getCursorY(), b.getCursorY());
        QCOMPARE(a.getHistLines(), b.getHistLines());
        QCOMPARE(a.selectedText(Screen::PlainText), b.selectedText(Screen::PlainText));
        const int total = a.getHistLines() + lines;
        QVector<Character> imageA(total * columns);
        QVector<Character> imageB(total * columns);
        a.getImage(imageA.data(), imageA.size(), 0, total - 1);
        b.getImage(imageB.data(), imageB.size(), 0, total - 1);
        for (int i = 0; i < imageA.size(); ++i) {
            QVERIFY(imageA[i] == imageB[i] && imageA[i].flags == imageB[i].flags);
        }
        const QVector<LineProperty> propsA = a.getLineProperties(0, total - 1);
        const QVector<LineProperty> propsB = b.getLineProperties(0, total - 1);
        for (int i = 0; i < total; ++i) {
            QCOMPARE(propsA[i].flags.all, propsB[i].flags.all);
            QCOMPARE(propsA[i].length, propsB[i].length);
        }
    }
}

// RingVector::rotate() must match std::rotate() for every range and start offset
void ScreenTest::testRingVectorRotate()
{
    for (size_t size = 1; size <= 7; ++size) {
        for (size_t offset = 0; offset < size; ++offset) {
            for (size_t first = 0; first < size; ++first) {
                for (size_t middle = first; middle <= size; ++middle) {
                    for (size_t last = middle; last <= size; ++last) {
                        RingVector<int> ring(size);
                        std::vector<int> expected(size);
                        for (size_t i = 0; i < size; ++i) {
                            ring[i] = expected[i] = int(i);
                        }
                        ring.rotate(0, offset, size);
                        std::rotate(expected.begin(), expected.begin() + offset, expected.end());

                        ring.rotate(first, middle, last);
                        std::rotate(expected.begin() + first, expected.begin() + middle, expected.begin() + last);
                        for (size_t i = 0; i < size; ++i) {
                            QCOMPARE(ring[i], expected[i]);
                        }
                    }
                }
            }
        }
    }
}

// Scrolling the whole screen must not take time proportional to its height
void ScreenTest::benchmarkScroll()
{
    Screen screen(200, 80);
    screen.setCursorYX(200, 1);
    QBENCHMARK {
        for (int i = 0; i < 100000; ++i) {
            screen.index();
        }
    }
}

QTEST_GUILESS_MAIN(ScreenTest)

#include "moc_ScreenTest.cpp"
