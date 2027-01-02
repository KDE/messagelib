/*
   SPDX-FileCopyrightText: 2019-2027 Laurent Montel <montel@kde.org>

   SPDX-License-Identifier: LGPL-2.0-or-later
*/

#include "dkimgeneraterulejobtest.h"
#include "dkim-verify/dkimgeneraterulejob.h"
#include "dkim-verify/dkimmanagerrules.h"
#include <QStandardPaths>
#include <QTest>
using namespace Qt::Literals::StringLiterals;
QTEST_GUILESS_MAIN(DKIMGenerateRuleJobTest)

DKIMGenerateRuleJobTest::DKIMGenerateRuleJobTest(QObject *parent)
    : QObject(parent)
{
    QStandardPaths::setTestModeEnabled(true);
}

void DKIMGenerateRuleJobTest::shouldHaveDefaultValues()
{
    MessageCore::DKIMGenerateRuleJob job;
    QVERIFY(!job.canStart());
    QVERIFY(!job.result().isValid());
}

void DKIMGenerateRuleJobTest::shouldGenerateRuleOnce()
{
    // GIVEN
    auto rulesManager = MessageCore::DKIMManagerRules::self();
    rulesManager->clear();
    MessageCore::DKIMCheckSignatureJob::CheckSignatureResult checkResult;
    checkResult.status = MessageCore::DKIMCheckSignatureJob::DKIMStatus::Valid;
    checkResult.fromEmail = u"foo@mail.example.com"_s;
    checkResult.sdid = u"example.com"_s;

    // WHEN
    for (int i = 0; i < 2; ++i) {
        auto job = new MessageCore::DKIMGenerateRuleJob;
        job->setResult(checkResult);
        QVERIFY(job->start());
    }

    // THEN
    QCOMPARE(rulesManager->rules().count(), 1);
    const MessageCore::DKIMRule rule = rulesManager->rules().constFirst();
    QVERIFY(rule.isValid());
    QCOMPARE(rule.from(), u"foo@mail.example.com"_s);
    QCOMPARE(rule.domain(), u"example.com"_s);
    QCOMPARE(rule.signedDomainIdentifier(), QStringList{u"example.com"_s});
    QCOMPARE(rule.ruleType(), MessageCore::DKIMRule::RuleType::MustBeSigned);

    rulesManager->clear();
}

#include "moc_dkimgeneraterulejobtest.cpp"
