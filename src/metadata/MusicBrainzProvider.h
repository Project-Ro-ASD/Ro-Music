// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "metadata/MetadataCandidate.h"
#include "metadata/MetadataMatcher.h"

#include <QElapsedTimer>
#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QUrl>

#include <optional>

class QNetworkReply;

namespace RoMusic {

class MusicBrainzProvider final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)

public:
    explicit MusicBrainzProvider(QNetworkAccessManager *network = nullptr,
                                 QObject *parent = nullptr);

    bool busy() const;
    void search(qint64 recordingId, const QString &title, const QString &artist,
                qint64 durationUs);
    void cancel();

    static QUrl buildSearchUrl(const QString &title, const QString &artist);
    static QList<MetadataCandidate> parseSearchResponse(const QByteArray &payload,
                                                        qint64 recordingId,
                                                        qint64 localDurationUs,
                                                        QString *errorMessage = nullptr);

signals:
    void busyChanged();
    void searchSucceeded(qint64 recordingId, const QString &queryTitle,
                         const QString &queryArtist,
                         const QList<RoMusic::MetadataCandidate> &candidates);
    void searchFailed(qint64 recordingId, const QString &message);

private:
    struct PendingSearch {
        qint64 recordingId = -1;
        QList<MetadataSearchTerms> attempts;
        qsizetype attemptIndex = 0;
        qint64 durationUs = 0;
        int retryCount = 0;
    };

    void setBusy(bool busy);
    void startPendingSearch();
    static QUrl buildSearchUrlForTerms(const MetadataSearchTerms &terms);
    static QString escapedLuceneTerm(const QString &value);

    QNetworkAccessManager *m_network = nullptr;
    QNetworkAccessManager m_ownedNetwork;
    QPointer<QNetworkReply> m_reply;
    QTimer m_scheduleTimer;
    QElapsedTimer m_lastRequestStart;
    std::optional<PendingSearch> m_pendingSearch;
    bool m_busy = false;
};

} // namespace RoMusic
