// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "library/LibraryDatabase.h"
#include "library/CollectionListModel.h"
#include "library/LibraryModel.h"
#include "library/LibraryRepository.h"
#include "library/LibraryScanner.h"
#include "metadata/MusicBrainzProvider.h"

#include <QObject>
#include <QVariantList>

namespace RoMusic {

class PlaybackController;
class QueueModel;

class LibraryController final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QObject *model READ model CONSTANT)
    Q_PROPERTY(bool ready READ ready NOTIFY readyChanged)
    Q_PROPERTY(bool scanning READ scanning NOTIFY scanningChanged)
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY statusMessageChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorMessageChanged)
    Q_PROPERTY(QObject *albums READ albums CONSTANT)
    Q_PROPERTY(QObject *artists READ artists CONSTANT)
    Q_PROPERTY(QObject *genres READ genres CONSTANT)
    Q_PROPERTY(QVariantList playlists READ playlists NOTIFY collectionsChanged)
    Q_PROPERTY(QVariantList playlistCovers READ playlistCovers CONSTANT)
    Q_PROPERTY(QVariantList roots READ roots NOTIFY collectionsChanged)
    Q_PROPERTY(bool metadataSearching READ metadataSearching NOTIFY metadataChanged)
    Q_PROPERTY(QVariantList metadataSuggestions READ metadataSuggestions NOTIFY metadataChanged)
    Q_PROPERTY(QString metadataStatusMessage READ metadataStatusMessage NOTIFY metadataChanged)

public:
    explicit LibraryController(PlaybackController *player, QueueModel *queue,
                               bool active = true, QString databasePath = {},
                               bool addDefaultMusicRoot = true, bool autoScan = true,
                               QObject *parent = nullptr);

    QObject *model();
    bool ready() const;
    bool scanning() const;
    QString statusMessage() const;
    QString errorMessage() const;
    QObject *albums();
    QObject *artists();
    QObject *genres();
    QVariantList playlists() const;
    QVariantList playlistCovers() const;
    QVariantList roots() const;
    bool metadataSearching() const;
    QVariantList metadataSuggestions() const;
    QString metadataStatusMessage() const;

    Q_INVOKABLE bool addLibraryFolder(const QUrl &folder);
    Q_INVOKABLE bool addLibraryFolders(const QList<QUrl> &folders);
    Q_INVOKABLE QVariantMap classifyLocalDrop(const QList<QUrl> &urls) const;
    Q_INVOKABLE bool setRootEnabled(qint64 rootId, bool enabled);
    Q_INVOKABLE bool addExclusion(qint64 rootId, const QUrl &folder);
    Q_INVOKABLE void rescan();
    Q_INVOKABLE void refresh();
    Q_INVOKABLE bool playTrack(int row);
    Q_INVOKABLE bool addTrackToQueue(int row);
    Q_INVOKABLE bool playAll();
    Q_INVOKABLE bool playCollection(const QString &kind, const QString &name);
    Q_INVOKABLE QVariantList collectionTracks(const QString &kind, const QString &name);
    Q_INVOKABLE bool playCollectionRecording(const QString &kind, const QString &name,
                                              qint64 recordingId);
    Q_INVOKABLE bool toggleFavorite(int row);
    Q_INVOKABLE qint64 createPlaylist(const QString &name);
    Q_INVOKABLE qint64 createPlaylistWithRecording(const QString &name, qint64 recordingId);
    Q_INVOKABLE bool deletePlaylist(qint64 playlistId);
    Q_INVOKABLE bool addTrackToPlaylist(int row, qint64 playlistId);
    Q_INVOKABLE bool addRecordingToPlaylist(qint64 recordingId, qint64 playlistId);
    Q_INVOKABLE QVariantList playlistSelectionTracks(qint64 playlistId);
    Q_INVOKABLE bool addRecordingsToPlaylist(qint64 playlistId,
                                              const QVariantList &recordingIds);
    Q_INVOKABLE bool playlistContainsRecording(qint64 playlistId, qint64 recordingId);
    Q_INVOKABLE QVariantList playlistTracks(qint64 playlistId);
    Q_INVOKABLE bool removePlaylistTrack(qint64 playlistId, int position);
    Q_INVOKABLE bool togglePlaylistTrackFavorite(qint64 playlistId, int position);
    Q_INVOKABLE bool playPlaylistTrack(qint64 playlistId, int position);
    Q_INVOKABLE bool playPlaylist(qint64 playlistId);
    Q_INVOKABLE bool shufflePlaylist(qint64 playlistId);
    Q_INVOKABLE bool setPlaylistCover(qint64 playlistId, const QString &coverKey);
    Q_INVOKABLE bool saveQueueAsPlaylist(const QString &name);
    Q_INVOKABLE void searchMetadata(qint64 recordingId, bool forceRefresh = false);
    Q_INVOKABLE void searchMetadataWithTerms(qint64 recordingId,
                                              const QString &title,
                                              const QString &artist);
    Q_INVOKABLE void cancelMetadataSearch();
    Q_INVOKABLE bool acceptMetadataSuggestion(int index);
    Q_INVOKABLE bool clearMetadataSelection(qint64 recordingId);
    Q_INVOKABLE void savePlaybackState();

signals:
    void readyChanged();
    void scanningChanged();
    void statusMessageChanged();
    void errorMessageChanged();
    void collectionsChanged();
    void metadataChanged();

private:
    void initialize();
    void updateScannerConfiguration();
    void refreshCollections();
    void refreshMetadataSuggestions();
    void performMetadataSearch(qint64 recordingId, bool forceRefresh,
                               const QString &overrideTitle = {},
                               const QString &overrideArtist = {});
    void setError(const QString &message);
    bool playRecords(const QVector<LibraryTrackRecord> &records, int startIndex = 0);
    QVector<LibraryTrackRecord> recordsForCollection(const QString &kind,
                                                     const QString &name);
    void countCurrentPlaybackIfNeeded();
    void updateAutomaticPlaylistCover(qint64 playlistId);
    QString recommendedPlaylistCover(qint64 playlistId,
                                     const QVector<LibraryTrackRecord> &records) const;

    PlaybackController *m_player = nullptr;
    QueueModel *m_queue = nullptr;
    LibraryDatabase m_database;
    LibraryRepository m_repository;
    LibraryModel m_model;
    LibraryScanner m_scanner;
    MusicBrainzProvider m_musicBrainz;
    CollectionListModel m_albums;
    CollectionListModel m_artists;
    CollectionListModel m_genres;
    QVariantList m_playlists;
    QVariantList m_roots;
    QVariantList m_metadataSuggestions;
    QString m_metadataStatusMessage;
    qint64 m_metadataRecordingId = -1;
    QString m_statusMessage;
    QString m_errorMessage;
    bool m_ready = false;
    bool m_active = true;
    bool m_addDefaultMusicRoot = true;
    bool m_autoScan = true;
    bool m_currentPlaybackCounted = false;
};

} // namespace RoMusic
