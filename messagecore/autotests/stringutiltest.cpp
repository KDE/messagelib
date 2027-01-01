/* SPDX-FileCopyrightText: 2009 Thomas McGuire <mcguire@kde.org>

   SPDX-License-Identifier: LGPL-2.0-only OR LGPL-3.0-only OR LicenseRef-KDE-Accepted-LGPL
*/
#include "stringutiltest.h"

#include "../src/utils/stringutil.h"

#include <KMime/Message>
#include <KMime/Types>

#include <QTest>
#include <QUrl>
using namespace MessageCore;
using namespace Qt::Literals::StringLiterals;

QTEST_MAIN(StringUtilTest)
#define lineLength 40

void StringUtilTest::test_SmartQuote()
{
    QFETCH(QString, originalString);
    QFETCH(QString, quotedString);

    QEXPECT_FAIL("hard linebreak", "Currently no way to differentiate between hard and soft line breaks", Continue);
    const QString result = StringUtil::smartQuote(originalString, lineLength);
    const QStringList resultList = result.split(u'\n');
    const QStringList expectedList = quotedString.split(u'\n');
    qDebug() << "result  :" << resultList;
    qDebug() << "expected:" << expectedList;
    QCOMPARE(resultList, expectedList);
    // QCOMPARE( result, quotedString );
}

void StringUtilTest::test_SmartQuote_data()
{
    QTest::addColumn<QString>("originalString");
    QTest::addColumn<QString>("quotedString");

    QTest::newRow("") << ""
                      << "";

    QTest::newRow("1") << "Some short text"
                       << "Some short text";

    //                                                               40
    //                                                               ↓
    QTest::newRow("2") << "Some much longer text that exceeds our limit by far."
                       << "Some much longer text that exceeds our\nlimit by far.";

    QTest::newRow("3") << " Space at start."
                       << " Space at start.";

    //                                                               40
    //                                                               ↓
    QTest::newRow("4") << " Space at start, but also two lines in this long sentence."
                       << " Space at start, but also two lines in\nthis long sentence.";

    QTest::newRow("5") << " Space at start and end. "
                       << " Space at start and end.";

    QTest::newRow("6") << "Space at end of pre-broken line. \n"
                          "Yet another line of text."
                       << "Space at end of pre-broken line.\n"
                          "Yet another line of text.";

    //                                                               40
    //                                                               ↓
    QTest::newRow("7") << "Long long line, followed by another line starting with a space.\n"
                          " Starts with a space."
                       << "Long long line, followed by another line\n"
                          "starting with a space. Starts with a\n"
                          "space.";

    //                                                               40
    //                                                               ↓
    QTest::newRow("8") << "Two lines that don't need to be\nchanged in any way."
                       << "Two lines that don't need to be\nchanged in any way.";

    //                                                               40
    //                                                               ↓
    QTest::newRow("9") << "Many lines.\n"
                          "Only one needs to be broken.\n"
                          "This is the very much too long line that needs to be broken.\n"
                          "This line is ok again."
                       << "Many lines.\n"
                          "Only one needs to be broken.\n"
                          "This is the very much too long line that\n"
                          "needs to be broken. This line is ok\n"
                          "again.";

    //                                                                40
    //                                                                ↓
    QTest::newRow("10") << "> >Very long quoted line, that is very very long"
                        << "> >Very long quoted line, that is very\n"
                           "> >very long";

    //                                                                40
    //                                                                ↓
    QTest::newRow("11") << "> > Very long quoted line, that is very very long"
                        << "> > Very long quoted line, that is very\n"
                           "> > very long";

    //                                                                40
    //                                                                ↓
    QTest::newRow("12") << "> > Very long quoted line, that is very very long. \n"
                           "> > Another line here."
                        << "> > Very long quoted line, that is very\n"
                           "> > very long. Another line here.";

    //                                                                40
    //                                                                ↓
    QTest::newRow("13") << "> > Very long quoted line, that is very very long. \n"
                           "Unquoted line, for a change.\n"
                           "> > Another line here."
                        << "> > Very long quoted line, that is very\n"
                           "> > very long.\n"
                           "Unquoted line, for a change.\n"
                           "\n"
                           "> > Another line here.";

    //                                                                40
    //                                                                ↓
    QTest::newRow("14") << "> Quote level 1 with long long long long text, that is long.\n"
                           "> Quote level 1 still.\n"
                           "> > Quote level 2 now, also with a long long long long text.\n"
                           "> > Quote level 2 still.\n"
                           "No quotes."
                        << "> Quote level 1 with long long long long\n"
                           "> text, that is long. Quote level 1\n"
                           "> still.\n"
                           "> \n"
                           "> > Quote level 2 now, also with a long\n"
                           "> > long long long text. Quote level 2\n"
                           "> > still.\n"
                           "\n"
                           "No quotes.";

    //                                                                40
    //                                                                ↓
    QTest::newRow("15") << "Some much longer text that exceeds our limit by far.\n"
                           "\n"
                           "Line after an empty one."
                        << "Some much longer text that exceeds our\n"
                           "limit by far.\n"
                           "\n"
                           "Line after an empty one.";

    // Make sure the "You wrote:" line is not broken, that would look strange
    //                                                                40
    //                                                                ↓
    QTest::newRow("16") << "Yesterday, Hans Martin Ulrich Franz August wrote:\n"
                           "> Bla Bla Bla Bla..."
                        << "Yesterday, Hans Martin Ulrich Franz August wrote:\n"
                           "> Bla Bla Bla Bla...";

    //                                                                40
    //                                                                ↓
    QTest::newRow("17") << "Yesterday, Hans Martin Ulrich Franz August wrote:\n"
                           "\n"
                           "> Bla Bla Bla Bla..."
                        << "Yesterday, Hans Martin Ulrich Franz August wrote:\n"
                           "> Bla Bla Bla Bla...";

    // This test shows a fundamental flaw when breaking lines: The table header gets broken,
    // which is ok. However, the following line is appended to the table header, which leads
    // the data columns and the table header to by not aligned anymore.
    // The problem is that the linebreak after the table header is supposed to be a hard line break,
    // but there is no way to know that, so we treat it as a soft line break instead.
    //
    // We can't treat every linebreak as hard linebreaks, as quoting natural text would look strange then.
    // The problem here is that the sender word-wraps the email with hard linebreaks.
    // This is only possible to fix correctly by supporting "flowed" text, as per RFC 2646
    //
    // (this is marked as QEXPECT_FAIL above)
    //
    // The solution would be to let the caller remove soft linebreaks manually (as only the caller
    // can now), and let smartQuote() treat all linebreaks as hard linebreaks, which would fix this.
    //                                                                           40
    //                                                                            ↓
    QTest::newRow("hard linebreak") << "==== Date ======== Amount ======= Type ======\n"
                                       "   12.12.09          5            Car        \n"
                                    << "==== Date ======== Amount ======= Type\n"
                                       "======\n"
                                       "   12.12.09          5            Car        \n";
}

void StringUtilTest::test_signatureStripping()
{
    // QStringList tests;
    const QString test1 =
        u"text1\n"
        "-- \n"
        "Signature Block1\n"
        "Signature Block1\n\n"
        "> text2\n"
        "> -- \n"
        "> Signature Block 2\n"
        "> Signature Block 2\n"
        ">> text3 -- not a signature block\n"
        ">> text3\n"
        ">>> text4\n"
        "> -- \n"
        "> Signature Block 4\n"
        "> Signature Block 4\n"
        ">>-------------\n"
        ">>-- text5 --\n"
        ">>-------------------\n"
        ">>-- \n"
        ">>\n"
        ">> Signature Block 5\n"
        "text6\n"
        "-- \n"
        "Signature Block 6\n"_s;

    const QString test1Result =
        u"text1\n"
        "> text2\n"
        ">> text3 -- not a signature block\n"
        ">> text3\n"
        ">>> text4\n"
        ">>-------------\n"
        ">>-- text5 --\n"
        ">>-------------------\n"
        "text6\n"_s;

    QCOMPARE(StringUtil::stripSignature(test1), test1Result);

    const QString test2 =
        u"text1\n"
        "> text2\n"
        ">> text3 -- not a signature block\n"
        ">> text3\n"
        ">>> text4\n"
        ">>-------------\n"
        ">>-- text5 --\n"
        ">>-------------------\n"
        "text6\n"_s;

    // No actual signature - should stay the same
    QCOMPARE(StringUtil::stripSignature(test2), test2);

    const QString test3 =
        u"text1\n"
        "-- \n"
        "Signature Block1\n"
        "Signature Block1\n\n"
        ">text2\n"
        ">-- \n"
        ">Signature Block 2\n"
        ">Signature Block 2\n"
        "> >text3\n"
        "> >text3\n"
        "> >-- \n"
        ">>Not Signature Block 3\n"
        "> > Not Signature Block 3\n"
        ">text4\n"
        ">-- \n"
        ">Signature Block 4\n"
        ">Signature Block 4\n"
        "text5\n"
        "-- \n"
        "Signature Block 5"_s;

    const QString test3Result =
        u"text1\n"
        ">text2\n"
        "> >text3\n"
        "> >text3\n"
        ">>Not Signature Block 3\n"
        "> > Not Signature Block 3\n"
        ">text4\n"
        "text5\n"_s;

    QCOMPARE(StringUtil::stripSignature(test3), test3Result);

    const QString test4 =
        u"Text 1\n"
        "-- \n"
        "First sign\n\n\n"
        "> From: bla\n"
        "> Texto 2\n\n"
        "> Aqui algo de texto.\n\n"
        ">> --\n"
        ">> Not Signature Block 2\n\n"
        "> Adios\n\n"
        ">> Texto 3\n\n"
        ">> --\n"
        ">> Not Signature block 3\n"_s;

    const QString test4Result =
        u"Text 1\n"
        "> From: bla\n"
        "> Texto 2\n\n"
        "> Aqui algo de texto.\n\n"
        ">> --\n"
        ">> Not Signature Block 2\n\n"
        "> Adios\n\n"
        ">> Texto 3\n\n"
        ">> --\n"
        ">> Not Signature block 3\n"_s;

    QCOMPARE(StringUtil::stripSignature(test4), test4Result);

    const QString test5 =
        u"-- \n"
        "-- ACME, Inc\n"
        "-- Joe User\n"
        "-- PHB\n"
        "-- Tel.: 555 1234\n"
        "--"_s;

    QCOMPARE(StringUtil::stripSignature(test5), QString());

    const QString test6 =
        u"Text 1\n\n\n\n"
        "> From: bla\n"
        "> Texto 2\n\n"
        "> Aqui algo de texto.\n\n"
        ">> Not Signature Block 2\n\n"
        "> Adios\n\n"
        ">> Texto 3\n\n"
        ">> --\n"
        ">> Not Signature block 3\n"_s;

    // Again, no actual signature in here
    QCOMPARE(StringUtil::stripSignature(test6), test6);
}

void StringUtilTest::test_stripOffMessagePrefixBenchmark()
{
    const QString subject = u"Fwd: Hello World Subject"_s;
    QBENCHMARK {
        QString result = StringUtil::stripOffPrefixes(subject);
        Q_UNUSED(result)
    }
}

void StringUtilTest::test_parseMailtoUrl_data()
{
    QTest::addColumn<QString>("mailToUrl");
    QTest::addColumn<bool>("toIsNotEmpty");
    QTest::addColumn<int>("numberOfTo");
    QTest::addColumn<int>("numberElement");

    QTest::newRow("1 mailto") << u"mailto:foo@kde.org"_s << true << 1 << 1;
    QTest::newRow("invalid (not mailto)") << u"http://www.kde.org"_s << false << 0 << 0;
    QTest::newRow("invalid (no email address") << u"mailto:"_s << false << 0 << 0;
    QTest::newRow("2 address") << u"mailto:foo@kde.org?to=foo2@kde.org"_s << true << 2 << 1;
    QTest::newRow("invalid") << u"fookde.org"_s << false << 0 << 0;
}

void StringUtilTest::test_parseMailtoUrl()
{
    QFETCH(QString, mailToUrl);
    QFETCH(bool, toIsNotEmpty);
    QFETCH(int, numberOfTo);
    QFETCH(int, numberElement);

    QUrl url(mailToUrl);
    auto list = StringUtil::parseMailtoUrl(url);
    // qDebug() << " list "<< list;
    QCOMPARE(list.count(), numberElement);
    if (numberOfTo > 0) {
        QCOMPARE(!list.at(0).second.isEmpty(), toIsNotEmpty);
        QCOMPARE(list.at(0).second.split(", "_L1, Qt::SkipEmptyParts).count(), numberOfTo);
    }
}

void StringUtilTest::test_parseMailtoUrlExtra()
{
    const QByteArray ba("mailto:someone@example.com?subject=This%20is%20the%20subject&cc=someone_else@example.com&body=This%20is%20the%20body");
    QUrl url = QUrl(QUrl::fromPercentEncoding(ba));
    QList<std::pair<QString, QString>> data = StringUtil::parseMailtoUrl(url);
    QCOMPARE(data.size(), 4);
    for (int i = 0; i < 4; ++i) {
        if (data.at(i).first == "to"_L1) {
            QCOMPARE(data.at(i).second, "someone@example.com"_L1);
        } else if (data.at(i).first == "subject"_L1) {
            QCOMPARE(data.at(i).second, "This is the subject"_L1);
        } else if (data.at(i).first == "cc"_L1) {
            QCOMPARE(data.at(i).second, "someone_else@example.com"_L1);
        } else if (data.at(i).first == "body"_L1) {
            QCOMPARE(data.at(i).second, "This is the body"_L1);
        }
    }
}

void StringUtilTest::test_parseMailToWithUtf8Encoded()
{
    const QByteArray ba("mailto:=?utf-8?B?TWnFgm9zeg==?= Vo %3Craco.cki@foo.com%3E");
    QUrl url = QUrl(QUrl::fromPercentEncoding(ba));
    QList<std::pair<QString, QString>> data = StringUtil::parseMailtoUrl(url);
    QCOMPARE(data.size(), 1);
    for (int i = 0; i < 1; ++i) {
        if (data.at(i).first == "to"_L1) {
            QCOMPARE(data.at(i).second, QString::fromUtf8("Mi\u0142osz Vo <raco.cki@foo.com>"));
        }
    }
}

void StringUtilTest::test_parseMailToWithUtf8QuotedEncoded()
{
    const QByteArray ba("mailto:=?utf-8?q?foo_Cen_=3Cbla=2Ecete=40kde=2Ecom=3E=2C_Kile_Debut_=3Ckile=2Edebut=40foo=2Ecom?=");
    QUrl url = QUrl(QUrl::fromPercentEncoding(ba));
    QList<std::pair<QString, QString>> data = StringUtil::parseMailtoUrl(url);
    QCOMPARE(data.size(), 1);
    for (int i = 0; i < 1; ++i) {
        if (data.at(i).first == "to"_L1) {
            QCOMPARE(data.at(i).second, QString::fromUtf8("foo Cen <bla.cete@kde.com>, Kile Debut <kile.debut@foo.com"));
        }
    }
}

void StringUtilTest::test_parseMailToBug366981()
{
    const QByteArray ba(QByteArrayLiteral("mailto:test@test.com?subject=test&body=line1%0D%0Aline2"));
    QUrl urlDecoded(QUrl::fromPercentEncoding(ba));
    QList<std::pair<QString, QString>> data = StringUtil::parseMailtoUrl(urlDecoded);
    QCOMPARE(data.size(), 3);
    for (int i = 0; i < 3; ++i) {
        if (data.at(i).first == "to"_L1) {
            QCOMPARE(i, 0);
            QCOMPARE(data.at(i).second, "test@test.com"_L1);
        } else if (data.at(i).first == "subject"_L1) {
            QCOMPARE(i, 1);
            QCOMPARE(data.at(i).second, "test"_L1);
        } else if (data.at(i).first == "body"_L1) {
            QCOMPARE(i, 2);
            QCOMPARE(data.at(i).second, "line1\r\nline2"_L1);
        }
    }
}

void StringUtilTest::test_parseDuplicateQueryItems()
{
    const QByteArray ba(QByteArrayLiteral("mailto:test@test.com?subject=test&body=line1%0D%0Aline2&cc=someone_else@example.com&cc=someone_else2@example.com"));
    QUrl urlDecoded(QUrl::fromPercentEncoding(ba));
    QList<std::pair<QString, QString>> values = StringUtil::parseMailtoUrl(urlDecoded);
    QCOMPARE(values.size(), 5);
    int valueCC = 0;
    for (int i = 0; i < values.size(); ++i) {
        if (values.at(i).first == "to"_L1) {
            QCOMPARE(values.at(i).second, "test@test.com"_L1);
        } else if (values.at(i).first == "subject"_L1) {
            QCOMPARE(values.at(i).second, "test"_L1);
        } else if (values.at(i).first == "body"_L1) {
            QCOMPARE(values.at(i).second, "line1\r\nline2"_L1);
        } else if (values.at(i).first == "cc"_L1) {
            const QString &ccVal = values.at(i).second;
            valueCC++;
            if ((ccVal != "someone_else@example.com"_L1) && (ccVal != "someone_else2@example.com"_L1)) {
                QVERIFY(false);
            }
        }
    }
    QCOMPARE(valueCC, 2);
}

void StringUtilTest::test_parseMAilToBug402378()
{
    const QByteArray ba(
        QByteArrayLiteral("mailto:?body=infotbm.com "
                          "https://www.infotbm.com/fr/routes/id=-0.624162|44.849958&type=address/"
                          "datetime=20181226T143038&id=stop_area:TBT:SA:HTLEV&time_type=arrival&type=stop_area/0&subject=Votre itineraire avec TBM"));
    QUrl urlDecoded(QUrl::fromPercentEncoding(ba));
    QList<std::pair<QString, QString>> data = StringUtil::parseMailtoUrl(urlDecoded);
    QCOMPARE(data.size(), 6);
    QCOMPARE(data.at(0).first, "body"_L1);
    QCOMPARE(data.at(0).second, "infotbm.com https://www.infotbm.com/fr/routes/id=-0.624162|44.849958"_L1);
    QCOMPARE(data.at(1).first, "type"_L1);
    QCOMPARE(data.at(1).second, "address/datetime=20181226T143038"_L1);
    QCOMPARE(data.at(2).first, "id"_L1);
    QCOMPARE(data.at(2).second, "stop_area:TBT:SA:HTLEV"_L1);
    QCOMPARE(data.at(3).first, "time_type"_L1);
    QCOMPARE(data.at(3).second, "arrival"_L1);
    QCOMPARE(data.at(4).first, "type"_L1);
    QCOMPARE(data.at(4).second, "stop_area/0"_L1);
    QCOMPARE(data.at(5).first, "subject"_L1);
    QCOMPARE(data.at(5).second, "Votre itineraire avec TBM"_L1);
}

void StringUtilTest::test_parseMailToBug406208()
{
    {
        const QByteArray ba(
            QByteArrayLiteral("mailto:?body=http%3A%2F%2Fwww.lecourrierdelarchitecte.com%2Farticle_8428&subject=Le%20Courrier%20l'effet%20%23metoo%20%3F"));
        QUrl urlDecoded(QUrl::fromPercentEncoding(ba));
        // qDebug() << " urlDecoded" << urlDecoded.authority(QUrl::FullyDecoded);
        QList<std::pair<QString, QString>> data = StringUtil::parseMailtoUrl(urlDecoded);
        QCOMPARE(data.size(), 2);
        QCOMPARE(data.at(0).first, "body"_L1);
        QCOMPARE(data.at(0).second, "http://www.lecourrierdelarchitecte.com/article_8428"_L1);
        QCOMPARE(data.at(1).first, "subject"_L1);
        QCOMPARE(data.at(1).second, "Le Courrier l'effet #metoo ?"_L1);
    }
    {
        const QByteArray ba(QByteArrayLiteral(
            "mailto:?body=http%3A%2F%2Fwww.lecourrierdelarchitecte.com%2Farticle_8428%20%23%23bla&subject=Le%20Courrier%20l'effet%20%23metoo%20%3F"));
        QUrl urlDecoded(QUrl::fromPercentEncoding(ba));
        // qDebug() << " urlDecoded" << urlDecoded.authority(QUrl::FullyDecoded);
        QList<std::pair<QString, QString>> data = StringUtil::parseMailtoUrl(urlDecoded);
        QCOMPARE(data.size(), 2);
        QCOMPARE(data.at(0).first, "body"_L1);
        QCOMPARE(data.at(0).second, "http://www.lecourrierdelarchitecte.com/article_8428 ##bla"_L1);
        QCOMPARE(data.at(1).first, "subject"_L1);
        QCOMPARE(data.at(1).second, "Le Courrier l'effet #metoo ?"_L1);
    }
}

void StringUtilTest::test_parseMailToBug832795()
{
    const QByteArray ba(
        QByteArrayLiteral("mailto:832795@bugs.debian.org?In-Reply-To=%3C146974194340.26747.4814466130640572267.reportbug%40portux.lan.naturalnet.de%3E&subject="
                          "Re%3A%20kmail%3A%20unescaping%20mailto%3A%20links%20broken&body=On%20Thu%2C%2028%20Jul%202016References=%3C146974194340.26747."
                          "4814466130640572267.reportbug%40portux.lan.naturalnet.de%3Ebody=On%20Thu%2C%2028%20Jul%202016%2023%3A39%3A03%20%2B0200%20Dominik%"
                          "20George%20%3Cnik%40naturalnet.de%3E%20wrote%3A%0A%3E%20Package%3A%20kmail%0A%3E%20Version%3A%204%3A16.04.3-1%0A"));
    QUrl urlDecoded(QUrl::fromPercentEncoding(ba));
    QList<std::pair<QString, QString>> data = StringUtil::parseMailtoUrl(urlDecoded);
    QCOMPARE(data.size(), 4);
    QCOMPARE(data.at(0).first, "to"_L1);
    QCOMPARE(data.at(0).second, "832795@bugs.debian.org"_L1);
    QCOMPARE(data.at(1).first, "in-reply-to"_L1);
    QCOMPARE(data.at(1).second, "<146974194340.26747.4814466130640572267.reportbug@portux.lan.naturalnet.de>"_L1);
    QCOMPARE(data.at(2).first, "subject"_L1);
    QCOMPARE(data.at(2).second, "Re: kmail: unescaping mailto: links broken"_L1);
    QCOMPARE(data.at(3).first, "body"_L1);
    QCOMPARE(data.at(3).second,
             "On Thu, 28 Jul 2016References=<146974194340.26747.4814466130640572267.reportbug@portux.lan.naturalnet.de>body=On Thu, 28 Jul 2016 "
             "23:39:03 +0200 Dominik George <nik@naturalnet.de> wrote:\n> Package: kmail\n> Version: 4:16.04.3-1\n"_L1);
}

void StringUtilTest::test_crashXdgemail()
{
    const QByteArray ba(QByteArrayLiteral("mailto:foo@kde.org?to=bar@kde.org&to=baz@kde.org"));
    QUrl urlDecoded(QUrl::fromPercentEncoding(ba));
    QList<std::pair<QString, QString>> values = StringUtil::parseMailtoUrl(urlDecoded);
    QCOMPARE(values.size(), 1);
    QCOMPARE(values.at(0).first, "to"_L1);
    QCOMPARE(values.at(0).second, "foo@kde.org, bar@kde.org, baz@kde.org"_L1);
}

void StringUtilTest::test_xdgemail()
{
    {
        const QByteArray ba(QByteArrayLiteral("mailto:foo@kde.org?to=bar@kde.org&to=baz@kde.org&cc=bli@kde.org"));
        QUrl urlDecoded(QUrl::fromPercentEncoding(ba));
        QList<std::pair<QString, QString>> values = StringUtil::parseMailtoUrl(urlDecoded);
        QCOMPARE(values.size(), 2);
        QCOMPARE(values.at(0).first, "to"_L1);
        QCOMPARE(values.at(0).second, "foo@kde.org, bar@kde.org, baz@kde.org"_L1);
        QCOMPARE(values.at(1).first, "cc"_L1);
        QCOMPARE(values.at(1).second, "bli@kde.org"_L1);
    }
    {
        const QByteArray ba(QByteArrayLiteral("mailto:foo@kde.org?to=bar@kde.org&to=baz@kde.org&cc=ss@kde.org&bcc=ccs@kde.org"));
        QUrl urlDecoded(QUrl::fromPercentEncoding(ba));
        QList<std::pair<QString, QString>> values = StringUtil::parseMailtoUrl(urlDecoded);
        QCOMPARE(values.size(), 3);
        QCOMPARE(values.at(0).first, "to"_L1);
        QCOMPARE(values.at(0).second, "foo@kde.org, bar@kde.org, baz@kde.org"_L1);
        QCOMPARE(values.at(1).first, "cc"_L1);
        QCOMPARE(values.at(1).second, "ss@kde.org"_L1);
        QCOMPARE(values.at(2).first, "bcc"_L1);
        QCOMPARE(values.at(2).second, "ccs@kde.org"_L1);
    }
    {
        const QByteArray ba(QByteArrayLiteral("mailto:foo@kde.org?to=bar@kde.org&to=baz@kde.org&cc=ss@kde.org&bcc=ccs@kde.org&to=ff@kde.org"));
        QUrl urlDecoded(QUrl::fromPercentEncoding(ba));
        QList<std::pair<QString, QString>> values = StringUtil::parseMailtoUrl(urlDecoded);
        QCOMPARE(values.size(), 3);
        QCOMPARE(values.at(0).first, "cc"_L1);
        QCOMPARE(values.at(0).second, "ss@kde.org"_L1);
        QCOMPARE(values.at(1).first, "bcc"_L1);
        QCOMPARE(values.at(1).second, "ccs@kde.org"_L1);
        QCOMPARE(values.at(2).first, "to"_L1);
        QCOMPARE(values.at(2).second, "foo@kde.org, bar@kde.org, baz@kde.org, ff@kde.org"_L1);
    }
    {
        // Bug 427697
        const QByteArray ba(
            QByteArrayLiteral("mailto:julia.lawall%40inria.fr?In-Reply-To=%3Calpine.DEB.2.22.394.2009272255220.20726@hadrien%3E&#38;Cc=Gilles.Muller%40lip6.fr%"
                              "2Ccocci%40systeme.lip6.fr%2Ccorbet%40lwn.net%2Clinux-doc%40vger.kernel.org%2Clinux-kernel%40vger.kernel.org%2Cmichal.lkml%"
                              "40markovi.net%2Cnicolas.palix%40imag.fr%2Csylphrenadin%40gmail.com&#38;Subject=Re%3A%20%5BCocci%5D%20%5BPATCH%201%2F2%5D%"
                              "20scripts%3A%20coccicheck%3A%20Change%20default%20value%20for%09parallelism"));
        QUrl urlDecoded(QUrl::fromPercentEncoding(ba));
        QList<std::pair<QString, QString>> values = StringUtil::parseMailtoUrl(urlDecoded);
        QCOMPARE(values.size(), 4);
        QCOMPARE(values.at(0).first, "to"_L1);
        QCOMPARE(values.at(0).second, "julia.lawall@inria.fr"_L1);
        QCOMPARE(values.at(1).first, "in-reply-to"_L1);
        QCOMPARE(values.at(1).second, "<alpine.DEB.2.22.394.2009272255220.20726@hadrien>"_L1);
        QCOMPARE(values.at(2).first, "cc"_L1);
        QCOMPARE(values.at(2).second,
                 "Gilles.Muller@lip6.fr,cocci@systeme.lip6.fr,corbet@lwn.net,linux-doc@vger.kernel.org,linux-kernel@vger.kernel.org,michal.lkml@"
                 "markovi.net,nicolas.palix@imag.fr,sylphrenadin@gmail.com"_L1);
        QCOMPARE(values.at(3).first, "subject"_L1);
        QCOMPARE(values.at(3).second, "Re: [Cocci] [PATCH 1/2] scripts: coccicheck: Change default value for\tparallelism"_L1);
    }
    {
        // Bug 427697
        const QByteArray ba(
            QByteArrayLiteral("mailto:cocci%40systeme.lip6.fr?Subject=Re%3A%20%5BCocci%5D%20%5BPATCH%5D%20scripts%3A%20coccicheck%3A%20Refactor%20display%"
                              "20messages%20on%0A%20coccinelle%20start%20up&In-Reply-To=%3C20201003142012.idwudlhqiv3a4mjj%40adolin%3E"));
        QUrl urlDecoded(QUrl::fromPercentEncoding(ba));
        QList<std::pair<QString, QString>> values = StringUtil::parseMailtoUrl(urlDecoded);
        QCOMPARE(values.size(), 3);
        qDebug() << " values " << values;
        QCOMPARE(values.at(0).first, "to"_L1);
        QCOMPARE(values.at(0).second, "cocci@systeme.lip6.fr"_L1);
        QCOMPARE(values.at(1).first, "subject"_L1);
        QCOMPARE(values.at(1).second, "Re: [Cocci] [PATCH] scripts: coccicheck: Refactor display messages on\n coccinelle start up"_L1);
        QCOMPARE(values.at(2).first, "in-reply-to"_L1);
        QCOMPARE(values.at(2).second, "<20201003142012.idwudlhqiv3a4mjj@adolin>"_L1);
    }
}

void StringUtilTest::test_stripOffMessagePrefix_data()
{
    QTest::addColumn<QString>("subject");
    QTest::addColumn<QString>("result");
    QTest::newRow("no strip needed") << u"Hello World Subject"_s << u"Hello World Subject"_s;
    QTest::newRow("No default reply forward") << u"AA: Hello World Subject"_s << u"AA: Hello World Subject"_s;
    QTest::newRow("Default Reply Re:") << u"Re: Hello World Subject"_s << u"Hello World Subject"_s;
    QTest::newRow("Default Forward FW:") << u"FW: Hello World Subject"_s << u"Hello World Subject"_s;
    QTest::newRow("Default Forward Fwd:") << u"Fwd: Hello World Subject"_s << u"Hello World Subject"_s;
    QTest::newRow("Default Reply Re  :") << u"Re  : Hello World Subject"_s << u"Hello World Subject"_s;
    QTest::newRow("Default Reply Re1:") << u"Re1: Hello World Subject"_s << u"Hello World Subject"_s;
    QTest::newRow("Default Reply Re[2]:") << u"Re[2]: Hello World Subject"_s << u"Hello World Subject"_s;
}

void StringUtilTest::test_stripOffMessagePrefix()
{
    QFETCH(QString, subject);
    QFETCH(QString, result);
    const QString subjectAfterStrip = StringUtil::stripOffPrefixes(subject);
    QCOMPARE(subjectAfterStrip, result);
}

void StringUtilTest::test_replaceMessagePrefix_data()
{
    QTest::addColumn<QString>("subject");
    QTest::addColumn<bool>("shouldReplace");
    QTest::addColumn<QString>("newPrefix");
    QTest::addColumn<QString>("expectedResult");

    QTest::newRow("no previous prefix") << u"Hello World Subject"_s << true << u"New_Prefix:"_s << u"New_Prefix: Hello World Subject"_s;

    QTest::newRow("no previous prefix, no replace") << u"Hello World Subject"_s << false << u"New_Prefix:"_s << u"New_Prefix: Hello World Subject"_s;

    QTest::newRow("No default reply forward") << u"AA: Hello World Subject"_s << true << u"New_Prefix:"_s << u"New_Prefix: AA: Hello World Subject"_s;

    QTest::newRow("No default reply forward, no replace")
        << u"AA: Hello World Subject"_s << false << u"New_Prefix:"_s << u"New_Prefix: AA: Hello World Subject"_s;

    QTest::newRow("Default Reply Re:") << u"Re: Hello World Subject"_s << true << u"New_Prefix:"_s << u"New_Prefix: Hello World Subject"_s;

    QTest::newRow("Default Reply Re:, no replace") << u"Re: Hello World Subject"_s << false << u"New_Prefix:"_s << u"Re: Hello World Subject"_s;

    QTest::newRow("Default Reply FW:") << u"FW: Hello World Subject"_s << true << u"New_Prefix:"_s << u"New_Prefix: Hello World Subject"_s;

    QTest::newRow("Default Reply FW:, no replace") << u"FW: Hello World Subject"_s << false << u"New_Prefix:"_s << u"FW: Hello World Subject"_s;

    QTest::newRow("Default Reply FWD:") << u"FWD: Hello World Subject"_s << true << u"New_Prefix:"_s << u"New_Prefix: Hello World Subject"_s;

    QTest::newRow("Default Reply FWD:, no replace") << u"FWD: Hello World Subject"_s << false << u"New_Prefix:"_s << u"FWD: Hello World Subject"_s;

    QTest::newRow("Default Reply Re   :") << u"Re   : Hello World Subject"_s << true << u"New_Prefix:"_s << u"New_Prefix: Hello World Subject"_s;

    QTest::newRow("Default Reply Re   :, no replace") << u"Re   : Hello World Subject"_s << false << u"New_Prefix:"_s << u"Re   : Hello World Subject"_s;

    QTest::newRow("Default Reply Re1:") << u"Re1: Hello World Subject"_s << true << u"New_Prefix:"_s << u"New_Prefix: Hello World Subject"_s;

    QTest::newRow("Default Reply Re1:, no replace") << u"Re1: Hello World Subject"_s << false << u"New_Prefix:"_s << u"Re1: Hello World Subject"_s;

    QTest::newRow("Default Reply Re[2]:") << u"Re[2]: Hello World Subject"_s << true << u"New_Prefix:"_s << u"New_Prefix: Hello World Subject"_s;

    QTest::newRow("Default Reply Re[2]:, no replace") << u"Re[2]: Hello World Subject"_s << false << u"New_Prefix:"_s << u"Re[2]: Hello World Subject"_s;
}

void StringUtilTest::test_replaceMessagePrefix()
{
    QFETCH(QString, subject);
    QFETCH(bool, shouldReplace);
    QFETCH(QString, newPrefix);
    QFETCH(QString, expectedResult);

    const QStringList regexPattern = {u"Re\\s*:"_s, u"Re\\[\\d+\\]:"_s, u"Re\\d+:"_s, u"Fwd:"_s, u"FW:"_s};

    const QString str = StringUtil::replacePrefixes(subject, regexPattern, shouldReplace, newPrefix);
    QCOMPARE(str, expectedResult);
}

void StringUtilTest::test_formatQuotePrefix_data()
{
    QTest::addColumn<QString>("quotePattern");
    QTest::addColumn<QString>("from");
    QTest::addColumn<QString>("result");

    QTest::newRow("empty") << QString() << QString() << QString();
    QTest::newRow("default") << u"> "_s << u"Jon Doe"_s << u"> "_s;
    QTest::newRow("initials") << u"| %f |"_s << u"Jon Doe"_s << u"| JD |"_s;
    QTest::newRow("initials one name") << u"| %f |"_s << u"Jon"_s << u"| Jo |"_s;
    QTest::newRow("initials one letter") << u"| %f |"_s << u"J"_s << u"| J |"_s;
    QTest::newRow("initials empty name") << u"| %f |"_s << QString() << u"|  |"_s;
    QTest::newRow("percent") << u"%% %_ %a"_s << QString() << u"%   %a"_s;
}

void StringUtilTest::test_formatQuotePrefix()
{
    QFETCH(QString, quotePattern);
    QFETCH(QString, from);
    QFETCH(QString, result);
    QCOMPARE(MessageCore::StringUtil::formatQuotePrefix(quotePattern, from), result);
}

void StringUtilTest::test_parseMailToBug206269()
{
    const QByteArray ba(QByteArrayLiteral("mailto:team@example.com?subject=A%26B&body=D%26C"));
    QUrl urlDecoded(QUrl::fromPercentEncoding(ba));
    QList<std::pair<QString, QString>> data = StringUtil::parseMailtoUrl(urlDecoded);
    QCOMPARE(data.size(), 3);
    QCOMPARE(data.at(0).first, "to"_L1);
    QCOMPARE(data.at(0).second, "team@example.com"_L1);
    QCOMPARE(data.at(1).first, "subject"_L1);
    QCOMPARE(data.at(1).second, "A&B"_L1);
    QCOMPARE(data.at(2).first, "body"_L1);
    QCOMPARE(data.at(2).second, "D&C"_L1);
}

void StringUtilTest::test_splitAddressField()
{
    {
        const QByteArray ba(QByteArrayLiteral("foo@kde.org"));

        const QList<KMime::Types::Address> list = StringUtil::splitAddressField(ba);
        QCOMPARE(list.count(), 1);
        QCOMPARE(list.at(0).mailboxList.at(0).address(), QByteArrayLiteral("foo@kde.org"));
    }
    {
        const QByteArray ba(QByteArrayLiteral("\"foo, bla\" <foo@kde.org>"));

        const QList<KMime::Types::Address> list = StringUtil::splitAddressField(ba);
        QCOMPARE(list.count(), 1);
        QCOMPARE(list.at(0).mailboxList.at(0).address(), QByteArrayLiteral("foo@kde.org"));
    }
}

void StringUtilTest::test_sendableStringStripsPrivateHeaders()
{
    // GIVEN a message with private headers (folded, duplicated, in any case) and a signed body
    const QByteArray publicHead(
        "From: me@kde.org\n"
        "To: you@kde.org,\n"
        " other@kde.org\n"
        "Subject:  Status: Bcc: test\n"
        "Content-Type: multipart/signed; boundary=\"b\"\n");
    const QByteArray privateHead(
        "Bcc: secret1@kde.org,\n"
        "\tsecret2@kde.org\n"
        "bcc: secret3@kde.org\n"
        "Status: RO\n"
        "X-Status: A\n"
        "X-KMail-Identity: 42\n"
        "x-kmail-transport: 7\n"
        "X-KMail-EncBccRecipients: secret4@kde.org\n");
    const QByteArray body(
        "preamble\n"
        "--b\n"
        "content-type:   text/plain\n"
        "\n"
        "Bcc: this is body text\n"
        "--b--\n");
    std::shared_ptr<KMime::Message> message(new KMime::Message);
    message->setContent(privateHead + publicHead + privateHead + '\n' + body);

    // WHEN
    const QByteArray full = StringUtil::asSendableString(message);
    const QByteArray head = StringUtil::headerAsSendableString(message);

    // THEN only the private headers are gone
    QCOMPARE(head, publicHead);
    QCOMPARE(full, publicHead + '\n' + body);
}

#include "moc_stringutiltest.cpp"
