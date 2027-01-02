/*
   SPDX-FileCopyrightText: 2014-2027 Laurent Montel <montel@kde.org>

   SPDX-License-Identifier: LGPL-2.0-or-later
*/

#include "findbarbasetest.h"

#include "../findbarbase.h"

#include <PimCommon/LineEditWithCompleterNg>
#include <QAbstractItemView>
#include <QCompleter>
#include <QLabel>
#include <QPushButton>
#include <QSignalSpy>
#include <QTest>
#include <QToolButton>

using namespace Qt::Literals::StringLiterals;

namespace
{
class TestFindBar : public WebEngineViewer::FindBarBase
{
public:
    QStringList searches;

protected:
    void searchText(bool backward, bool isAutoSearch) override
    {
        if (!isAutoSearch) {
            searches << (backward ? u"previous"_s : u"next"_s);
        }
    }
};
}

FindBarBaseTest::FindBarBaseTest(QObject *parent)
    : QObject(parent)
{
}

FindBarBaseTest::~FindBarBaseTest() = default;

void FindBarBaseTest::shouldHaveDefaultValue()
{
    WebEngineViewer::FindBarBase bar;
    auto status = bar.findChild<QLabel *>(u"status"_s);
    QVERIFY(status);
    QVERIFY(status->text().isEmpty());

    auto previous = bar.findChild<QPushButton *>(u"findprevious"_s);
    QVERIFY(previous);
    QVERIFY(!previous->isEnabled());

    auto next = bar.findChild<QPushButton *>(u"findnext"_s);
    QVERIFY(next);
    QVERIFY(!next->isEnabled());

    auto close = bar.findChild<QToolButton *>(u"close"_s);
    QVERIFY(close);

    auto lineedit = bar.findChild<PimCommon::LineEditWithCompleterNg *>(u"searchline"_s);
    QVERIFY(lineedit);
    QVERIFY(lineedit->text().isEmpty());
}

void FindBarBaseTest::shouldClearLineWhenClose()
{
#ifdef Q_OS_WIN
    if (qgetenv("KDECI_CANNOT_CREATE_WINDOWS") == "1") {
        QSKIP("KDE CI can't create a window on this platform, skipping some gui tests");
    }
#endif
    WebEngineViewer::FindBarBase bar;
    bar.show();
    bar.activateWindow();
    QSignalSpy spy(&bar, &WebEngineViewer::FindBarBase::hideFindBar);
    QVERIFY(QTest::qWaitForWindowExposed(&bar));
    QVERIFY(bar.isVisible());
    bar.focusAndSetCursor();
    auto lineedit = bar.findChild<PimCommon::LineEditWithCompleterNg *>(u"searchline"_s);
    lineedit->setText(u"FOO"_s);
    QVERIFY(!lineedit->text().isEmpty());
    QVERIFY(lineedit->hasFocus());
    bar.closeBar();
    QVERIFY(lineedit->text().isEmpty());
    QVERIFY(!lineedit->hasFocus());
    QCOMPARE(spy.count(), 1);
}

void FindBarBaseTest::shouldEnableDisableNextPreviousButton()
{
#ifdef Q_OS_WIN
    if (qgetenv("KDECI_CANNOT_CREATE_WINDOWS") == "1") {
        QSKIP("KDE CI can't create a window on this platform, skipping some gui tests");
    }
#endif
    WebEngineViewer::FindBarBase bar;
    bar.show();
    bar.activateWindow();
    QVERIFY(QTest::qWaitForWindowExposed(&bar));
    auto previous = bar.findChild<QPushButton *>(u"findprevious"_s);

    auto next = bar.findChild<QPushButton *>(u"findnext"_s);

    bar.autoSearch(u"FOO"_s);
    QVERIFY(next->isEnabled());
    QVERIFY(previous->isEnabled());

    bar.autoSearch(QString());
    QVERIFY(!next->isEnabled());
    QVERIFY(!previous->isEnabled());
}

void FindBarBaseTest::shouldClearAllWhenShowBar()
{
#ifdef Q_OS_WIN
    if (qgetenv("KDECI_CANNOT_CREATE_WINDOWS") == "1") {
        QSKIP("KDE CI can't create a window on this platform, skipping some gui tests");
    }
#endif
    WebEngineViewer::FindBarBase bar;
    bar.show();
    QVERIFY(QTest::qWaitForWindowExposed(&bar));
    auto status = bar.findChild<QLabel *>(u"status"_s);
    status->setText(u"FOO"_s);
    bar.closeBar();

    bar.show();
    bar.focusAndSetCursor();
    auto lineedit = bar.findChild<PimCommon::LineEditWithCompleterNg *>(u"searchline"_s);
    QVERIFY(lineedit->hasFocus());
    QVERIFY(status->text().isEmpty());
}

void FindBarBaseTest::shouldSearchOnceWhenPressingReturn_data()
{
    QTest::addColumn<Qt::Key>("key");
    QTest::addColumn<Qt::KeyboardModifiers>("modifiers");
    QTest::addColumn<QString>("typedText");
    QTest::addColumn<bool>("completionPopup");
    QTest::addColumn<QStringList>("expectedSearches");

    const QStringList next{u"next"_s};
    const QStringList previous{u"previous"_s};
    const Qt::KeyboardModifiers noModifier = Qt::NoModifier;
    const Qt::KeyboardModifiers shift = Qt::ShiftModifier;
    const Qt::KeyboardModifiers keypad = Qt::KeypadModifier;

    QTest::newRow("return") << Qt::Key_Return << noModifier << u"foo"_s << false << next;
    QTest::newRow("shift-return") << Qt::Key_Return << shift << u"foo"_s << false << previous;
    QTest::newRow("keypad-enter") << Qt::Key_Enter << keypad << u"foo"_s << false << next;
    QTest::newRow("shift-keypad-enter") << Qt::Key_Enter << (shift | keypad) << u"foo"_s << false << previous;
    QTest::newRow("return-with-popup") << Qt::Key_Return << noModifier << u"hel"_s << true << next;
    QTest::newRow("shift-return-with-popup") << Qt::Key_Return << shift << u"hel"_s << true << previous;
    QTest::newRow("return-empty-text") << Qt::Key_Return << noModifier << QString() << false << QStringList();
}

void FindBarBaseTest::shouldSearchOnceWhenPressingReturn()
{
#ifdef Q_OS_WIN
    if (qgetenv("KDECI_CANNOT_CREATE_WINDOWS") == "1") {
        QSKIP("KDE CI can't create a window on this platform, skipping some gui tests");
    }
#endif
    QFETCH(const Qt::Key, key);
    QFETCH(const Qt::KeyboardModifiers, modifiers);
    QFETCH(const QString, typedText);
    QFETCH(const bool, completionPopup);
    QFETCH(const QStringList, expectedSearches);

    // Given a focused find bar with "hello" in its completion history
    TestFindBar bar;
    bar.setText(u"hello"_s);
    bar.show();
    bar.activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(&bar));
    bar.focusAndSetCursor();
    auto lineedit = bar.findChild<PimCommon::LineEditWithCompleterNg *>(u"searchline"_s);
    lineedit->clear();
    QTest::keyClicks(lineedit, typedText);
    QAbstractItemView *popup = lineedit->completer()->popup();
    QTRY_COMPARE(popup->isVisible(), completionPopup);

    // When
    QTest::keyClick(completionPopup ? static_cast<QWidget *>(popup) : lineedit, key, modifiers);

    // Then
    QCOMPARE(bar.searches, expectedSearches);
}

QTEST_MAIN(FindBarBaseTest)

#include "moc_findbarbasetest.cpp"
