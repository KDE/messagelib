/*
   SPDX-FileCopyrightText: 2019-2027 Laurent Montel <montel@kde.org>

   SPDX-License-Identifier: LGPL-2.0-or-later
*/

#include "dkimheaderparsertest.h"

#include "dkim-verify/dkimheaderparser.h"
#include <QTest>

using namespace Qt::Literals::StringLiterals;
QTEST_GUILESS_MAIN(DKIMHeaderParserTest)
DKIMHeaderParserTest::DKIMHeaderParserTest(QObject *parent)
    : QObject(parent)
{
}

void DKIMHeaderParserTest::shouldHaveDefaultValues()
{
    MessageCore::DKIMHeaderParser parser;
    QVERIFY(parser.head().isEmpty());
    QVERIFY(parser.headerType(u"bla"_s).isEmpty());
    QVERIFY(!parser.wasAlreadyParsed());
}

void DKIMHeaderParserTest::shouldChangeWasAlreadyParsedBoolean()
{
    MessageCore::DKIMHeaderParser parser;
    parser.setHead(QByteArray());
    parser.parse();
    QVERIFY(parser.wasAlreadyParsed());
}

void DKIMHeaderParserTest::shouldAssignElement()
{
    MessageCore::DKIMHeaderParser parser;
    parser.setHead(QByteArray("blobli"));
    parser.parse();
    QVERIFY(parser.wasAlreadyParsed());

    MessageCore::DKIMHeaderParser parser2 = parser;
    QCOMPARE(parser2, parser);
}

void DKIMHeaderParserTest::shouldTakeHeader()
{
    // GIVEN
    MessageCore::DKIMHeaderParser parser;
    parser.setHead("Subject: \nTo:  foo\n bar\nTo: second\n");
    parser.parse();

    // WHEN/THEN
    const auto subject = parser.takeHeader(u"subject"_s);
    QVERIFY(subject.has_value());
    QVERIFY(subject->headerValue.isEmpty());
    QCOMPARE(subject->rawHeader, "Subject: ");
    QVERIFY(!parser.takeHeader(u"subject"_s).has_value());

    QCOMPARE(parser.takeHeader(u"to"_s)->rawHeader, "To: second");
    QCOMPARE(parser.takeHeader(u"to"_s)->rawHeader, "To:  foo\n bar");
}

#include "moc_dkimheaderparsertest.cpp"
