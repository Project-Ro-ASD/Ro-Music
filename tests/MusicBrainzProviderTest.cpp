// SPDX-License-Identifier: GPL-3.0-or-later
#include "metadata/MusicBrainzProvider.h"

#include <QElapsedTimer>
#include <QNetworkReply>
#include <QTimer>
#include <QUrlQuery>
#include <QtTest>

#include <cstring>
#include <utility>

using RoMusic::MusicBrainzProvider;

namespace {

class FakeReply final : public QNetworkReply
{
public:
    FakeReply(const QNetworkRequest &request, QByteArray payload, int delayMs,
              int httpStatus,
              QObject *parent)
        : QNetworkReply(parent)
        , m_payload(std::move(payload))
    {
        setRequest(request);
        setUrl(request.url());
        setAttribute(QNetworkRequest::HttpStatusCodeAttribute, httpStatus);
        setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
        if(httpStatus == 503) {
            setRawHeader("Retry-After", "1");
            setError(QNetworkReply::ServiceUnavailableError,
                     QStringLiteral("service unavailable"));
        }
        open(QIODevice::ReadOnly);
        QTimer::singleShot(delayMs, this, [this] {
            if(m_aborted) {
                return;
            }
            emit readyRead();
            setFinished(true);
            emit finished();
        });
    }

    void abort() override
    {
        if(isFinished()) {
            return;
        }
        m_aborted = true;
        setError(QNetworkReply::OperationCanceledError, QStringLiteral("cancelled"));
        setFinished(true);
        emit finished();
    }

    qint64 bytesAvailable() const override
    {
        return m_payload.size() - m_offset + QNetworkReply::bytesAvailable();
    }

protected:
    qint64 readData(char *data, qint64 maximumSize) override
    {
        const qint64 available = m_payload.size() - m_offset;
        if(available <= 0) {
            return -1;
        }
        const qint64 count = std::min(available, maximumSize);
        std::memcpy(data, m_payload.constData() + m_offset, static_cast<size_t>(count));
        m_offset += count;
        return count;
    }

private:
    QByteArray m_payload;
    qint64 m_offset = 0;
    bool m_aborted = false;
};

class FakeNetworkManager final : public QNetworkAccessManager
{
public:
    explicit FakeNetworkManager(int delayMs = 0)
        : m_delayMs(delayMs)
    {
        m_clock.start();
    }

    QList<QNetworkRequest> requests;
    QList<qint64> requestTimes;
    QList<int> responseStatuses;
    QList<QByteArray> responsePayloads;

protected:
    QNetworkReply *createRequest(Operation operation, const QNetworkRequest &request,
                                 QIODevice *outgoingData) override
    {
        Q_UNUSED(operation)
        Q_UNUSED(outgoingData)
        const int requestIndex = requests.size();
        requests.append(request);
        requestTimes.append(m_clock.elapsed());
        const int status = requestIndex < responseStatuses.size()
            ? responseStatuses.at(requestIndex) : 200;
        const QByteArray payload = requestIndex < responsePayloads.size()
            ? responsePayloads.at(requestIndex)
            : QByteArrayLiteral("{\"recordings\":[]}");
        return new FakeReply(request, payload,
                             m_delayMs, status, this);
    }

private:
    int m_delayMs = 0;
    QElapsedTimer m_clock;
};

} // namespace

class MusicBrainzProviderTest final : public QObject
{
    Q_OBJECT

private slots:
    void buildsHttpsRecordingSearchUrl();
    void normalizesNoisyLocalTitles();
    void parsesCreditsAndReleaseCandidates();
    void rejectsMalformedJson();
    void identifiesAndTimesRequests();
    void retriesTemporaryServiceFailureWithBackoff();
    void triesAtMostThreeUniqueQueries();
    void cancelsActiveRequest();
};

void MusicBrainzProviderTest::buildsHttpsRecordingSearchUrl()
{
    const QUrl url = MusicBrainzProvider::buildSearchUrl(
        QStringLiteral("AC/DC: Live"), QStringLiteral("A && B"));
    QCOMPARE(url.scheme(), QStringLiteral("https"));
    QCOMPARE(url.host(), QStringLiteral("musicbrainz.org"));
    QCOMPARE(url.path(), QStringLiteral("/ws/2/recording"));
    const QUrlQuery parameters(url);
    QCOMPARE(parameters.queryItemValue(QStringLiteral("fmt")), QStringLiteral("json"));
    QCOMPARE(parameters.queryItemValue(QStringLiteral("limit")), QStringLiteral("8"));
    const QString query = parameters.queryItemValue(QStringLiteral("query"));
    QVERIFY(query.contains(QStringLiteral("recording:\"AC\\/DC\\: Live\"")));
    QVERIFY(query.contains(QStringLiteral("artist:\"A \\&& B\"")));
}

void MusicBrainzProviderTest::normalizesNoisyLocalTitles()
{
    const auto queryFor = [](const QString &title, const QString &artist) {
        return QUrlQuery(MusicBrainzProvider::buildSearchUrl(title, artist))
            .queryItemValue(QStringLiteral("query"));
    };

    QCOMPARE(queryFor(
                 QStringLiteral("Dua Lipa - Training Season (Live from the Royal Albert Hall) "
                                "[Official Performance Video]"),
                 QStringLiteral("Dua Lipa")),
             QStringLiteral("recording:\"Training Season\" AND artist:\"Dua Lipa\""));
    QCOMPARE(queryFor(
                 QStringLiteral("Zamansızdık - (Akustik) Zeynep Bastık, @m6nifestgirls"),
                 QStringLiteral("Zeynep Bastık")),
             QStringLiteral("recording:\"Zamansızdık\" AND artist:\"Zeynep Bastık\""));
    QCOMPARE(queryFor(
                 QStringLiteral("manifest - Intro & Daha İyi (Live Performance) Ülker Arena"),
                 QStringLiteral("Bilinmeyen sanatçı")),
             QStringLiteral("recording:\"Intro & Daha İyi\" AND artist:\"manifest\""));
    QCOMPARE(queryFor(
                 QStringLiteral("Oğuzhan Koç - Yüzük (Official Music Video)"),
                 QStringLiteral("Esen Music")),
             QStringLiteral("recording:\"Yüzük\" AND artist:\"Oğuzhan Koç\""));
}

void MusicBrainzProviderTest::parsesCreditsAndReleaseCandidates()
{
    const QByteArray payload = R"JSON({
        "recordings": [{
            "id": "recording-id",
            "score": "98",
            "title": "Correct Title",
            "disambiguation": "live, İstanbul",
            "length": 181234,
            "artist-credit": [
                {"name": "Artist A", "joinphrase": " feat. ", "artist": {"name": "Artist A"}},
                {"artist": {"name": "Artist B"}}
            ],
            "releases": [
                {"id": "release-one", "title": "Album One", "disambiguation": "2024 edition"},
                {"id": "release-two", "title": "Album Two"}
            ]
        }]
    })JSON";
    QString error;
    const auto candidates = MusicBrainzProvider::parseSearchResponse(
        payload, 42, 180'000'000, &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(candidates.size(), 2);
    QCOMPARE(candidates.at(0).recordingId, 42);
    QCOMPARE(candidates.at(0).recordingMbid, QStringLiteral("recording-id"));
    QCOMPARE(candidates.at(0).releaseMbid, QStringLiteral("release-one"));
    QCOMPARE(candidates.at(0).title, QStringLiteral("Correct Title"));
    QCOMPARE(candidates.at(0).artist, QStringLiteral("Artist A feat. Artist B"));
    QCOMPARE(candidates.at(0).album, QStringLiteral("Album One"));
    QCOMPARE(candidates.at(0).versionInfo,
             QStringLiteral("live, İstanbul · 2024 edition"));
    QCOMPARE(candidates.at(0).durationUs, 181'234'000);
    QCOMPARE(candidates.at(0).providerScore, 98);
    QCOMPARE(candidates.at(1).album, QStringLiteral("Album Two"));
}

void MusicBrainzProviderTest::rejectsMalformedJson()
{
    QString error;
    const auto candidates = MusicBrainzProvider::parseSearchResponse(
        QByteArrayLiteral("{not-json"), 1, 0, &error);
    QVERIFY(candidates.isEmpty());
    QVERIFY(!error.isEmpty());
}

void MusicBrainzProviderTest::identifiesAndTimesRequests()
{
    FakeNetworkManager network(5'000);
    MusicBrainzProvider provider(&network);
    provider.search(1, QStringLiteral("First"), QStringLiteral("Artist"), 1'000'000);
    QCOMPARE(network.requests.size(), 1);
    const QNetworkRequest first = network.requests.constFirst();
    QCOMPARE(first.rawHeader("Accept"), QByteArrayLiteral("application/json"));
    QCOMPARE(first.rawHeader("User-Agent"),
             QByteArrayLiteral("Ro-Music/" RO_MUSIC_VERSION " (https://github.com/Project-Ro-ASD/Ro-Music)"));
    QCOMPARE(first.transferTimeout(), 15'000);
    // HTTP/2 disables Qt's IPv4/IPv6 fallback; broken IPv6 then times out.
    QCOMPARE(first.attribute(QNetworkRequest::Http2AllowedAttribute).toBool(), false);

    provider.search(2, QStringLiteral("Second"), QStringLiteral("Artist"), 1'000'000);
    QTest::qWait(100);
    QCOMPARE(network.requests.size(), 1);
    QTRY_COMPARE_WITH_TIMEOUT(network.requests.size(), 2, 2'000);
    QVERIFY(network.requestTimes.at(1) - network.requestTimes.at(0) >= 1'000);
    provider.cancel();
}

void MusicBrainzProviderTest::retriesTemporaryServiceFailureWithBackoff()
{
    FakeNetworkManager network;
    network.responseStatuses = {503, 200};
    network.responsePayloads = {
        QByteArrayLiteral("{\"recordings\":[]}"),
        QByteArrayLiteral(R"JSON({"recordings":[{"id":"id","title":"Song"}]})JSON")
    };
    MusicBrainzProvider provider(&network);
    QSignalSpy successSpy(&provider, &MusicBrainzProvider::searchSucceeded);
    QSignalSpy failedSpy(&provider, &MusicBrainzProvider::searchFailed);

    provider.search(1, QStringLiteral("Song"), QStringLiteral("Artist"), 1'000'000);
    QTRY_COMPARE_WITH_TIMEOUT(network.requests.size(), 2, 2'500);
    QTRY_COMPARE_WITH_TIMEOUT(successSpy.count(), 1, 1'000);
    QCOMPARE(failedSpy.count(), 0);
    QCOMPARE(network.requests.size(), 2);
    QVERIFY(network.requestTimes.at(1) - network.requestTimes.at(0) >= 1'000);

    // Global MusicBrainz load shedding: success on the third attempt.
    FakeNetworkManager busyNetwork;
    busyNetwork.responseStatuses = {503, 503, 200};
    busyNetwork.responsePayloads = {
        QByteArrayLiteral("{\"recordings\":[]}"),
        QByteArrayLiteral("{\"recordings\":[]}"),
        QByteArrayLiteral(R"JSON({"recordings":[{"id":"id","title":"Song"}]})JSON")
    };
    MusicBrainzProvider busyProvider(&busyNetwork);
    QSignalSpy busySuccessSpy(&busyProvider, &MusicBrainzProvider::searchSucceeded);
    busyProvider.search(3, QStringLiteral("Song"), QStringLiteral("Artist"), 1'000'000);
    QTRY_COMPARE_WITH_TIMEOUT(busySuccessSpy.count(), 1, 6'000);
    QCOMPARE(busyNetwork.requests.size(), 3);

    // At most four requests (one + three retries), with growing spacing.
    FakeNetworkManager failingNetwork;
    failingNetwork.responseStatuses = {503, 503, 503, 503, 200};
    MusicBrainzProvider failingProvider(&failingNetwork);
    QSignalSpy finalFailureSpy(&failingProvider, &MusicBrainzProvider::searchFailed);
    failingProvider.search(2, QStringLiteral("Song"), QStringLiteral("Artist"), 1'000'000);
    QTRY_COMPARE_WITH_TIMEOUT(finalFailureSpy.count(), 1, 12'000);
    QCOMPARE(failingNetwork.requests.size(), 4);
    QTest::qWait(1'500);
    QCOMPARE(failingNetwork.requests.size(), 4);
    const auto &times = failingNetwork.requestTimes;
    QVERIFY(times.at(1) - times.at(0) >= 1'000);
    QVERIFY(times.at(2) - times.at(1) >= 2'000);
    QVERIFY(times.at(3) - times.at(2) >= 4'000);
    const QString busyMessage = finalFailureSpy.constFirst().at(1).toString();
    QVERIFY2(busyMessage.contains(QStringLiteral("yoğun")), qPrintable(busyMessage));
    QVERIFY2(!busyMessage.contains(QStringLiteral("https://")), qPrintable(busyMessage));
}

void MusicBrainzProviderTest::triesAtMostThreeUniqueQueries()
{
    FakeNetworkManager network;
    MusicBrainzProvider provider(&network);
    QSignalSpy successSpy(&provider, &MusicBrainzProvider::searchSucceeded);

    provider.search(7, QStringLiteral("Oğuzhan Koç - Yüzük (Official Music Video)"),
                    QStringLiteral("Esen Music"), 264'000'000);
    QTRY_COMPARE_WITH_TIMEOUT(successSpy.count(), 1, 4'000);
    QCOMPARE(network.requests.size(), 3);
    QStringList queries;
    for(const QNetworkRequest &request : std::as_const(network.requests)) {
        queries.append(QUrlQuery(request.url()).queryItemValue(QStringLiteral("query")));
    }
    QCOMPARE(queries.at(0), QStringLiteral("recording:\"Yüzük\" AND artist:\"Oğuzhan Koç\""));
    QCOMPARE(queries.at(1), QStringLiteral("recording:\"Oğuzhan Koç \\- Yüzük\" AND artist:\"Esen Music\""));
    QCOMPARE(queries.at(2), QStringLiteral("recording:\"Yüzük\""));
    QCOMPARE(queries.removeDuplicates(), 0);
}

void MusicBrainzProviderTest::cancelsActiveRequest()
{
    FakeNetworkManager network(5'000);
    MusicBrainzProvider provider(&network);
    QSignalSpy failedSpy(&provider, &MusicBrainzProvider::searchFailed);
    provider.search(1, QStringLiteral("Song"), QStringLiteral("Artist"), 1'000'000);
    QVERIFY(provider.busy());
    provider.cancel();
    QVERIFY(!provider.busy());
    QCOMPARE(failedSpy.count(), 0);
}

QTEST_GUILESS_MAIN(MusicBrainzProviderTest)

#include "MusicBrainzProviderTest.moc"
