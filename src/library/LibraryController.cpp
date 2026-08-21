// SPDX-License-Identifier: GPL-3.0-or-later
#include "LibraryController.h"

#include "audio/PlaybackController.h"
#include "library/QueueModel.h"

#include <QDir>
#include <QFileInfo>
#include <QMap>
#include <QStandardPaths>

#include <utility>

namespace RoMusic {
namespace {

QVariantList countedValues(const QMap<QString, int> &values)
{
    QVariantList result;
    for(auto iterator = values.cbegin(); iterator != values.cend(); ++iterator) {
        result.append(QVariantMap{{QStringLiteral("name"), iterator.key()},
                                  {QStringLiteral("count"), iterator.value()}});
    }
    return result;
}

} // namespace

LibraryController::LibraryController(PlaybackController *player, QueueModel *queue,
                                     bool active, QString databasePath,
                                     bool addDefaultMusicRoot, bool autoScan, QObject *parent)
    : QObject(parent)
    , m_player(player)
    , m_queue(queue)
    , m_database(databasePath.isEmpty() ? LibraryDatabase::defaultDatabasePath() : std::move(databasePath))
    , m_repository(m_database)
    , m_model(&m_repository, this)
    , m_scanner(m_database.databasePath(), this)
    , m_active(active)
    , m_addDefaultMusicRoot(addDefaultMusicRoot)
    , m_autoScan(autoScan)
{
    connect(&m_scanner, &LibraryScanner::scanningChanged,
            this, &LibraryController::scanningChanged);
    connect(&m_scanner, &LibraryScanner::libraryChanged, this, [this] {
        refresh();
    });
    connect(&m_scanner, &LibraryScanner::scanFinished, this,
            [this](const LibraryScanSummary &summary) {
        if(!summary.error.isEmpty()) {
            setError(summary.error);
            return;
        }
        if(summary.cancelled) {
            m_statusMessage = QStringLiteral("Kütüphane taraması iptal edildi.");
        } else {
            m_statusMessage = QStringLiteral("%1 dosya bulundu; %2 dosyanın metadata'sı güncellendi.")
                                  .arg(summary.discoveredFiles)
                                  .arg(summary.metadataReadFiles);
        }
        emit statusMessageChanged();
    });
    connect(&m_model, &LibraryModel::errorOccurred, this, &LibraryController::setError);
    connect(m_player, &PlaybackController::currentTrackChanged, this, [this] {
        m_currentPlaybackCounted = false;
        countCurrentPlaybackIfNeeded();
    });
    connect(m_player, &PlaybackController::stateChanged, this, [this] {
        if(m_player->state() == PlaybackController::State::Stopped) {
            m_currentPlaybackCounted = false;
            return;
        }
        countCurrentPlaybackIfNeeded();
    });
    initialize();
}

QObject *LibraryController::model() { return &m_model; }
bool LibraryController::ready() const { return m_ready; }
bool LibraryController::scanning() const { return m_scanner.scanning(); }
QString LibraryController::statusMessage() const { return m_statusMessage; }
QString LibraryController::errorMessage() const { return m_errorMessage; }
QVariantList LibraryController::albums() const { return m_albums; }
QVariantList LibraryController::artists() const { return m_artists; }
QVariantList LibraryController::genres() const { return m_genres; }
QVariantList LibraryController::playlists() const { return m_playlists; }
QVariantList LibraryController::roots() const { return m_roots; }

void LibraryController::initialize()
{
    if(!m_active) {
        return;
    }
    if(!m_database.open()) {
        setError(m_database.lastError());
        return;
    }
    m_ready = true;
    emit readyChanged();

    if(m_addDefaultMusicRoot && m_repository.libraryRoots().isEmpty()) {
        const QString musicPath = QStandardPaths::writableLocation(QStandardPaths::MusicLocation);
        if(QFileInfo(musicPath).isDir()) {
            m_repository.addLibraryRoot(musicPath);
        }
    }

    const SavedQueue saved = m_repository.loadQueue();
    if(!saved.tracks.isEmpty()) {
        QVector<Track> tracks;
        tracks.reserve(saved.tracks.size());
        for(const LibraryTrackRecord &record : saved.tracks) {
            tracks.append(record.track);
        }
        m_player->restoreQueue(std::move(tracks), saved.currentIndex, saved.positionMs, saved.volume);
    }
    refresh();
    updateScannerConfiguration();
    if(m_autoScan && !m_repository.libraryRoots().isEmpty()) {
        m_scanner.start();
    }
}

bool LibraryController::addLibraryFolder(const QUrl &folder)
{
    if(!m_ready || !folder.isLocalFile()) {
        setError(QStringLiteral("Yalnız yerel bir klasör kütüphaneye eklenebilir."));
        return false;
    }
    if(m_repository.addLibraryRoot(folder.toLocalFile()) < 0) {
        setError(m_repository.lastError());
        return false;
    }
    updateScannerConfiguration();
    refreshCollections();
    m_scanner.start();
    return true;
}

bool LibraryController::setRootEnabled(qint64 rootId, bool enabled)
{
    if(!m_repository.setLibraryRootEnabled(rootId, enabled)) {
        setError(m_repository.lastError());
        return false;
    }
    updateScannerConfiguration();
    refresh();
    if(enabled) {
        m_scanner.start();
    }
    return true;
}

bool LibraryController::addExclusion(qint64 rootId, const QUrl &folder)
{
    if(!folder.isLocalFile() || !m_repository.addExclusion(rootId, folder.toLocalFile())) {
        setError(m_repository.lastError().isEmpty()
                     ? QStringLiteral("Hariç tutulacak yerel klasör seçilemedi.")
                     : m_repository.lastError());
        return false;
    }
    updateScannerConfiguration();
    m_scanner.start();
    return true;
}

void LibraryController::rescan()
{
    if(m_ready) {
        m_scanner.start();
    }
}

void LibraryController::refresh()
{
    if(!m_ready) {
        return;
    }
    m_model.refresh();
    refreshCollections();
}

bool LibraryController::playTrack(int row)
{
    const LibraryTrackRecord *record = m_model.recordAt(row);
    if(!record) {
        return false;
    }
    return playRecords({*record});
}

bool LibraryController::addTrackToQueue(int row)
{
    const LibraryTrackRecord *record = m_model.recordAt(row);
    if(!record) {
        return false;
    }
    m_queue->appendTracks({record->track});
    return true;
}

bool LibraryController::playAll()
{
    return playRecords(m_model.records());
}

bool LibraryController::playCollection(const QString &kind, const QString &name)
{
    QVector<LibraryTrackRecord> selected;
    const QVector<LibraryTrackRecord> all = m_repository.tracks();
    for(const LibraryTrackRecord &record : all) {
        const bool matches = (kind == QStringLiteral("album") && record.track.album == name)
            || (kind == QStringLiteral("artist")
                && record.track.artists.contains(name, Qt::CaseInsensitive))
            || (kind == QStringLiteral("genre")
                && record.track.genres.contains(name, Qt::CaseInsensitive));
        if(matches) {
            selected.append(record);
        }
    }
    return playRecords(selected);
}

bool LibraryController::toggleFavorite(int row)
{
    const bool success = m_model.toggleFavorite(row);
    if(success) {
        refreshCollections();
    }
    return success;
}

qint64 LibraryController::createPlaylist(const QString &name)
{
    const qint64 id = m_repository.createPlaylist(name);
    if(id < 0) {
        setError(m_repository.lastError());
        return -1;
    }
    refreshCollections();
    return id;
}

bool LibraryController::deletePlaylist(qint64 playlistId)
{
    if(!m_repository.deletePlaylist(playlistId)) {
        setError(m_repository.lastError());
        return false;
    }
    refreshCollections();
    return true;
}

bool LibraryController::addTrackToPlaylist(int row, qint64 playlistId)
{
    const LibraryTrackRecord *record = m_model.recordAt(row);
    if(!record || !m_repository.addToPlaylist(playlistId, record->recordingId)) {
        setError(m_repository.lastError());
        return false;
    }
    refreshCollections();
    return true;
}

bool LibraryController::playPlaylist(qint64 playlistId)
{
    return playRecords(m_repository.playlistTracks(playlistId));
}

bool LibraryController::saveQueueAsPlaylist(const QString &name)
{
    if(!m_ready || m_queue == nullptr) {
        return false;
    }
    QVector<qint64> recordingIds;
    for(const Track &track : m_queue->tracks()) {
        if(track.id.startsWith(QStringLiteral("library:"))) {
            bool valid = false;
            const qint64 recordingId = track.id.sliced(8).toLongLong(&valid);
            if(valid && recordingId > 0) {
                recordingIds.append(recordingId);
            }
        }
    }
    if(recordingIds.isEmpty()) {
        setError(QStringLiteral("Kuyrukta kütüphaneye kayıtlı bir parça yok."));
        return false;
    }
    const qint64 playlistId = m_repository.createPlaylist(name);
    if(playlistId < 0) {
        setError(m_repository.lastError());
        return false;
    }
    for(const qint64 recordingId : recordingIds) {
        if(!m_repository.addToPlaylist(playlistId, recordingId)) {
            const QString error = m_repository.lastError();
            m_repository.deletePlaylist(playlistId);
            setError(error);
            return false;
        }
    }
    refreshCollections();
    return true;
}

void LibraryController::savePlaybackState()
{
    if(!m_ready) {
        return;
    }
    QVector<Track> tracks;
    tracks.reserve(m_queue->count());
    for(int index = 0; index < m_queue->count(); ++index) {
        if(const Track *track = m_queue->trackAt(index)) {
            tracks.append(*track);
        }
    }
    if(!m_repository.saveQueue(tracks, m_queue->currentIndex(), m_player->positionMs(), m_player->volume())) {
        setError(m_repository.lastError());
    }
}

void LibraryController::updateScannerConfiguration()
{
    const QVector<LibraryRootRecord> roots = m_repository.libraryRoots();
    QHash<qint64, QStringList> exclusionsByRoot;
    for(const LibraryRootRecord &root : roots) {
        exclusionsByRoot.insert(root.id, m_repository.exclusions(root.id));
    }
    m_scanner.setConfiguration(roots, exclusionsByRoot);
}

void LibraryController::refreshCollections()
{
    QMap<QString, int> albums;
    QMap<QString, int> artists;
    QMap<QString, int> genres;
    const QVector<LibraryTrackRecord> all = m_repository.tracks();
    for(const LibraryTrackRecord &record : all) {
        if(!record.track.album.isEmpty()) {
            ++albums[record.track.album];
        }
        for(const QString &artist : record.track.artists) {
            ++artists[artist];
        }
        for(const QString &genre : record.track.genres) {
            ++genres[genre];
        }
    }
    m_albums = countedValues(albums);
    m_artists = countedValues(artists);
    m_genres = countedValues(genres);

    m_playlists.clear();
    for(const PlaylistRecord &playlist : m_repository.playlists()) {
        m_playlists.append(QVariantMap{{QStringLiteral("id"), playlist.id},
                                       {QStringLiteral("name"), playlist.name},
                                       {QStringLiteral("count"), playlist.trackCount}});
    }
    m_roots.clear();
    for(const LibraryRootRecord &root : m_repository.libraryRoots()) {
        m_roots.append(QVariantMap{{QStringLiteral("id"), root.id},
                                   {QStringLiteral("path"), root.path},
                                   {QStringLiteral("enabled"), root.enabled}});
    }
    emit collectionsChanged();
}

void LibraryController::setError(const QString &message)
{
    if(message.isEmpty() || m_errorMessage == message) {
        return;
    }
    m_errorMessage = message;
    emit errorMessageChanged();
}

bool LibraryController::playRecords(const QVector<LibraryTrackRecord> &records)
{
    if(records.isEmpty()) {
        return false;
    }
    QVector<Track> tracks;
    tracks.reserve(records.size());
    for(const LibraryTrackRecord &record : records) {
        tracks.append(record.track);
    }
    m_queue->clear();
    m_queue->appendTracks(std::move(tracks));
    m_player->playIndex(0);
    return true;
}

void LibraryController::countCurrentPlaybackIfNeeded()
{
    if(m_player->state() != PlaybackController::State::Playing || m_currentPlaybackCounted) {
        return;
    }
    const QString id = m_player->currentTrackId();
    if(!id.startsWith(QStringLiteral("library:"))) {
        return;
    }
    bool valid = false;
    const qint64 recordingId = id.sliced(8).toLongLong(&valid);
    if(valid && m_repository.markPlayed(recordingId)) {
        m_currentPlaybackCounted = true;
        m_model.refresh();
    }
}

} // namespace RoMusic
