// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "library/Track.h"
#include "metadata/MetadataCandidate.h"

#include <QList>
#include <QMap>
#include <QSet>
#include <QStringList>
#include <QVector>

namespace RoMusic {

class LibraryDatabase;

struct LibraryRootRecord
{
    qint64 id = -1;
    QString path;
    bool enabled = true;
    qint64 scanGeneration = 0;
};

struct LibraryTrackRecord
{
    qint64 recordingId = -1;
    qint64 mediaFileId = -1;
    qint64 libraryRootId = -1;
    Track track;
    bool favorite = false;
    int playCount = 0;
    qint64 lastPlayedAt = 0;
};

struct PlaylistRecord
{
    qint64 id = -1;
    QString name;
    int trackCount = 0;
    QString coverKey;
    bool coverCustom = false;
};

struct SavedQueue
{
    QVector<LibraryTrackRecord> tracks;
    int currentIndex = -1;
    qint64 positionMs = 0;
    double volume = 1.0;
};

enum class LibraryCollectionKind {
    Album,
    Artist,
    Genre,
};

class LibraryRepository final
{
public:
    explicit LibraryRepository(LibraryDatabase &database);

    QString lastError() const;

    qint64 addLibraryRoot(const QString &path);
    bool setLibraryRootEnabled(qint64 rootId, bool enabled);
    QVector<LibraryRootRecord> libraryRoots();

    bool addExclusion(qint64 rootId, const QString &path);
    bool removeExclusion(qint64 rootId, const QString &path);
    QStringList exclusions(qint64 rootId);

    qint64 beginScan(qint64 rootId);
    bool fileNeedsScan(qint64 rootId, const QString &path, qint64 sizeBytes, qint64 modifiedMs);
    bool markFileSeen(qint64 rootId, const QString &path, qint64 scanGeneration);
    qint64 upsertScannedTrack(qint64 rootId, const Track &track, qint64 sizeBytes,
                              qint64 modifiedMs, qint64 scanGeneration);
    bool finishScan(qint64 rootId, qint64 scanGeneration);

    QVector<LibraryTrackRecord> tracks(const QString &search = {}, bool favoritesOnly = false,
                                       int limit = 0, const QString &sortMode = {});
    QMap<QString, int> collectionCounts(LibraryCollectionKind kind);
    QVector<MetadataCandidate> metadataCandidates(qint64 recordingId,
                                                  const QString &provider = {});
    bool metadataCacheFresh(qint64 recordingId, const QString &provider,
                            qint64 maximumAgeSeconds);
    bool storeMetadataCandidates(qint64 recordingId, const QString &provider,
                                 const QString &queryTitle, const QString &queryArtist,
                                 const QList<MetadataCandidate> &candidates);
    qint64 selectedMetadataCandidateId(qint64 recordingId);
    bool selectMetadataCandidate(qint64 recordingId, qint64 candidateId);
    bool clearMetadataSelection(qint64 recordingId);
    bool setFavorite(qint64 recordingId, bool favorite);
    bool markPlayed(qint64 recordingId, qint64 playedAt = 0);

    qint64 createPlaylist(const QString &name);
    bool deletePlaylist(qint64 playlistId);
    QVector<PlaylistRecord> playlists();
    bool setPlaylistCover(qint64 playlistId, const QString &coverKey, bool custom);
    bool playlistContains(qint64 playlistId, qint64 recordingId);
    QSet<qint64> playlistRecordingIds(qint64 playlistId);
    bool addToPlaylist(qint64 playlistId, qint64 recordingId);
    bool addManyToPlaylist(qint64 playlistId, const QVector<qint64> &recordingIds);
    bool removeFromPlaylist(qint64 playlistId, int position);
    QVector<LibraryTrackRecord> playlistTracks(qint64 playlistId);
    QVector<int> playlistTrackPositions(qint64 playlistId);

    bool saveQueue(const QVector<Track> &tracks, int currentIndex,
                   qint64 positionMs, double volume);
    SavedQueue loadQueue();

private:
    QString normalizedPath(const QString &path) const;
    bool beginTransaction();
    bool commitTransaction();
    void rollbackTransaction();
    void setDatabaseError(const QString &context);

    LibraryDatabase &m_database;
    QString m_lastError;
};

} // namespace RoMusic
