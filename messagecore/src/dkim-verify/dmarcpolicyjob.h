/*
   SPDX-FileCopyrightText: 2019-2027 Laurent Montel <montel@kde.org>

   SPDX-License-Identifier: LGPL-2.0-or-later
*/

#pragma once

#include "messagecore_export.h"
#include <QObject>
namespace MessageCore
{
/*!
 * \class MessageCore::DMARCPolicyJob
 * \inmodule MessageCore
 * \inheaderfile MessageCore/DMARCPolicyJob
 */
class MESSAGECORE_EXPORT DMARCPolicyJob : public QObject
{
    Q_OBJECT
public:
    /*!
     * \class MessageCore::DMARCPolicyJob::DMARCResult
     * \inmodule MessageCore
     * \inheaderfile MessageCore/DMARCPolicyJob
     */
    struct DMARCResult {
        /*!
         */
        bool isValid() const
        {
            return !mAdkim.isEmpty() && !mPolicy.isEmpty() && !mDomain.isEmpty() && !mSource.isEmpty();
        }

        /*!
         */
        [[nodiscard]] bool operator==(const DMARCPolicyJob::DMARCResult &other) const = default;

        /*!
         */
        [[nodiscard]] bool operator!=(const DMARCPolicyJob::DMARCResult &other) const
        {
            return !DMARCResult::operator==(other);
        }

        /*!
         */
        QString mAdkim;
        /*!
         */
        QString mPolicy;
        /*!
         */
        QString mDomain;
        /*!
         */
        QString mSource;
        /*!
         */
        int mPercentage = -1;
        /*!
         * True if a DNS lookup failed or could not be started, so the domain may have a DMARC record even though the result is invalid.
         */
        bool mLookupFailed = false;
    };

    /*!
     */
    explicit DMARCPolicyJob(QObject *parent = nullptr);
    /*!
     */
    ~DMARCPolicyJob() override;

    /*!
     */
    [[nodiscard]] bool canStart() const;
    /*!
     */
    [[nodiscard]] bool start();

    /*!
     */
    [[nodiscard]] QString emailAddress() const;
    /*!
     */
    void setEmailAddress(const QString &emailAddress);

Q_SIGNALS:
    /*!
     */
    void result(const MessageCore::DMARCPolicyJob::DMARCResult &value, const QString &emailAddress);

private:
    MESSAGECORE_NO_EXPORT void checkSubDomain(const QString &domainName);
    MESSAGECORE_NO_EXPORT void slotCheckDomain(const QList<QByteArray> &lst, const QString &domainName);
    MESSAGECORE_NO_EXPORT void slotCheckSubDomain(const QList<QByteArray> &lst, const QString &domainName);
    [[nodiscard]] MESSAGECORE_NO_EXPORT QByteArray generateDMARCFromList(const QList<QByteArray> &lst) const;
    [[nodiscard]] MESSAGECORE_NO_EXPORT QString emailDomain() const;
    [[nodiscard]] MESSAGECORE_NO_EXPORT QString emailSubDomain(const QString &domainName) const;
    MESSAGECORE_NO_EXPORT void emitInvalidResult();
    QString mEmailAddress;
    bool mLookupFailed = false;
};
}
