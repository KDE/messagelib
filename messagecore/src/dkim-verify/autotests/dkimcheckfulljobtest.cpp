/*
   SPDX-FileCopyrightText: 2019-2026 Laurent Montel <montel@kde.org>

   SPDX-License-Identifier: LGPL-2.0-or-later
*/

#include "dkimcheckfulljobtest.h"
#include "dkim-verify/dkimcheckfulljob.h"
#include "dkim-verify/dkimmanagerrules.h"

#include <QSignalSpy>
#include <QStandardPaths>
#include <QTest>
using namespace Qt::Literals::StringLiterals;
QTEST_MAIN(DKIMCheckFullJobTest)
DKIMCheckFullJobTest::DKIMCheckFullJobTest(QObject *parent)
    : QObject(parent)
{
    QStandardPaths::setTestModeEnabled(true);
}

void DKIMCheckFullJobTest::shouldHaveDefaultValues()
{
    MessageCore::DKIMCheckFullJob job;
    // TODO
}

void DKIMCheckFullJobTest::shouldApplyRulesToUnsignedMail_data()
{
    QTest::addColumn<QString>("from");
    QTest::addColumn<MessageCore::DKIMRule::RuleType>("ruleType");
    QTest::addColumn<MessageCore::DKIMCheckSignatureJob::DKIMStatus>("status");
    QTest::addColumn<QString>("sdid");

    QTest::addRow("must be signed") << u"foo@example.com"_s << MessageCore::DKIMRule::RuleType::MustBeSigned
                                    << MessageCore::DKIMCheckSignatureJob::DKIMStatus::NeedToBeSigned << u"example.com"_s;
    QTest::addRow("can be signed") << u"foo@example.com"_s << MessageCore::DKIMRule::RuleType::CanBeSigned
                                   << MessageCore::DKIMCheckSignatureJob::DKIMStatus::EmailNotSigned << QString();
    QTest::addRow("other sender") << u"bar@example.com"_s << MessageCore::DKIMRule::RuleType::MustBeSigned
                                  << MessageCore::DKIMCheckSignatureJob::DKIMStatus::EmailNotSigned << QString();
}

void DKIMCheckFullJobTest::shouldApplyRulesToUnsignedMail()
{
    QFETCH(QString, from);
    QFETCH(MessageCore::DKIMRule::RuleType, ruleType);
    QFETCH(MessageCore::DKIMCheckSignatureJob::DKIMStatus, status);
    QFETCH(QString, sdid);

    // GIVEN
    MessageCore::DKIMRule rule;
    rule.setFrom(from);
    rule.setDomain(u"example.com"_s);
    rule.setSignedDomainIdentifier({u"example.com"_s});
    rule.setRuleType(ruleType);
    MessageCore::DKIMManagerRules::self()->saveRules({rule});

    MessageCore::DKIMCheckPolicy policy;
    policy.setCheckIfEmailShouldBeSigned(true);
    policy.setUseDefaultRules(true);

    auto message = std::make_shared<KMime::Message>();
    message->setContent("From: foo@example.com\nSubject: hello\n\nhello\n");
    message->parse();

    auto job = new MessageCore::DKIMCheckFullJob;
    job->setPolicy(policy);
    QSignalSpy spy(job, &MessageCore::DKIMCheckFullJob::result);

    // WHEN
    job->startCheckFullInfo(message);

    // THEN
    QCOMPARE(spy.count(), 1);
    const auto result = spy.at(0).at(0).value<MessageCore::DKIMCheckSignatureJob::CheckSignatureResult>();
    QCOMPARE(result.status, status);
    QCOMPARE(result.sdid, sdid);

    MessageCore::DKIMManagerRules::self()->clear();
}

#include "moc_dkimcheckfulljobtest.cpp"
