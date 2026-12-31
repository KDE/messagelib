/*
   SPDX-FileCopyrightText: 2018-2026 Laurent Montel <montel@kde.org>

   SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "richtextcomposersignaturestest.h"

#include "../richtextcomposerng.h"
#include "../richtextcomposersignatures.h"
#include <KActionCollection>
#include <QStandardPaths>
#include <QTest>
#include <QTextDocument>

QTEST_MAIN(RichTextComposerSignaturesTest)
using namespace Qt::Literals::StringLiterals;

RichTextComposerSignaturesTest::RichTextComposerSignaturesTest(QObject *parent)
    : QObject(parent)
{
    QStandardPaths::setTestModeEnabled(true);
}

void RichTextComposerSignaturesTest::shouldCleanSignature()
{
    MessageComposer::RichTextComposerNg richtextComposerNg;
    richtextComposerNg.createActions(new KActionCollection(this));
    MessageComposer::RichTextComposerSignatures *composerSignature = richtextComposerNg.composerSignature();
    QVERIFY(composerSignature);

    KIdentityManagementCore::Signature signature1;
    signature1.setText(u"bla      Bla\t"_s);
    signature1.setEnabledSignature(true);
    signature1.setInlinedHtml(false);

    KIdentityManagementCore::Signature signature2(u"Signature"_s);
    signature2.setText(u"Foo      Bla\t"_s);
    signature2.setEnabledSignature(true);
    signature2.setInlinedHtml(false);

    richtextComposerNg.insertSignature(signature1, KIdentityManagementCore::Signature::Start, KIdentityManagementCore::Signature::AddNewLines);
    composerSignature->cleanWhitespace(signature2);

    QVERIFY(!composerSignature->replaceSignature(signature1, signature2));
    QCOMPARE(richtextComposerNg.toPlainText(), u"\n\nbla Bla "_s);

    for (int i = 0; i < 10; i++) {
        QVERIFY(!composerSignature->replaceSignature(signature2, signature1));
        QVERIFY(!composerSignature->replaceSignature(signature1, signature2));
    }
    QCOMPARE(richtextComposerNg.toPlainText(), u"\n\nbla Bla "_s);
}

void RichTextComposerSignaturesTest::shouldReplaceSignatureWhenText()
{
    MessageComposer::RichTextComposerNg richtextComposerNg;
    richtextComposerNg.setText(u"foo\nbla  \nfoo"_s);
    richtextComposerNg.createActions(new KActionCollection(this));
    MessageComposer::RichTextComposerSignatures *composerSignature = richtextComposerNg.composerSignature();
    QVERIFY(composerSignature);

    KIdentityManagementCore::Signature signature1;
    signature1.setText(u"bla      Bla\t"_s);
    signature1.setEnabledSignature(true);
    signature1.setInlinedHtml(false);

    KIdentityManagementCore::Signature signature2(u"Signature"_s);
    signature2.setText(u"Foo      Bla\t"_s);
    signature2.setEnabledSignature(true);
    signature2.setInlinedHtml(false);

    richtextComposerNg.insertSignature(signature1, KIdentityManagementCore::Signature::End, KIdentityManagementCore::Signature::AddSeparator);
    composerSignature->cleanWhitespace(signature2);

    QVERIFY(!composerSignature->replaceSignature(signature1, signature2));
    const QString result = u"foo\nbla\nfoo--\nbla Bla "_s;
    QCOMPARE(richtextComposerNg.toPlainText(), result);

    for (int i = 0; i < 10; i++) {
        QVERIFY(!composerSignature->replaceSignature(signature2, signature1));
        QVERIFY(!composerSignature->replaceSignature(signature1, signature2));
    }
    QCOMPARE(richtextComposerNg.toPlainText(), result);
}

void RichTextComposerSignaturesTest::shouldCleanWhitespace_data()
{
    QTest::addColumn<QString>("text");
    QTest::addColumn<QString>("expected");

    QTest::newRow("empty") << QString() << QString();
    QTest::newRow("clean") << u"foo bar\nbla"_s << u"foo bar\nbla"_s;
    QTest::newRow("several-replacements") << u"a  b\t\tc   d \ne"_s << u"a b c d\ne"_s;
    QTest::newRow("non-breaking-space") << u"a\u00a0b"_s << u"a b"_s;
    QTest::newRow("empty-lines") << u"a\n\n\n\nb\n\n\nc"_s << u"a\n\nb\n\nc"_s;
    QTest::newRow("quoted") << u"a  b\n> c  d\ne  f"_s << u"a b\n> c  d\ne f"_s;
    QTest::newRow("signature") << u"a  b\n-- \nFoo  Bar"_s << u"a b\n-- \nFoo  Bar"_s;
    QTest::newRow("text-around-signature") << u"a  b\nFoo  Bar\nc  d"_s << u"a b\nFoo  Bar\nc d"_s;
}

void RichTextComposerSignaturesTest::shouldCleanWhitespace()
{
    QFETCH(QString, text);
    QFETCH(QString, expected);

    // GIVEN
    MessageComposer::RichTextComposerNg richtextComposerNg;
    richtextComposerNg.createActions(new KActionCollection(this));
    richtextComposerNg.setPlainText(text);
    KIdentityManagementCore::Signature signature;
    signature.setText(u"Foo  Bar"_s);
    signature.setEnabledSignature(true);

    // WHEN
    richtextComposerNg.composerSignature()->cleanWhitespace(signature);

    // THEN
    // toPlainText() would hide the non-breaking spaces
    QCOMPARE(richtextComposerNg.document()->toRawText().replace(QChar::ParagraphSeparator, u'\n'), expected);
}

#include "moc_richtextcomposersignaturestest.cpp"
