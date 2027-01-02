/*
  SPDX-FileCopyrightText: 2014-2027 Laurent Montel <montel@kde.org>

  SPDX-License-Identifier: GPL-2.0-only
*/

#include "viewertest.h"

#include "messageviewer/viewer.h"
#include "viewer/viewer_p.h"
#include <KActionCollection>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTest>
#include <qtestmouse.h>

using namespace Qt::Literals::StringLiterals;
ViewerTest::ViewerTest()
{
    QStandardPaths::setTestModeEnabled(true);
}

void ViewerTest::shouldHaveDefaultValuesOnCreation()
{
    auto viewer = new MessageViewer::Viewer(nullptr, nullptr, new KActionCollection(this));
    viewer->show();
    QVERIFY(QTest::qWaitForWindowExposed(viewer));

    auto mViewer = viewer->findChild<QWidget *>(u"mViewer"_s);
    QVERIFY(mViewer);
    QCOMPARE(mViewer->isVisible(), true);

    auto sliderContainer = viewer->findChild<QWidget *>(u"slidercontainer"_s);
    QVERIFY(sliderContainer);
    QCOMPARE(sliderContainer->isVisible(), false);

    auto colorBar = viewer->findChild<QWidget *>(u"mColorBar"_s);
    QVERIFY(colorBar);

    auto scandetectionWidget = viewer->findChild<QWidget *>(u"scandetectionwarning"_s);
    QVERIFY(!scandetectionWidget); // loaded on demand

    auto opensavefilefolderwidget = viewer->findChild<QWidget *>(u"opensavefilefolderwidget"_s);
    QVERIFY(!opensavefilefolderwidget); // loaded on demand

    QVERIFY(viewer->toggleFixFontAction());
    QVERIFY(viewer->toggleMimePartTreeAction());
    QVERIFY(viewer->selectAllAction());
    QVERIFY(viewer->copyURLAction());
    QVERIFY(viewer->copyAction());
    QVERIFY(viewer->urlOpenAction());
    QVERIFY(viewer->speakTextAction());
    QVERIFY(viewer->copyImageLocation());
    QVERIFY(viewer->viewSourceAction());
    QVERIFY(viewer->findInMessageAction());
    QVERIFY(viewer->saveAsAction());
    QVERIFY(viewer->saveMessageDisplayFormatAction());
    QVERIFY(viewer->resetMessageDisplayFormatAction());
    QVERIFY(viewer->urlClicked().isEmpty());
    QVERIFY(viewer->imageUrlClicked().isEmpty());
    QCOMPARE(viewer->isFixedFont(), false);
    QVERIFY(viewer->shareServiceUrlMenu());
    delete viewer;
}

static const char s_mail1[] =
    "From: Konqui <konqui@kde.org>\n"
    "To: Friends <friends@kde.org>\n"
    "Date: Sun, 21 Mar 1993 23:56:48 -0800 (PST)\n"
    "Subject: Sample message\n"
    "MIME-Version: 1.0\n"
    "Content-type: text/plain; charset=us-ascii\n"
    "\n"
    "\n"
    "This is a test message.\n"
    "\n";

static const char s_mail2[] =
    "From: David Faure <dfaure@example.com>\n"
    "To: Friends <friends@example.com>\n"
    "Date: Sun, 31 Aug 2016 23:56:48 +0200 (CEST)\n"
    "Subject: Second mail\n"
    "MIME-Version: 1.0\n"
    "Content-type: text/plain; charset=\"us-ascii\"\n"
    "\n"
    "\n"
    "This is the second message.\n"
    "\n";

static std::shared_ptr<KMime::Message> createMsg(const QByteArray &data)
{
    std::shared_ptr<KMime::Message> msgPtr(new KMime::Message());
    msgPtr->setContent(data);
    msgPtr->parse();
    return msgPtr;
}

void ViewerTest::shouldDisplayMessage()
{
    MessageViewer::Viewer viewer(nullptr, nullptr, new KActionCollection(this));
    viewer.setMessage(createMsg(s_mail1), MimeTreeParser::Force);
    // not sure what to check, but at least we check it neither crashes nor hangs
    // TODO: retrieve message text and check it
}

void ViewerTest::shouldSwitchToAnotherMessage()
{
    MessageViewer::Viewer viewer(nullptr, nullptr, new KActionCollection(this));
    viewer.setMessage(createMsg(s_mail1), MimeTreeParser::Force);

    viewer.setMessage(createMsg(s_mail2), MimeTreeParser::Force);
}

static std::shared_ptr<KMime::Message> createMsgWithMailAsOctetStream()
{
    const auto msg = createMsg(
        "From: Konqui <konqui@kde.org>\n"
        "To: Friends <friends@kde.org>\n"
        "Subject: Outer mail\n"
        "MIME-Version: 1.0\n"
        "Content-Type: multipart/mixed; boundary=\"sep\"\n"
        "\n"
        "--sep\n"
        "Content-Type: text/plain\n"
        "\n"
        "See attachment.\n"
        "--sep\n"
        "Content-Type: application/octet-stream; name=\"mail.eml\"\n"
        "Content-Disposition: attachment; filename=\"mail.eml\"\n"
        "Content-Transfer-Encoding: base64\n"
        "\n"
        + QByteArray(s_mail2).toBase64()
        + "\n"
          "--sep--\n");
    // Rendering guesses this type from the data, after the message was parsed. Don't depend on the installed MIME database for that.
    msg->contents().at(1)->contentType()->setMimeType("message/rfc822");
    return msg;
}

void ViewerTest::shouldViewMailSentAsOctetStream()
{
    const auto msg = createMsgWithMailAsOctetStream();
    MessageViewer::Viewer viewer(nullptr, nullptr, new KActionCollection(this));
    viewer.setMessage(msg, MimeTreeParser::Force);

    KMime::Content *part = msg->contents().at(1);
    QVERIFY(!part->bodyAsMessage());

    auto viewerPrivate = viewer.findChild<MessageViewer::ViewerPrivate *>();
    QVERIFY(viewerPrivate);
    QSignalSpy showMessageSpy(&viewer, &MessageViewer::Viewer::showMessage);
    QSignalSpy showReaderSpy(&viewer, &MessageViewer::Viewer::showReader);
    viewerPrivate->attachmentView(part);
    QCOMPARE(showReaderSpy.count(), 0);
    QCOMPARE(showMessageSpy.count(), 1);
    const auto shown = showMessageSpy.at(0).at(0).value<std::shared_ptr<KMime::Message>>();
    QVERIFY(shown);
    QCOMPARE(shown->subject()->asUnicodeString(), u"Second mail"_s);
}

void ViewerTest::shouldShowPartOfMailSentAsOctetStream()
{
    const auto msg = createMsgWithMailAsOctetStream();
    QWidget mainWindow;
    MessageViewer::Viewer viewer(nullptr, &mainWindow, new KActionCollection(this));
    viewer.setMessage(msg, MimeTreeParser::Force);

    // Selecting the part in the MIME tree ends up here
    viewer.setMessagePart(msg->contents().at(1));
    QVERIFY(mainWindow.windowTitle().contains("mail.eml"_L1));
}

QTEST_MAIN(ViewerTest)

#include "moc_viewertest.cpp"
