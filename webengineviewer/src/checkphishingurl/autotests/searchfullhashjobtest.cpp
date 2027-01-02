/*
   SPDX-FileCopyrightText: 2016-2027 Laurent Montel <montel@kde.org>

   SPDX-License-Identifier: LGPL-2.0-or-later
*/

#include "searchfullhashjobtest.h"

#include "../checkphishingurlutil.h"
#include "../searchfullhashjob.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTest>

using namespace Qt::Literals::StringLiterals;
SearchFullHashJobTest::SearchFullHashJobTest(QObject *parent)
    : QObject(parent)
{
}

SearchFullHashJobTest::~SearchFullHashJobTest() = default;

void SearchFullHashJobTest::shouldNotBeAbleToStartWithEmptyUrl()
{
    WebEngineViewer::SearchFullHashJob job;
    QVERIFY(!job.canStart());
}

void SearchFullHashJobTest::shouldCreateRequest_data()
{
    QTest::addColumn<QHash<QByteArray, QByteArray>>("hash");
    QTest::addColumn<QStringList>("databaseHash");
    QTest::addColumn<QString>("request");
    QTest::addColumn<QUrl>("url");
    QTest::addColumn<bool>("canStart");
    QTest::newRow("no hash") << QHash<QByteArray, QByteArray>() << QStringList() << QString() << QUrl() << false;
    QTest::newRow("database hash but not hash and not url") << QHash<QByteArray, QByteArray>() << QStringList{u"boo"_s} << QString() << QUrl() << false;
    QHash<QByteArray, QByteArray> hashes;
    hashes.insert(QByteArrayLiteral("bla"), QByteArrayLiteral("bla"));
    QTest::newRow("database hash but hash and not url") << hashes << QStringList{u"boo"_s} << QString() << QUrl() << false;
    QTest::newRow("database hash and hash")
        << hashes << QStringList{u"boo"_s}
        << u"{\"client\":{\"clientId\":\"KDE\",\"clientVersion\":\"%1\"},\"clientStates\":[\"boo\"],\"threatInfo\":{\"platformTypes\":[\"WINDOWS\"],"
           "\"threatEntries\":[{\"hash\":\"bla\"}],\"threatEntryTypes\":[\"URL\"],\"threatTypes\":[\"MALWARE\"]}}"_s.arg(
               WebEngineViewer::CheckPhishingUrlUtil::versionApps())
        << QUrl(u"http://www.kde.org"_s) << true;
    QTest::newRow("multi database hash and hash")
        << hashes << (QStringList() << u"boo"_s << u"bli"_s)
        << u"{\"client\":{\"clientId\":\"KDE\",\"clientVersion\":\"%1\"},\"clientStates\":[\"boo\",\"bli\"],\"threatInfo\":{\"platformTypes\":[\"WINDOWS\"],"
           "\"threatEntries\":[{\"hash\":\"bla\"}],\"threatEntryTypes\":[\"URL\"],\"threatTypes\":[\"MALWARE\"]}}"_s.arg(
               WebEngineViewer::CheckPhishingUrlUtil::versionApps())
        << QUrl(u"http://www.kde.org"_s) << true;
}

void SearchFullHashJobTest::shouldCreateRequest()
{
    using hashdef = QHash<QByteArray, QByteArray>;
    QFETCH(hashdef, hash);
    QFETCH(QStringList, databaseHash);
    QFETCH(QString, request);
    QFETCH(QUrl, url);
    QFETCH(bool, canStart);
    WebEngineViewer::SearchFullHashJob job;
    job.setDatabaseState(databaseHash);
    job.setSearchFullHashForUrl(url);
    if (!hash.isEmpty()) {
        job.setSearchHashs(hash);
    }
    QCOMPARE(job.canStart(), canStart);
    if (canStart) {
        QCOMPARE(job.jsonRequest(), request.toLatin1());
    }
}

void SearchFullHashJobTest::shouldSendAllHashPrefixes()
{
    // GIVEN
    WebEngineViewer::SearchFullHashJob job;
    job.setSearchHashs({{"long1"_ba, "short1"_ba}, {"long2"_ba, "short2"_ba}, {"long3"_ba, "short3"_ba}});

    // WHEN
    const QJsonObject request = QJsonDocument::fromJson(job.jsonRequest()).object();

    // THEN
    const QJsonArray entries = request["threatInfo"_L1]["threatEntries"_L1].toArray();
    QStringList prefixes;
    for (const auto &entry : entries) {
        prefixes.append(entry["hash"_L1].toString());
    }
    prefixes.sort();
    QCOMPARE(prefixes, (QStringList{u"short1"_s, u"short2"_s, u"short3"_s}));
}

void SearchFullHashJobTest::shouldParseMatches_data()
{
    using WebEngineViewer::CheckPhishingUrlUtil::UrlStatus;
    QTest::addColumn<QByteArray>("reply");
    QTest::addColumn<UrlStatus>("status");

    const QByteArray exact = R"({"threatType":"MALWARE","threat":{"hash":"long2"}})"_ba;
    const QByteArray other = R"({"threatType":"MALWARE","threat":{"hash":"other"}})"_ba;
    const QByteArray otherType = R"({"threatType":"SOCIAL_ENGINEERING","threat":{"hash":"long1"}})"_ba;
    const auto reply = [](const QByteArrayList &matches) {
        return QByteArray(R"({"matches":[)" + matches.join(',') + "]}");
    };

    QTest::newRow("invalid json") << "foo"_ba << UrlStatus::Unknown;
    QTest::newRow("empty answer") << "{}"_ba << UrlStatus::Ok;
    QTest::newRow("one exact match") << reply({exact}) << UrlStatus::MalWare;
    QTest::newRow("one other hash") << reply({other}) << UrlStatus::Unknown;
    QTest::newRow("one other threat type") << reply({otherType}) << UrlStatus::Unknown;
    QTest::newRow("exact match first") << reply({exact, other}) << UrlStatus::MalWare;
    QTest::newRow("exact match last") << reply({otherType, other, exact}) << UrlStatus::MalWare;
    QTest::newRow("several other hashes") << reply({other, other}) << UrlStatus::Unknown;
}

void SearchFullHashJobTest::shouldParseMatches()
{
    // GIVEN
    QFETCH(QByteArray, reply);
    QFETCH(WebEngineViewer::CheckPhishingUrlUtil::UrlStatus, status);
    const QUrl url(u"http://www.kde.org"_s);
    WebEngineViewer::SearchFullHashJob job;
    job.setSearchFullHashForUrl(url);
    job.setSearchHashs({{"long1"_ba, "short1"_ba}, {"long2"_ba, "short2"_ba}});
    QSignalSpy spy(&job, &WebEngineViewer::SearchFullHashJob::result);

    // WHEN
    job.parse(reply);

    // THEN
    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.at(0).at(0).value<WebEngineViewer::CheckPhishingUrlUtil::UrlStatus>(), status);
    QCOMPARE(spy.at(0).at(1).toUrl(), url);
}

QTEST_GUILESS_MAIN(SearchFullHashJobTest)

#include "moc_searchfullhashjobtest.cpp"
