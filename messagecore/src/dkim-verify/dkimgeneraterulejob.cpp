/*
   SPDX-FileCopyrightText: 2019-2027 Laurent Montel <montel@kde.org>

   SPDX-License-Identifier: LGPL-2.0-or-later
*/

#include "dkimgeneraterulejob.h"
#include "dkimmanagerrules.h"
#include "dkimutil.h"
#include "messagecore_debug.h"
#include <algorithm>
using namespace MessageCore;

DKIMGenerateRuleJob::DKIMGenerateRuleJob(QObject *parent)
    : QObject(parent)
{
}

DKIMGenerateRuleJob::~DKIMGenerateRuleJob() = default;

bool DKIMGenerateRuleJob::canStart() const
{
    if (!mResult.isValid()) {
        qCWarning(MESSAGECORE_LOG) << "Rule is not valid";
        return false;
    }
    return true;
}

bool DKIMGenerateRuleJob::start()
{
    if (!canStart()) {
        deleteLater();
        qCWarning(MESSAGECORE_LOG) << "Impossible to start DKIMGenerateRuleJob";
        return false;
    }
    verifyAndGenerateRule();
    return true;
}

void DKIMGenerateRuleJob::verifyAndGenerateRule()
{
    DKIMRule rule;
    rule.setEnabled(true);
    rule.setFrom(mResult.fromEmail);
    rule.setDomain(DKIMUtil::emailSubDomain(DKIMUtil::emailDomain(mResult.fromEmail)));
    rule.setSignedDomainIdentifier(QStringList() << mResult.sdid);
    rule.setRuleType(DKIMRule::RuleType::MustBeSigned);

    // Don't add a second rule when the user changed the existing one
    const QList<DKIMRule> rules = DKIMManagerRules::self()->rules();
    const bool alreadyExists = std::any_of(rules.cbegin(), rules.cend(), [this](const DKIMRule &existingRule) {
        return existingRule.from() == mResult.fromEmail && existingRule.signedDomainIdentifier().contains(mResult.sdid);
    });
    if (rule.isValid() && !alreadyExists) {
        DKIMManagerRules::self()->addRule(rule);
    }
    deleteLater();
}

DKIMCheckSignatureJob::CheckSignatureResult DKIMGenerateRuleJob::result() const
{
    return mResult;
}

void DKIMGenerateRuleJob::setResult(const DKIMCheckSignatureJob::CheckSignatureResult &checkResult)
{
    mResult = checkResult;
}

#include "moc_dkimgeneraterulejob.cpp"
