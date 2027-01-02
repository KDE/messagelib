/*
   SPDX-FileCopyrightText: 2019-2027 Laurent Montel <montel@kde.org>

   SPDX-License-Identifier: LGPL-2.0-or-later
*/

#include "dmarcpolicyjob.h"
#include "dkimutil.h"
#include "dmarcinfo.h"
#include "dmarcrecordjob.h"
#include "messagecore_dkimcheckerdebug.h"

using namespace Qt::Literals::StringLiterals;
using namespace MessageCore;

DMARCPolicyJob::DMARCPolicyJob(QObject *parent)
    : QObject(parent)
{
}

DMARCPolicyJob::~DMARCPolicyJob() = default;

bool DMARCPolicyJob::canStart() const
{
    return !mEmailAddress.isEmpty();
}

bool DMARCPolicyJob::start()
{
    if (!canStart()) {
        qCWarning(MESSAGECORE_DKIMCHECKER_LOG) << " Impossible to start DMARCPolicyJob" << mEmailAddress;
        emitInvalidResult();
        return false;
    }

    auto job = new DMARCRecordJob(this);
    job->setDomainName(emailDomain());
    connect(job, &MessageCore::DMARCRecordJob::success, this, &DMARCPolicyJob::slotCheckDomain);
    connect(job, &MessageCore::DMARCRecordJob::error, this, [this](const QString &err, const QString &domainName, bool notFound) {
        qCWarning(MESSAGECORE_DKIMCHECKER_LOG) << "error: " << err << " domain " << domainName;
        mLookupFailed = mLookupFailed || !notFound;
        // Verify subdomain
        checkSubDomain(domainName);
    });
    if (!job->start()) {
        mLookupFailed = true;
        emitInvalidResult();
        return false;
    }
    return true;
}

void DMARCPolicyJob::emitInvalidResult()
{
    DMARCResult invalidResult;
    invalidResult.mLookupFailed = mLookupFailed;
    Q_EMIT result(invalidResult, mEmailAddress);
    deleteLater();
}

QByteArray DMARCPolicyJob::generateDMARCFromList(const QList<QByteArray> &lst) const
{
    QByteArray ba;
    if (lst.count() != 1) {
        for (const QByteArray &b : lst) {
            ba += b;
        }
        qCWarning(MESSAGECORE_DKIMCHECKER_LOG) << "DMARCPolicyJob Key result has more that 1 element" << lst;
    } else {
        ba = lst.at(0);
    }
    return ba;
}

void DMARCPolicyJob::slotCheckSubDomain(const QList<QByteArray> &lst, const QString &domainName)
{
    const QByteArray ba = generateDMARCFromList(lst);
    DMARCInfo info;
    if (info.parseDMARC(QString::fromLocal8Bit(ba))) {
        if ((info.version() != "DMARC1"_L1) || info.policy().isEmpty() || (info.percentage() != -1 && (info.percentage() > 100 || info.percentage() < 0))) {
            emitInvalidResult();
            return;
        } else {
            const DMARCPolicyJob::DMARCResult val{
                .mAdkim = info.adkim(),
                .mPolicy = info.subDomainPolicy().isEmpty() ? info.policy() : info.subDomainPolicy(),
                // RFC DMARC discovery keeps the queried RFC5322.From domain as domain,
                // while the fallback organizational domain is the source of policy.
                .mDomain = emailDomain(),
                .mSource = domainName,
                .mPercentage = info.percentage(),
            };
            Q_EMIT result(val, mEmailAddress);
            deleteLater();
            return;
        }
    }
    emitInvalidResult();
}

void DMARCPolicyJob::checkSubDomain(const QString &domainName)
{
    const QString subDomain = emailSubDomain(domainName);
    if (subDomain != domainName) {
        auto job = new DMARCRecordJob(this);
        job->setDomainName(subDomain);
        connect(job, &MessageCore::DMARCRecordJob::success, this, &DMARCPolicyJob::slotCheckSubDomain);
        connect(job, &MessageCore::DMARCRecordJob::error, this, [this](const QString &err, const QString &domainName, bool notFound) {
            qCWarning(MESSAGECORE_DKIMCHECKER_LOG) << "error: " << err << " domain " << domainName;
            mLookupFailed = mLookupFailed || !notFound;
            emitInvalidResult();
        });
        if (!job->start()) {
            emitInvalidResult();
            return;
        }
    } else {
        // Invalid
        emitInvalidResult();
        return;
    }
}

void DMARCPolicyJob::slotCheckDomain(const QList<QByteArray> &lst, const QString &domainName)
{
    const QByteArray ba = generateDMARCFromList(lst);
    DMARCInfo info;
    if (info.parseDMARC(QString::fromLocal8Bit(ba))) {
        if ((info.version() != "DMARC1"_L1) || info.policy().isEmpty() || (info.percentage() != -1 && (info.percentage() > 100 || info.percentage() < 0))) {
            // Invalid
            // Check subdomain
            checkSubDomain(domainName);
        } else {
            DMARCPolicyJob::DMARCResult val;
            val.mAdkim = info.adkim();
            val.mPercentage = info.percentage();
            val.mPolicy = info.policy();
            val.mDomain = domainName;
            val.mSource = domainName;
            Q_EMIT result(val, mEmailAddress);
            deleteLater();
            return;
        }
    } else {
        // Check subdomain
        checkSubDomain(domainName);
    }
}

QString DMARCPolicyJob::emailDomain() const
{
    return MessageCore::DKIMUtil::emailDomain(mEmailAddress);
}

QString DMARCPolicyJob::emailSubDomain(const QString &domainName) const
{
    return MessageCore::DKIMUtil::emailSubDomain(domainName);
}

QString DMARCPolicyJob::emailAddress() const
{
    return mEmailAddress;
}

void DMARCPolicyJob::setEmailAddress(const QString &emailAddress)
{
    mEmailAddress = emailAddress;
}

#include "moc_dmarcpolicyjob.cpp"
