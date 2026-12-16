// SPDX-License-Identifier: GPL-3.0-or-later
#include "MusicBrainzProvider.h"

#include "metadata/MetadataMatcher.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSet>
#include <QUrlQuery>

#include <algorithm>

namespace RoMusic {
namespace {

constexpr qint64 MinimumRequestIntervalMs = 1100;
// Automatic retries after 429/503 for one query: 1 request + 3 retries.
constexpr int MaximumBusyRetries = 3;
constexpr qint64 MaximumResponseBytes = 2 * 1024 * 1024;

QString artistCredit(const QJsonArray &credits)
{
    QString result;
    for(const QJsonValue &value : credits) {
        const QJsonObject credit = value.toObject();
        QString name = credit.value(QStringLiteral("name")).toString();
        if(name.isEmpty()) {
            name = credit.value(QStringLiteral("artist")).toObject()
                       .value(QStringLiteral("name")).toString();
        }
        result += name;
        result += credit.value(QStringLiteral("joinphrase")).toString();
    }
    return result.trimmed();
}

} // namespace

MusicBrainzProvider::MusicBrainzProvider(QNetworkAccessManager *network, QObject *parent)
    : QObject(parent)
    , m_network(network ? network : &m_ownedNetwork)
{
    m_scheduleTimer.setSingleShot(true);
    connect(&m_scheduleTimer, &QTimer::timeout,
            this, &MusicBrainzProvider::startPendingSearch);
}

bool MusicBrainzProvider::busy() const
{
    return m_busy;
}

void MusicBrainzProvider::search(qint64 recordingId, const QString &title,
                                 const QString &artist, qint64 durationUs)
{
    cancel();
    if(recordingId <= 0 || title.trimmed().isEmpty()) {
        emit searchFailed(recordingId, QStringLiteral("Arama için geçerli parça bilgisi bulunamadı."));
        return;
    }
    const QList<MetadataSearchTerms> plan = MetadataMatcher::queryPlan(title, artist);
    if(plan.isEmpty()) {
        emit searchFailed(recordingId, QStringLiteral("Arama için kullanılabilir sorgu üretilemedi."));
        return;
    }
    m_pendingSearch = PendingSearch{recordingId, plan, 0, durationUs, 0};
    setBusy(true);
    const qint64 waitMs = m_lastRequestStart.isValid()
        ? std::max<qint64>(0, MinimumRequestIntervalMs - m_lastRequestStart.elapsed()) : 0;
    if(waitMs > 0) {
        m_scheduleTimer.start(waitMs);
    } else {
        startPendingSearch();
    }
}

void MusicBrainzProvider::cancel()
{
    m_scheduleTimer.stop();
    m_pendingSearch.reset();
    if(m_reply) {
        m_reply->disconnect(this);
        m_reply->abort();
        m_reply->deleteLater();
        m_reply.clear();
    }
    setBusy(false);
}

QUrl MusicBrainzProvider::buildSearchUrl(const QString &title, const QString &artist)
{
    const QList<MetadataSearchTerms> plan = MetadataMatcher::queryPlan(title, artist);
    return plan.isEmpty() ? QUrl{} : buildSearchUrlForTerms(plan.constFirst());
}

QUrl MusicBrainzProvider::buildSearchUrlForTerms(const MetadataSearchTerms &terms)
{
    QUrl url(QStringLiteral("https://musicbrainz.org/ws/2/recording"));
    QString query = QStringLiteral("recording:\"%1\"").arg(escapedLuceneTerm(terms.title));
    if(!terms.artist.isEmpty()) {
        query += QStringLiteral(" AND artist:\"%1\"").arg(escapedLuceneTerm(terms.artist));
    }
    QUrlQuery parameters;
    parameters.addQueryItem(QStringLiteral("query"), query);
    parameters.addQueryItem(QStringLiteral("fmt"), QStringLiteral("json"));
    parameters.addQueryItem(QStringLiteral("limit"), QStringLiteral("8"));
    url.setQuery(parameters);
    return url;
}

QList<MetadataCandidate> MusicBrainzProvider::parseSearchResponse(
    const QByteArray &payload, qint64 recordingId, qint64 localDurationUs,
    QString *errorMessage)
{
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(payload, &parseError);
    if(parseError.error != QJsonParseError::NoError || !document.isObject()) {
        if(errorMessage) {
            *errorMessage = QStringLiteral("MusicBrainz yanıtı geçerli JSON değil: %1")
                                .arg(parseError.errorString());
        }
        return {};
    }

    QList<MetadataCandidate> result;
    QSet<QString> seen;
    const QJsonArray recordings = document.object().value(QStringLiteral("recordings")).toArray();
    for(const QJsonValue &recordingValue : recordings) {
        const QJsonObject recording = recordingValue.toObject();
        const QString recordingMbid = recording.value(QStringLiteral("id")).toString();
        const QString title = recording.value(QStringLiteral("title")).toString().trimmed();
        if(recordingMbid.isEmpty() || title.isEmpty()) {
            continue;
        }
        const QString artist = artistCredit(recording.value(QStringLiteral("artist-credit")).toArray());
        const QString recordingVersion = recording.value(QStringLiteral("disambiguation"))
                                             .toString().trimmed();
        const qint64 durationUs = recording.value(QStringLiteral("length")).toVariant().toLongLong() * 1000;
        const int score = std::clamp(recording.value(QStringLiteral("score")).toVariant().toInt(), 0, 100);
        const QJsonArray releases = recording.value(QStringLiteral("releases")).toArray();

        const auto appendCandidate = [&](const QString &releaseMbid, const QString &album,
                                         const QString &releaseVersion) {
            const QString providerItemId = releaseMbid.isEmpty()
                ? recordingMbid : recordingMbid + QLatin1Char(':') + releaseMbid;
            if(seen.contains(providerItemId) || result.size() >= 12) {
                return;
            }
            seen.insert(providerItemId);
            MetadataCandidate candidate;
            candidate.recordingId = recordingId;
            candidate.provider = QStringLiteral("musicbrainz");
            candidate.providerItemId = providerItemId;
            candidate.recordingMbid = recordingMbid;
            candidate.releaseMbid = releaseMbid;
            candidate.title = title;
            candidate.artist = artist;
            candidate.album = album.trimmed();
            candidate.versionInfo = recordingVersion;
            if(!releaseVersion.trimmed().isEmpty()
               && !candidate.versionInfo.contains(releaseVersion.trimmed(), Qt::CaseInsensitive)) {
                candidate.versionInfo += candidate.versionInfo.isEmpty()
                    ? releaseVersion.trimmed()
                    : QStringLiteral(" · ") + releaseVersion.trimmed();
            }
            candidate.durationUs = durationUs > 0 ? durationUs : localDurationUs;
            candidate.providerScore = score;
            result.append(candidate);
        };

        if(releases.isEmpty()) {
            appendCandidate({}, {}, {});
        } else {
            int releaseCount = 0;
            for(const QJsonValue &releaseValue : releases) {
                const QJsonObject release = releaseValue.toObject();
                appendCandidate(release.value(QStringLiteral("id")).toString(),
                                release.value(QStringLiteral("title")).toString(),
                                release.value(QStringLiteral("disambiguation")).toString());
                if(++releaseCount >= 3 || result.size() >= 12) {
                    break;
                }
            }
        }
        if(result.size() >= 12) {
            break;
        }
    }
    if(errorMessage) {
        errorMessage->clear();
    }
    return result;
}

void MusicBrainzProvider::setBusy(bool busy)
{
    if(m_busy == busy) {
        return;
    }
    m_busy = busy;
    emit busyChanged();
}

void MusicBrainzProvider::startPendingSearch()
{
    if(!m_pendingSearch.has_value()) {
        setBusy(false);
        return;
    }
    const PendingSearch search = *m_pendingSearch;
    m_pendingSearch.reset();
    if(search.attemptIndex < 0 || search.attemptIndex >= search.attempts.size()) {
        setBusy(false);
        return;
    }
    const MetadataSearchTerms terms = search.attempts.at(search.attemptIndex);

    QNetworkRequest request(buildSearchUrlForTerms(terms));
    request.setRawHeader("Accept", "application/json");
    request.setRawHeader("User-Agent",
                         "Ro-Music/" RO_MUSIC_VERSION " (https://github.com/Project-Ro-ASD/Ro-Music)");
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::NoLessSafeRedirectPolicy);
    // HTTP/2 uses a single connection, so Qt cannot race IPv4 against IPv6.
    // On networks with a broken IPv6 route that connection hangs ~30 s, past
    // the transfer timeout. HTTP/1.1 keeps Qt's dual-stack fallback; at one
    // request per second nothing is lost.
    request.setAttribute(QNetworkRequest::Http2AllowedAttribute, false);
    request.setTransferTimeout(15'000);
    m_lastRequestStart.restart();
    m_reply = m_network->get(request);
    connect(m_reply, &QNetworkReply::finished, this,
            [this, search, terms] {
        QNetworkReply *reply = m_reply.data();
        m_reply.clear();
        if(!reply) {
            setBusy(false);
            return;
        }
        const auto cleanup = [reply] { reply->deleteLater(); };
        if(reply->error() != QNetworkReply::NoError) {
            const int httpStatus = reply->attribute(
                QNetworkRequest::HttpStatusCodeAttribute).toInt();
            if((httpStatus == 429 || httpStatus == 503)
               && search.retryCount < MaximumBusyRetries) {
                bool validRetryAfter = false;
                const int retryAfterSeconds = reply->rawHeader("Retry-After").toInt(
                    &validRetryAfter);
                // MusicBrainz sheds load globally with 503 + Retry-After: 1.
                // Back off exponentially (1.1 s, 2.2 s, 4.4 s) and never go
                // below the server's own Retry-After or the 1 req/s limit.
                const qint64 backoffMs = MinimumRequestIntervalMs << search.retryCount;
                const qint64 serverDelayMs = validRetryAfter
                    ? std::max<qint64>(backoffMs,
                                       std::clamp<qint64>(retryAfterSeconds * 1000LL,
                                                          MinimumRequestIntervalMs, 15'000))
                    : std::max<qint64>(backoffMs, 1'600);
                const qint64 rateLimitDelayMs = m_lastRequestStart.isValid()
                    ? std::max<qint64>(0, MinimumRequestIntervalMs
                                             - m_lastRequestStart.elapsed())
                    : 0;
                PendingSearch retry = search;
                ++retry.retryCount;
                m_pendingSearch = retry;
                cleanup();
                m_scheduleTimer.start(std::max(serverDelayMs, rateLimitDelayMs));
                return;
            }
            QString message;
            switch(reply->error()) {
            case QNetworkReply::OperationCanceledError:
                message = QStringLiteral("MusicBrainz araması iptal edildi.");
                break;
            case QNetworkReply::TimeoutError:
                message = QStringLiteral("MusicBrainz zamanında yanıt vermedi. "
                                         "İnternet bağlantını kontrol edip Yenile ile tekrar dene.");
                break;
            case QNetworkReply::HostNotFoundError:
            case QNetworkReply::ConnectionRefusedError:
            case QNetworkReply::NetworkSessionFailedError:
            case QNetworkReply::TemporaryNetworkFailureError:
            case QNetworkReply::UnknownNetworkError:
                message = QStringLiteral("MusicBrainz'e bağlanılamadı. "
                                         "İnternet bağlantını kontrol edip Yenile ile tekrar dene.");
                break;
            default:
                if(httpStatus == 429 || httpStatus == 503) {
                    message = QStringLiteral("MusicBrainz şu anda yoğun ve isteği geri çevirdi. "
                                             "Birkaç saniye sonra Yenile ile tekrar dene.");
                } else if(httpStatus > 0) {
                    message = QStringLiteral("MusicBrainz isteği başarısız oldu (HTTP %1). "
                                             "Daha sonra tekrar dene.").arg(httpStatus);
                } else {
                    message = QStringLiteral("MusicBrainz isteği başarısız oldu. "
                                             "Daha sonra tekrar dene.");
                }
                break;
            }
            cleanup();
            setBusy(false);
            emit searchFailed(search.recordingId, message);
            return;
        }
        const QByteArray payload = reply->readAll();
        cleanup();
        if(payload.size() > MaximumResponseBytes) {
            setBusy(false);
            emit searchFailed(search.recordingId,
                              QStringLiteral("MusicBrainz yanıtı güvenli boyut sınırını aştı."));
            return;
        }
        QString parseError;
        const QList<MetadataCandidate> candidates = parseSearchResponse(
            payload, search.recordingId, search.durationUs, &parseError);
        if(!parseError.isEmpty()) {
            setBusy(false);
            emit searchFailed(search.recordingId, parseError);
            return;
        }
        if(candidates.isEmpty() && search.attemptIndex + 1 < search.attempts.size()) {
            PendingSearch next = search;
            ++next.attemptIndex;
            next.retryCount = 0;
            m_pendingSearch = next;
            const qint64 waitMs = m_lastRequestStart.isValid()
                ? std::max<qint64>(0, MinimumRequestIntervalMs
                                         - m_lastRequestStart.elapsed())
                : 0;
            m_scheduleTimer.start(waitMs);
            return;
        }
        setBusy(false);
        emit searchSucceeded(search.recordingId, terms.title, terms.artist, candidates);
    });
}

QString MusicBrainzProvider::escapedLuceneTerm(const QString &value)
{
    QString escaped;
    escaped.reserve(value.size() * 2);
    for(const QChar character : value.trimmed()) {
        if(QStringLiteral("+-!(){}[]^\"~*?:\\/").contains(character)) {
            escaped += QLatin1Char('\\');
        }
        escaped += character;
    }
    escaped.replace(QStringLiteral("&&"), QStringLiteral("\\&&"));
    escaped.replace(QStringLiteral("||"), QStringLiteral("\\||"));
    return escaped;
}

} // namespace RoMusic
