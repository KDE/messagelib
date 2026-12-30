/*
   SPDX-FileCopyrightText: 2019-2026 Laurent Montel <montel@kde.org>

   SPDX-License-Identifier: LGPL-2.0-or-later
*/

#include "dkimcheckpolicyjobtest.h"
#include "dkim-verify/dkimcheckpolicyjob.h"
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTest>

using namespace Qt::Literals::StringLiterals;
QTEST_GUILESS_MAIN(DKIMCheckPolicyJobTest)
DKIMCheckPolicyJobTest::DKIMCheckPolicyJobTest(QObject *parent)
    : QObject(parent)
{
    QStandardPaths::setTestModeEnabled(true);
}

void DKIMCheckPolicyJobTest::shouldHaveDefaultValues()
{
    MessageCore::DKIMCheckPolicyJob job;
    QVERIFY(job.emailAddress().isEmpty());
    QVERIFY(!job.canStart());
    QVERIFY(!job.checkResult().isValid());
}

void DKIMCheckPolicyJobTest::shouldEmitResultOnceWhenDMarcCanNotStart()
{
    // GIVEN an address without domain
    MessageCore::DKIMCheckPolicy policy;
    policy.setUseDMarc(true);
    auto job = new MessageCore::DKIMCheckPolicyJob;
    job->setPolicy(policy);
    job->setEmailAddress(u"foo@"_s);
    QSignalSpy spy(job, &MessageCore::DKIMCheckPolicyJob::result);

    // WHEN
    QVERIFY(!job->start());

    // THEN
    QCOMPARE(spy.count(), 1);
}

#include "moc_dkimcheckpolicyjobtest.cpp"
