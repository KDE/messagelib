/*
   SPDX-FileCopyrightText: 2018-2027 Laurent Montel <montel@kde.org>

   SPDX-License-Identifier: LGPL-2.0-or-later
*/

#include "dkimchecksignaturejobtest.h"

#include "dkim-verify/dkimchecksignaturejob.h"
#include "dkim-verify/dkimmanagerkey.h"
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTest>
#include <QTimer>

using namespace std::chrono_literals;
using namespace Qt::Literals::StringLiterals;

QTEST_MAIN(DKIMCheckSignatureJobTest)
// #define USE_EXTRA_CHECK 1
DKIMCheckSignatureJobTest::DKIMCheckSignatureJobTest(QObject *parent)
    : QObject(parent)
{
    QStandardPaths::setTestModeEnabled(true);
}

void DKIMCheckSignatureJobTest::initTestCase()
{
    qRegisterMetaType<MessageCore::DKIMCheckSignatureJob::CheckSignatureResult>();
}

void DKIMCheckSignatureJobTest::cleanupTestCase()
{
}

void DKIMCheckSignatureJobTest::shouldHaveDefaultValues()
{
    MessageCore::DKIMCheckSignatureJob job;
    QVERIFY(job.dkimValue().isEmpty());
    QVERIFY(job.headerCanonizationResult().isEmpty());
    QVERIFY(job.bodyCanonizationResult().isEmpty());
    QCOMPARE(job.status(), MessageCore::DKIMCheckSignatureJob::DKIMStatus::Unknown);
    QCOMPARE(job.error(), MessageCore::DKIMCheckSignatureJob::DKIMError::Any);
    QCOMPARE(job.warning(), MessageCore::DKIMCheckSignatureJob::DKIMWarning::Any);
}

void DKIMCheckSignatureJobTest::shouldTestMail_data()
{
    QTest::addColumn<QString>("fileName");
    QTest::addColumn<MessageCore::DKIMCheckSignatureJob::DKIMError>("dkimerror");
    QTest::addColumn<MessageCore::DKIMCheckSignatureJob::DKIMWarning>("dkimwarning");
    QTest::addColumn<MessageCore::DKIMCheckSignatureJob::DKIMStatus>("dkimstatus");
    QTest::addColumn<QString>("dkimdomain");
    QTest::addColumn<QString>("fromEmail");
    QTest::addColumn<QString>("currentPath");

    const QString curPath = QStringLiteral(DKIM_DATA_DIR "/");

    QTest::addRow("dkim2") << u"dkim2.mbox"_s << MessageCore::DKIMCheckSignatureJob::DKIMError::Any << MessageCore::DKIMCheckSignatureJob::DKIMWarning::Any
                           << MessageCore::DKIMCheckSignatureJob::DKIMStatus::Valid << u"kde.org"_s << u"bugzilla_noreply@kde.org"_s << curPath;

    QTest::addRow("notsigned") << u"notsigned.mbox"_s << MessageCore::DKIMCheckSignatureJob::DKIMError::Any
                               << MessageCore::DKIMCheckSignatureJob::DKIMWarning::Any << MessageCore::DKIMCheckSignatureJob::DKIMStatus::EmailNotSigned
                               << QString() << u"richard@weickelt.de"_s << curPath;

    QTest::addRow("broken1") << u"broken1.mbox"_s << MessageCore::DKIMCheckSignatureJob::DKIMError::Any << MessageCore::DKIMCheckSignatureJob::DKIMWarning::Any
                             << MessageCore::DKIMCheckSignatureJob::DKIMStatus::Valid << u"kde.org"_s << u"null@kde.org"_s << curPath;

    QTest::addRow("broken2") << u"broken2.mbox"_s << MessageCore::DKIMCheckSignatureJob::DKIMError::Any << MessageCore::DKIMCheckSignatureJob::DKIMWarning::Any
                             << MessageCore::DKIMCheckSignatureJob::DKIMStatus::Valid << u"kde.org"_s << u"vkrause@kde.org"_s << curPath;

    QTest::addRow("broken3") << u"broken3.mbox"_s << MessageCore::DKIMCheckSignatureJob::DKIMError::Any
                             << MessageCore::DKIMCheckSignatureJob::DKIMWarning::HashAlgorithmUnsafe << MessageCore::DKIMCheckSignatureJob::DKIMStatus::Valid
                             << u"abonnement.radins.com"_s << u"newsletter@abonnement.radins.com"_s << curPath;

    QTest::addRow("broken4") << u"broken4.mbox"_s << MessageCore::DKIMCheckSignatureJob::DKIMError::Any << MessageCore::DKIMCheckSignatureJob::DKIMWarning::Any
                             << MessageCore::DKIMCheckSignatureJob::DKIMStatus::Valid << u"kde.org"_s << u"null@kde.org"_s << curPath;

    QTest::addRow("broken5") << u"broken5.mbox"_s << MessageCore::DKIMCheckSignatureJob::DKIMError::Any << MessageCore::DKIMCheckSignatureJob::DKIMWarning::Any
                             << MessageCore::DKIMCheckSignatureJob::DKIMStatus::Valid << u"kde.org"_s << u"noreply@phabricator.kde.org"_s << curPath;

    // Used for testing some private emails. Disable by default
#ifdef USE_EXTRA_CHECK
// #if __has_include("dkimchecksignaturejobtest-extra.cpp")
#include "dkimchecksignaturejobtest-extra.cpp"
// #endif
#endif
}

void DKIMCheckSignatureJobTest::shouldTestMail()
{
    QFETCH(QString, fileName);
    QFETCH(MessageCore::DKIMCheckSignatureJob::DKIMError, dkimerror);
    QFETCH(MessageCore::DKIMCheckSignatureJob::DKIMWarning, dkimwarning);
    QFETCH(MessageCore::DKIMCheckSignatureJob::DKIMStatus, dkimstatus);
    QFETCH(QString, dkimdomain);
    QFETCH(QString, fromEmail);
    QFETCH(QString, currentPath);
    auto msg = new KMime::Message;
    QFile file(currentPath + fileName);
    QVERIFY(file.open(QIODevice::ReadOnly));
    msg->setContent(file.readAll());
    msg->parse();
    auto job = new MessageCore::DKIMCheckSignatureJob();
    job->setMessage(std::shared_ptr<KMime::Message>(msg));
    MessageCore::DKIMCheckPolicy pol;
    pol.setSaveKey(false);
    job->setPolicy(pol);
    QSignalSpy dkimSignatureSpy(job, &MessageCore::DKIMCheckSignatureJob::result);
    QTimer::singleShot(10ms, job, &MessageCore::DKIMCheckSignatureJob::start);
    QVERIFY(dkimSignatureSpy.wait());
    QCOMPARE(dkimSignatureSpy.count(), 1);
    const auto info = dkimSignatureSpy.at(0).at(0).value<MessageCore::DKIMCheckSignatureJob::CheckSignatureResult>();
    QCOMPARE(info.warning, dkimwarning);
    QCOMPARE(info.error, dkimerror);
    QCOMPARE(info.status, dkimstatus);
    QCOMPARE(info.sdid, dkimdomain);
    QCOMPARE(info.fromEmail, fromEmail);
}

void DKIMCheckSignatureJobTest::shouldVerifySignatureWithStoredKey_data()
{
    QTest::addColumn<QByteArray>("mail");
    QTest::addColumn<QString>("publicKey");
    QTest::addColumn<MessageCore::DKIMCheckSignatureJob::DKIMStatus>("status");
    QTest::addColumn<MessageCore::DKIMCheckSignatureJob::DKIMError>("error");

    const QString key1024 = QStringLiteral(
        "MIGfMA0GCSqGSIb3DQEBAQUAA4GNADCBiQKBgQDHc2mqguD7kWusNUD4DNiJsJc9LFYyvwM0GII3a8xw4C3jb+5IoF614EC4mnOdXbsZw1mIHb"
        "zjJvXWDDpXWxCDShjxWTMOVCr5dAzql9xZ85rFcY2CGTIMDtFVlIhf8f4GIFbvkLTew69tCrt2dLmLpQXqzcf+Vkfvb7oWKjBIfQIDAQAB");
    const QString key512 = QStringLiteral(
        "MFwwDQYJKoZIhvcNAQEBBQADSwAwSAJBALcgDv6D+zK5sdTqD9DQUU9HcQewCOdwgPTyjuiIEHhJdgUVoWehCzy//XcYd0AoCFGii4BI6ON64R"
        "kDMVk1dXcCAwEAAQ==");

    QTest::addRow("relaxed") << QByteArray(
        "DKIM-Signature: v=1; a=rsa-sha256; c=relaxed/relaxed; d=example.com; s=sel; h=From:Subject; bh=zS7KNTV0HyeorkD"
        "DGwxB1AV6enuRKzO5rthkhdHIRnY=; b=v+q1V3/aHi86dNOcC7rKhYpnABxumwglSlu7Eu6eUZ6BIxAhAu5gQq85GnTKCV/XAe4H7MkZ6qltB"
        "W8yeoodLQVjFjBH/VW/ryWIXY5d4I2JzPfgKW2JsEUg7PwunFX6SjTYCxC6ZB3BKOySIaAOqporzX3YG8m5qZiAQUMydJc=\n"
        "From: a@example.com\n"
        "Subject: hello\n"
        "\n"
        "hello\n") << key1024 << MessageCore::DKIMCheckSignatureJob::DKIMStatus::Valid
                             << MessageCore::DKIMCheckSignatureJob::DKIMError::Any;

    QTest::addRow("b tag not last") << QByteArray(
        "DKIM-Signature: v=1; a=rsa-sha256; c=relaxed/relaxed; d=example.com; s=sel; h=From:Subject; bh=zS7KNTV0HyeorkD"
        "DGwxB1AV6enuRKzO5rthkhdHIRnY=; b=YslDLekR9ouwS37KjTRke6FZISxjXGLjo8viJWD2av7WHrdILQMjsvy0Kx5fVGxvYscZVegLgAcO/"
        "OwUAiFyh2PwneLYcC+LO68QSCx8rf2v3Ef5dTfBYGLEytwPAxa10g4Z5E+RjHAAhqvbsi7MTXuNnd2fwawdDWwUvIP+vAE=; t=1700000000"
        "\n"
        "From: a@example.com\n"
        "Subject: hello\n"
        "\n"
        "hello\n") << key1024 << MessageCore::DKIMCheckSignatureJob::DKIMStatus::Valid
                                    << MessageCore::DKIMCheckSignatureJob::DKIMError::Any;

    QTest::addRow("empty signed header") << QByteArray(
        "DKIM-Signature: v=1; a=rsa-sha256; c=relaxed/relaxed; d=example.com; s=sel; h=From:Subject; bh=zS7KNTV0HyeorkD"
        "DGwxB1AV6enuRKzO5rthkhdHIRnY=; b=UG0bMCKYtRdBrYjLI8DEbro14Sp9x+6W2p8INNWvb62h2oOFgpgsYWppjbAX8p+Xr6xyBKLFPC+WU"
        "gU4KW0gM0HTbxd2R44FgWGBQdowHlBHgbvHGtgNfpZBeFkdgbXscF6RRnmT+h9E2TRcnL4poyHPxitIjvJ1Yo8nKbxtijo=\n"
        "From: a@example.com\n"
        "Subject: \n"
        "\n"
        "hello\n") << key1024 << MessageCore::DKIMCheckSignatureJob::DKIMStatus::Valid
                                         << MessageCore::DKIMCheckSignatureJob::DKIMError::Any;

    QTest::addRow("simple header") << QByteArray(
        "DKIM-Signature: v=1; a=rsa-sha256; c=simple/simple; d=example.com; s=sel; h=From:Subject; bh=zS7KNTV0HyeorkDDG"
        "wxB1AV6enuRKzO5rthkhdHIRnY=; b=u5awKamoO1OaaBMRdhNqKFUDEWXkWnxz3mtpY/yCELDKXeuCQg21+bjMtahdSf/AeX9chE2lLEejFgn"
        "ix9UdJBbbSxzHAMQxBRz0L6fRF9fSlFLQbWVhwINNPvlMC1GJ9WzGCV7Fp15sy8m3zIiznrGMh2pkdTu9DP3zEUBc+qg=\n"
        "From: a@example.com\n"
        "Subject: hello\n"
        "\n"
        "hello\n") << key1024 << MessageCore::DKIMCheckSignatureJob::DKIMStatus::Valid
                                   << MessageCore::DKIMCheckSignatureJob::DKIMError::Any;

    QTest::addRow("simple folded header") << QByteArray(
        "DKIM-Signature: v=1; a=rsa-sha256; c=simple/simple; d=example.com; s=sel; h=From:Subject;\n"
        "\tbh=zS7KNTV0HyeorkDDGwxB1AV6enuRKzO5rthkhdHIRnY=;\n"
        "\tb=i6iTEANMUDAAzHc1YYL/Ttf1N/1kw88Z9w8YcC30k/qLn2jG8PuNHnLMAyCviGOpgsNqBUMOI6RV95WSRC4jbOgMJR5x0eumyq0pU4kqYW"
        "cENzpmzY5qyxzwd6TGg2bXXA0mmR0kbjsxOaozd7LCAlTg66QuBmNIFsAykma6ggE=;\n"
        "\tt=1700000000\n"
        "FROM:  a@example.com\n"
        "Subject: hello\n"
        "  world\n"
        "\n"
        "hello\n") << key1024 << MessageCore::DKIMCheckSignatureJob::DKIMStatus::Valid
                                          << MessageCore::DKIMCheckSignatureJob::DKIMError::Any;

    QTest::addRow("empty body simple") << QByteArray(
        "DKIM-Signature: v=1; a=rsa-sha256; c=relaxed/simple; d=example.com; s=sel; h=From:Subject; bh=frcCV1k9oG9oKj3d"
        "pUqdJg1PxRT2RSN/XKdLCPjaYaY=; b=AYOx5bRm551LshKV0cby1VBcQ988KrZYC1EbQVG+epxfLSBoWxLpjdUUW6YJBjubVAOJBCPsXKrm9a"
        "fhLoYqncME4XGAQw004Eh12lyBng8lnGPxioHr1WZhCQrHsWcq9lWRI5f0vz8bN9fkKOHGrVyD4xfpRVkE6vOqwnNtS1s=\n"
        "From: a@example.com\n"
        "Subject: hello\n"
        "\n") << key1024 << MessageCore::DKIMCheckSignatureJob::DKIMStatus::Valid
                                       << MessageCore::DKIMCheckSignatureJob::DKIMError::Any;

    QTest::addRow("empty body relaxed") << QByteArray(
        "DKIM-Signature: v=1; a=rsa-sha256; c=relaxed/relaxed; d=example.com; s=sel; h=From:Subject; bh=47DEQpj8HBSa+/T"
        "ImW+5JCeuQeRkm5NMpJWZG3hSuFU=; b=nLD2aps4V2h3/C76KSy6qsgsdGjVWJl4Kmcfmo9KF4oDwgTXn09xkwPV5b3CdAC9mfJlooeg2FBPL"
        "V4hvXATRPBMBoTv5KIic5hZY4VtYPpe+xtOH4TnOiK0qB26BALU5y+i69C9r6P66pBVkqLiMo9bNOhOT7LnEHPwGI0905c=\n"
        "From: a@example.com\n"
        "Subject: hello\n"
        "\n") << key1024 << MessageCore::DKIMCheckSignatureJob::DKIMStatus::Valid
                                        << MessageCore::DKIMCheckSignatureJob::DKIMError::Any;

    QTest::addRow("body starting with an empty line") << QByteArray(
        "DKIM-Signature: v=1; a=rsa-sha256; c=relaxed/simple; d=example.com; s=sel; h=From:Subject; bh=7HkRgYnNru3SR2EW"
        "fgWU8yhM0MOH6ZZrPoEIgNIh8wc=; b=XlMbnwNoeT+10pX64SZujA0huBt7jiG+5k8hIq19+hMg9Kce8qmr8ej6jnldAciXveevviCSQem4k3"
        "Dy7eDXgJoTsnh6NmTqACIo/jhtAtjKAnbWCPgzxvu3vFAIoyESsSAvGWLZ8kCppL+6G2VGExVIy9tlkQZ7HL+U9xh+AbI=\n"
        "From: a@example.com\n"
        "Subject: hello\n"
        "\n"
        "\n"
        "hello\n") << key1024 << MessageCore::DKIMCheckSignatureJob::DKIMStatus::Valid
                                                      << MessageCore::DKIMCheckSignatureJob::DKIMError::Any;

    QTest::addRow("auid in subdomain") << QByteArray(
        "DKIM-Signature: v=1; a=rsa-sha256; c=relaxed/relaxed; d=example.com; s=sel; i=user@sub.example.com; h=From:Sub"
        "ject; bh=zS7KNTV0HyeorkDDGwxB1AV6enuRKzO5rthkhdHIRnY=; b=dQgRcWzqnPgqSwQsVPKD0i7ryvl1YNKKimZkjkskI2MxxIXWFvCcy"
        "L8CchOKhzttjoL8WSLfH8M8TAx54hwArub7TPj1z3LO0myNR3xDkSn0RoJDd+zL93q4h0JT8DdKpjPRqPI43PVP0wLqMSmCbCk7cK1Gj82nf+Y"
        "KJb+8BLU=\n"
        "From: a@example.com\n"
        "Subject: hello\n"
        "\n"
        "hello\n") << key1024 << MessageCore::DKIMCheckSignatureJob::DKIMStatus::Valid
                                       << MessageCore::DKIMCheckSignatureJob::DKIMError::Any;

    QTest::addRow("auid in other domain") << QByteArray(
        "DKIM-Signature: v=1; a=rsa-sha256; c=relaxed/relaxed; d=example.com; s=sel; i=user@notexample.com; h=From:Subj"
        "ect; bh=zS7KNTV0HyeorkDDGwxB1AV6enuRKzO5rthkhdHIRnY=; b=dzO6LVq1KRX7nyxopm6f5LpjXZfv5ck++M1BU5FGnN/oPcGIIhsf2o"
        "1Z9EMV0F2AMwBVjBCLIM0EiHBt6jYOMVqJ0AFuIJlB0TLJNTVqWXYGZwmnsPJz7XwALZ/UbuNhUUJI8thJI1xrr/NFVdSdgvIjEMSUcF9zNSTU"
        "1IsyLuQ=\n"
        "From: a@example.com\n"
        "Subject: hello\n"
        "\n"
        "hello\n") << key1024 << MessageCore::DKIMCheckSignatureJob::DKIMStatus::Invalid
                                          << MessageCore::DKIMCheckSignatureJob::DKIMError::IDomainError;

    QTest::addRow("weak key") << QByteArray(
        "DKIM-Signature: v=1; a=rsa-sha256; c=relaxed/relaxed; d=example.com; s=sel; h=From:Subject; bh=zS7KNTV0HyeorkD"
        "DGwxB1AV6enuRKzO5rthkhdHIRnY=; b=bh9e5mHqLivihObtfaXLR/Rka4hvp8+cNLkQVkjeTPRWFuwX7vOR2cnTL0JWQDdTLEoWl6dL9FQtk"
        "4pDlqh1Cw==\n"
        "From: a@example.com\n"
        "Subject: hello\n"
        "\n"
        "hello\n") << key512 << MessageCore::DKIMCheckSignatureJob::DKIMStatus::Invalid
                              << MessageCore::DKIMCheckSignatureJob::DKIMError::PublicKeyTooSmall;

    QTest::addRow("modified body") << QByteArray(
        "DKIM-Signature: v=1; a=rsa-sha256; c=simple/simple; d=example.com; s=sel; h=From:Subject; bh=zS7KNTV0HyeorkDDG"
        "wxB1AV6enuRKzO5rthkhdHIRnY=; b=u5awKamoO1OaaBMRdhNqKFUDEWXkWnxz3mtpY/yCELDKXeuCQg21+bjMtahdSf/AeX9chE2lLEejFgn"
        "ix9UdJBbbSxzHAMQxBRz0L6fRF9fSlFLQbWVhwINNPvlMC1GJ9WzGCV7Fp15sy8m3zIiznrGMh2pkdTu9DP3zEUBc+qg=\n"
        "From: a@example.com\n"
        "Subject: hello\n"
        "\n"
        "hello\n"
        "x\n") << key1024 << MessageCore::DKIMCheckSignatureJob::DKIMStatus::Invalid
                                   << MessageCore::DKIMCheckSignatureJob::DKIMError::CorruptedBodyHash;

    QTest::addRow("modified header") << QByteArray(
        "DKIM-Signature: v=1; a=rsa-sha256; c=simple/simple; d=example.com; s=sel; h=From:Subject; bh=zS7KNTV0HyeorkDDG"
        "wxB1AV6enuRKzO5rthkhdHIRnY=; b=u5awKamoO1OaaBMRdhNqKFUDEWXkWnxz3mtpY/yCELDKXeuCQg21+bjMtahdSf/AeX9chE2lLEejFgn"
        "ix9UdJBbbSxzHAMQxBRz0L6fRF9fSlFLQbWVhwINNPvlMC1GJ9WzGCV7Fp15sy8m3zIiznrGMh2pkdTu9DP3zEUBc+qg=\n"
        "From: a@example.com\n"
        "Subject: Hello\n"
        "\n"
        "hello\n") << key1024 << MessageCore::DKIMCheckSignatureJob::DKIMStatus::Invalid
                                     << MessageCore::DKIMCheckSignatureJob::DKIMError::ImpossibleToVerifySignature;
}

void DKIMCheckSignatureJobTest::shouldVerifySignatureWithStoredKey()
{
    QFETCH(QByteArray, mail);
    QFETCH(QString, publicKey);
    QFETCH(MessageCore::DKIMCheckSignatureJob::DKIMStatus, status);
    QFETCH(MessageCore::DKIMCheckSignatureJob::DKIMError, error);

    // GIVEN
    auto message = std::make_shared<KMime::Message>();
    message->setContent(mail);
    message->parse();
    auto keyManager = MessageCore::DKIMManagerKey::self();
    keyManager->addKey(MessageCore::KeyInfo(u"v=DKIM1; k=rsa; p="_s + publicKey, u"sel"_s, u"example.com"_s));

    MessageCore::DKIMCheckPolicy policy;
    policy.setSaveKey(MessageCore::DKIMCheckPolicy::Save);
    policy.setPublicRsaTooSmallPolicy(MessageCore::DKIMCheckPolicy::Error);
    auto job = new MessageCore::DKIMCheckSignatureJob;
    job->setMessage(message);
    job->setPolicy(policy);
    QSignalSpy spy(job, &MessageCore::DKIMCheckSignatureJob::result);

    // WHEN
    job->start();

    // THEN
    QCOMPARE(spy.count(), 1);
    const auto result = spy.at(0).at(0).value<MessageCore::DKIMCheckSignatureJob::CheckSignatureResult>();
    QCOMPARE(result.error, error);
    QCOMPARE(result.status, status);
    if (status == MessageCore::DKIMCheckSignatureJob::DKIMStatus::Valid) {
        QVERIFY(keyManager->keys().constLast().lastUsedDateTime.isValid());
    }
}

#include "moc_dkimchecksignaturejobtest.cpp"
