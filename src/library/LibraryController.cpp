// SPDX-License-Identifier: GPL-3.0-or-later
#include "LibraryController.h"

#include "audio/PlaybackController.h"
#include "library/QueueModel.h"

#include <QDir>
#include <QFileInfo>
#include <QRandomGenerator>
#include <QSet>
#include <QStandardPaths>

#include <iterator>
#include <random>
#include <utility>

namespace RoMusic {
namespace {

const QString MusicBrainzSearchProvider = QStringLiteral("musicbrainz-search-v4");

QVariantMap playlistTrackValue(const LibraryTrackRecord &record, int position)
{
    return {{QStringLiteral("position"), position},
            {QStringLiteral("recordingId"), record.recordingId},
            {QStringLiteral("title"), record.track.title},
            {QStringLiteral("artist"), record.track.artist},
            {QStringLiteral("artists"), record.track.artists},
            {QStringLiteral("album"), record.track.album},
            {QStringLiteral("genre"), record.track.genre},
            {QStringLiteral("durationMs"), record.track.durationUs / 1000},
            {QStringLiteral("coverUrl"), record.track.coverUrl},
            {QStringLiteral("favorite"), record.favorite}};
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
    , m_musicBrainz(nullptr)
    , m_albums(this)
    , m_artists(this)
    , m_genres(this)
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
    connect(&m_musicBrainz, &MusicBrainzProvider::busyChanged,
            this, &LibraryController::metadataChanged);
    connect(&m_musicBrainz, &MusicBrainzProvider::searchSucceeded, this,
            [this](qint64 recordingId, const QString &queryTitle,
                   const QString &queryArtist,
                   const QList<MetadataCandidate> &candidates) {
        if(!m_repository.storeMetadataCandidates(recordingId, MusicBrainzSearchProvider,
                                                 queryTitle, queryArtist, candidates)) {
            m_metadataStatusMessage = m_repository.lastError();
        } else if(recordingId == m_metadataRecordingId) {
            refreshMetadataSuggestions();
            m_metadataStatusMessage = candidates.isEmpty()
                ? QStringLiteral("MusicBrainz eşleşmesi bulunamadı.")
                : QStringLiteral("MusicBrainz'den %1 öneri alındı.").arg(candidates.size());
        }
        emit metadataChanged();
    });
    connect(&m_musicBrainz, &MusicBrainzProvider::searchFailed, this,
            [this](qint64 recordingId, const QString &message) {
        if(recordingId == m_metadataRecordingId) {
            m_metadataStatusMessage = message;
            emit metadataChanged();
        }
    });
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
QObject *LibraryController::albums() { return &m_albums; }
QObject *LibraryController::artists() { return &m_artists; }
QObject *LibraryController::genres() { return &m_genres; }
QVariantList LibraryController::playlists() const { return m_playlists; }
QVariantList LibraryController::playlistCovers() const
{
    return {QStringLiteral("vinyl"), QStringLiteral("compact-disc"), QStringLiteral("cassette"),
            QStringLiteral("music-note"), QStringLiteral("guitar"), QStringLiteral("piano"),
            QStringLiteral("drums"), QStringLiteral("headphones"), QStringLiteral("microphone"),
            QStringLiteral("waveform"), QStringLiteral("speaker"), QStringLiteral("trumpet")};
}
QVariantList LibraryController::roots() const { return m_roots; }
bool LibraryController::metadataSearching() const { return m_musicBrainz.busy(); }
QVariantList LibraryController::metadataSuggestions() const { return m_metadataSuggestions; }
QString LibraryController::metadataStatusMessage() const { return m_metadataStatusMessage; }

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
    return addLibraryFolders({folder});
}

bool LibraryController::addLibraryFolders(const QList<QUrl> &folders)
{
    if(!m_ready || folders.isEmpty()) {
        setError(QStringLiteral("En az bir yerel müzik klasörü seçilmelidir."));
        return false;
    }
    for(const QUrl &folder : folders) {
        if(!folder.isLocalFile() || !QFileInfo(folder.toLocalFile()).isDir()) {
            setError(QStringLiteral("Yalnız yerel bir klasör kütüphaneye eklenebilir."));
            return false;
        }
    }
    for(const QUrl &folder : folders) {
        if(m_repository.addLibraryRoot(folder.toLocalFile()) < 0) {
            setError(m_repository.lastError());
            return false;
        }
    }
    updateScannerConfiguration();
    refreshCollections();
    m_scanner.start();
    return true;
}

/*
 * Dropped folders are classified separately so QML can ask for explicit
 * consent before a potentially expensive recursive library scan.
 */
QVariantMap LibraryController::classifyLocalDrop(const QList<QUrl> &urls) const
{
    static const QSet<QString> supportedExtensions = {
        QStringLiteral("mp3"), QStringLiteral("flac"), QStringLiteral("wav"),
        QStringLiteral("ogg"), QStringLiteral("opus"), QStringLiteral("m4a"),
        QStringLiteral("aac"),
    };
    QVariantList files;
    QVariantList folders;
    for(const QUrl &url : urls) {
        if(!url.isLocalFile()) {
            continue;
        }
        const QFileInfo info(url.toLocalFile());
        if(info.isDir()) {
            folders.append(QUrl::fromLocalFile(info.absoluteFilePath()));
        } else if(info.isFile()
                  && supportedExtensions.contains(info.suffix().toLower())) {
            files.append(QUrl::fromLocalFile(info.absoluteFilePath()));
        }
    }
    return {
        {QStringLiteral("files"), files},
        {QStringLiteral("folders"), folders},
    };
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
    return playRecords(recordsForCollection(kind, name));
}

QVariantList LibraryController::collectionTracks(const QString &kind, const QString &name)
{
    QVariantList result;
    const QVector<LibraryTrackRecord> records = recordsForCollection(kind, name);
    result.reserve(records.size());
    for(qsizetype index = 0; index < records.size(); ++index) {
        result.append(playlistTrackValue(records.at(index), static_cast<int>(index)));
    }
    return result;
}

bool LibraryController::playCollectionRecording(const QString &kind, const QString &name,
                                                  qint64 recordingId)
{
    const QVector<LibraryTrackRecord> records = recordsForCollection(kind, name);
    const auto iterator = std::find_if(records.cbegin(), records.cend(),
                                       [recordingId](const LibraryTrackRecord &record) {
        return record.recordingId == recordingId;
    });
    if(iterator == records.cend()) {
        setError(QStringLiteral("Seçili koleksiyon parçası artık bulunamıyor."));
        return false;
    }
    return playRecords(records, static_cast<int>(std::distance(records.cbegin(), iterator)));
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
    updateAutomaticPlaylistCover(id);
    refreshCollections();
    return id;
}

qint64 LibraryController::createPlaylistWithRecording(const QString &name, qint64 recordingId)
{
    const qint64 playlistId = createPlaylist(name);
    if(playlistId < 0) {
        return -1;
    }
    if(!m_repository.addToPlaylist(playlistId, recordingId)) {
        const QString error = m_repository.lastError();
        m_repository.deletePlaylist(playlistId);
        refreshCollections();
        setError(error.isEmpty() ? QStringLiteral("Seçili parça yeni listeye eklenemedi.") : error);
        return -1;
    }
    updateAutomaticPlaylistCover(playlistId);
    refreshCollections();
    return playlistId;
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
    return record && addRecordingToPlaylist(record->recordingId, playlistId);
}

bool LibraryController::addRecordingToPlaylist(qint64 recordingId, qint64 playlistId)
{
    if(recordingId < 0 || !m_repository.addToPlaylist(playlistId, recordingId)) {
        setError(m_repository.lastError());
        return false;
    }
    updateAutomaticPlaylistCover(playlistId);
    refreshCollections();
    return true;
}

QVariantList LibraryController::playlistSelectionTracks(qint64 playlistId)
{
    QVariantList result;
    const QVector<LibraryTrackRecord> records = m_repository.tracks();
    const QSet<qint64> includedRecordings = m_repository.playlistRecordingIds(playlistId);
    result.reserve(records.size());
    for(qsizetype index = 0; index < records.size(); ++index) {
        QVariantMap value = playlistTrackValue(records.at(index), static_cast<int>(index));
        value.insert(QStringLiteral("alreadyIncluded"),
                     includedRecordings.contains(records.at(index).recordingId));
        result.append(value);
    }
    return result;
}

bool LibraryController::addRecordingsToPlaylist(qint64 playlistId,
                                                  const QVariantList &recordingIds)
{
    QVector<qint64> validatedIds;
    validatedIds.reserve(recordingIds.size());
    for(const QVariant &value : recordingIds) {
        bool valid = false;
        const qint64 recordingId = value.toLongLong(&valid);
        if(!valid || recordingId < 0) {
            setError(QStringLiteral("Seçili parçalardan biri geçersiz."));
            return false;
        }
        validatedIds.append(recordingId);
    }
    if(!m_repository.addManyToPlaylist(playlistId, validatedIds)) {
        setError(m_repository.lastError());
        return false;
    }
    updateAutomaticPlaylistCover(playlistId);
    refreshCollections();
    m_statusMessage = QStringLiteral("%1 parça çalma listesine eklendi.")
                          .arg(validatedIds.size());
    emit statusMessageChanged();
    return true;
}

bool LibraryController::playlistContainsRecording(qint64 playlistId, qint64 recordingId)
{
    const bool contains = m_repository.playlistContains(playlistId, recordingId);
    if(!contains && !m_repository.lastError().isEmpty()) {
        setError(m_repository.lastError());
    }
    return contains;
}

QVariantList LibraryController::playlistTracks(qint64 playlistId)
{
    QVariantList result;
    const QVector<LibraryTrackRecord> records = m_repository.playlistTracks(playlistId);
    const QVector<int> positions = m_repository.playlistTrackPositions(playlistId);
    result.reserve(records.size());
    for(qsizetype index = 0; index < records.size(); ++index) {
        const int position = index < positions.size() ? positions.at(index) : static_cast<int>(index);
        result.append(playlistTrackValue(records.at(index), position));
    }
    return result;
}

bool LibraryController::removePlaylistTrack(qint64 playlistId, int position)
{
    if(!m_repository.removeFromPlaylist(playlistId, position)) {
        setError(m_repository.lastError());
        return false;
    }
    updateAutomaticPlaylistCover(playlistId);
    refreshCollections();
    return true;
}

bool LibraryController::togglePlaylistTrackFavorite(qint64 playlistId, int position)
{
    const QVector<LibraryTrackRecord> records = m_repository.playlistTracks(playlistId);
    const QVector<int> positions = m_repository.playlistTrackPositions(playlistId);
    const int recordIndex = positions.indexOf(position);
    if(recordIndex < 0 || recordIndex >= records.size()) {
        setError(QStringLiteral("Çalma listesindeki parça bulunamadı."));
        return false;
    }
    const LibraryTrackRecord &record = records.at(recordIndex);
    if(!m_repository.setFavorite(record.recordingId, !record.favorite)) {
        setError(m_repository.lastError());
        return false;
    }
    m_model.refresh();
    refreshCollections();
    return true;
}

bool LibraryController::playPlaylistTrack(qint64 playlistId, int position)
{
    const QVector<LibraryTrackRecord> records = m_repository.playlistTracks(playlistId);
    const int recordIndex = m_repository.playlistTrackPositions(playlistId).indexOf(position);
    return playRecords(records, recordIndex);
}

bool LibraryController::playPlaylist(qint64 playlistId)
{
    return playRecords(m_repository.playlistTracks(playlistId));
}

bool LibraryController::shufflePlaylist(qint64 playlistId)
{
    QVector<LibraryTrackRecord> records = m_repository.playlistTracks(playlistId);
    std::mt19937 generator(QRandomGenerator::global()->generate());
    std::shuffle(records.begin(), records.end(), generator);
    return playRecords(records);
}

QVector<LibraryTrackRecord> LibraryController::recordsForCollection(const QString &kind,
                                                                     const QString &name)
{
    QVector<LibraryTrackRecord> selected;
    const QVector<LibraryTrackRecord> all = m_repository.tracks();
    for(const LibraryTrackRecord &record : all) {
        const bool matches = (kind == QStringLiteral("album") && record.track.album == name)
            || (kind == QStringLiteral("artist")
                && (record.track.artist.compare(name, Qt::CaseInsensitive) == 0
                    || record.track.artists.contains(name, Qt::CaseInsensitive)))
            || (kind == QStringLiteral("genre")
                && record.track.genres.contains(name, Qt::CaseInsensitive));
        if(matches) {
            selected.append(record);
        }
    }
    return selected;
}

bool LibraryController::setPlaylistCover(qint64 playlistId, const QString &coverKey)
{
    if(!playlistCovers().contains(coverKey) || !m_repository.setPlaylistCover(playlistId, coverKey, true)) {
        setError(m_repository.lastError().isEmpty()
                     ? QStringLiteral("Bilinmeyen çalma listesi kapağı.") : m_repository.lastError());
        return false;
    }
    refreshCollections();
    return true;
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
    updateAutomaticPlaylistCover(playlistId);
    refreshCollections();
    return true;
}

void LibraryController::searchMetadata(qint64 recordingId, bool forceRefresh)
{
    performMetadataSearch(recordingId, forceRefresh);
}

void LibraryController::searchMetadataWithTerms(qint64 recordingId,
                                                const QString &title,
                                                const QString &artist)
{
    performMetadataSearch(recordingId, true, title.trimmed(), artist.trimmed());
}

void LibraryController::performMetadataSearch(qint64 recordingId, bool forceRefresh,
                                              const QString &overrideTitle,
                                              const QString &overrideArtist)
{
    if(!m_ready) {
        return;
    }
    const auto record = std::find_if(m_model.records().cbegin(), m_model.records().cend(),
                                     [recordingId](const LibraryTrackRecord &candidate) {
        return candidate.recordingId == recordingId;
    });
    if(record == m_model.records().cend()) {
        m_metadataStatusMessage = QStringLiteral("Metadata aranacak parça artık bulunamıyor.");
        emit metadataChanged();
        return;
    }

    m_metadataRecordingId = recordingId;
    refreshMetadataSuggestions();
    constexpr qint64 SevenDaysInSeconds = 7 * 24 * 60 * 60;
    if(!forceRefresh
       && m_repository.metadataCacheFresh(recordingId, MusicBrainzSearchProvider,
                                          SevenDaysInSeconds)) {
        m_metadataStatusMessage = m_metadataSuggestions.isEmpty()
            ? QStringLiteral("Taze önbellekte eşleşme bulunmuyor.")
            : QStringLiteral("MusicBrainz önerileri önbellekten gösteriliyor.");
        emit metadataChanged();
        return;
    }

    const QString searchTitle = overrideTitle.isEmpty()
        ? record->track.title : overrideTitle;
    const QString searchArtist = overrideTitle.isEmpty() && overrideArtist.isEmpty()
        ? record->track.artist : overrideArtist;
    if(searchTitle.trimmed().isEmpty()) {
        m_metadataStatusMessage = QStringLiteral("Arama başlığı boş olamaz.");
        emit metadataChanged();
        return;
    }
    if(!overrideTitle.isEmpty() || !overrideArtist.isEmpty()) {
        m_metadataSuggestions.clear();
    }
    m_metadataStatusMessage = QStringLiteral("MusicBrainz kontrollü alternatiflerle aranıyor…");
    emit metadataChanged();
    m_musicBrainz.search(recordingId, searchTitle, searchArtist,
                         record->track.durationUs);
}

void LibraryController::cancelMetadataSearch()
{
    m_musicBrainz.cancel();
    m_metadataStatusMessage = QStringLiteral("MusicBrainz araması iptal edildi.");
    emit metadataChanged();
}

bool LibraryController::acceptMetadataSuggestion(int index)
{
    if(index < 0 || index >= m_metadataSuggestions.size() || m_metadataRecordingId <= 0) {
        return false;
    }
    const qint64 candidateId = m_metadataSuggestions.at(index).toMap()
                                   .value(QStringLiteral("id")).toLongLong();
    if(!m_repository.selectMetadataCandidate(m_metadataRecordingId, candidateId)) {
        m_metadataStatusMessage = m_repository.lastError();
        emit metadataChanged();
        return false;
    }
    refresh();
    refreshMetadataSuggestions();
    m_metadataStatusMessage = QStringLiteral("MusicBrainz önerisi yalnız Ro-Music içinde uygulandı.");
    emit metadataChanged();
    return true;
}

bool LibraryController::clearMetadataSelection(qint64 recordingId)
{
    if(recordingId <= 0 || !m_repository.clearMetadataSelection(recordingId)) {
        m_metadataStatusMessage = m_repository.lastError();
        emit metadataChanged();
        return false;
    }
    m_metadataRecordingId = recordingId;
    refresh();
    refreshMetadataSuggestions();
    m_metadataStatusMessage = QStringLiteral("Yerel dosya metadata'sına dönüldü.");
    emit metadataChanged();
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
    m_albums.replace(m_repository.collectionCounts(LibraryCollectionKind::Album));
    m_artists.replace(m_repository.collectionCounts(LibraryCollectionKind::Artist));
    m_genres.replace(m_repository.collectionCounts(LibraryCollectionKind::Genre));

    m_playlists.clear();
    for(const PlaylistRecord &playlist : m_repository.playlists()) {
        m_playlists.append(QVariantMap{{QStringLiteral("id"), playlist.id},
                                       {QStringLiteral("name"), playlist.name},
                                       {QStringLiteral("count"), playlist.trackCount},
                                       {QStringLiteral("coverKey"), playlist.coverKey},
                                       {QStringLiteral("coverCustom"), playlist.coverCustom}});
    }
    m_roots.clear();
    for(const LibraryRootRecord &root : m_repository.libraryRoots()) {
        m_roots.append(QVariantMap{{QStringLiteral("id"), root.id},
                                   {QStringLiteral("path"), root.path},
                                   {QStringLiteral("enabled"), root.enabled}});
    }
    emit collectionsChanged();
}

void LibraryController::refreshMetadataSuggestions()
{
    m_metadataSuggestions.clear();
    if(m_metadataRecordingId <= 0) {
        return;
    }
    qint64 localDurationUs = 0;
    QString localTitle;
    QString localArtist;
    const auto record = std::find_if(m_model.records().cbegin(), m_model.records().cend(),
                                     [this](const LibraryTrackRecord &candidate) {
        return candidate.recordingId == m_metadataRecordingId;
    });
    if(record != m_model.records().cend()) {
        localDurationUs = record->track.durationUs;
        localTitle = record->track.title;
        localArtist = record->track.artist;
    }
    const qint64 selectedId = m_repository.selectedMetadataCandidateId(m_metadataRecordingId);
    QVariantList suggestions;
    for(const MetadataCandidate &candidate :
        m_repository.metadataCandidates(m_metadataRecordingId, MusicBrainzSearchProvider)) {
        const qint64 durationDifferenceMs = candidate.durationUs > 0 && localDurationUs > 0
            ? qAbs(candidate.durationUs - localDurationUs) / 1000 : -1;
        const MetadataMatchAssessment assessment = MetadataMatcher::assess(
            localTitle, localArtist, localDurationUs, candidate);
        suggestions.append(QVariantMap{
            {QStringLiteral("id"), candidate.id},
            {QStringLiteral("title"), candidate.title},
            {QStringLiteral("artist"), candidate.artist},
            {QStringLiteral("album"), candidate.album},
            {QStringLiteral("versionInfo"), candidate.versionInfo},
            {QStringLiteral("providerScore"), candidate.providerScore},
            {QStringLiteral("localScore"), assessment.totalScore},
            {QStringLiteral("confidenceLabel"), assessment.confidenceLabel},
            {QStringLiteral("titleScore"), assessment.titleScore},
            {QStringLiteral("artistScore"), assessment.artistScore},
            {QStringLiteral("durationScore"), assessment.durationScore},
            {QStringLiteral("versionScore"), assessment.versionScore},
            {QStringLiteral("durationDifferenceMs"), durationDifferenceMs},
            {QStringLiteral("recordingMbid"), candidate.recordingMbid},
            {QStringLiteral("releaseMbid"), candidate.releaseMbid},
            {QStringLiteral("selected"), candidate.id == selectedId},
        });
    }
    std::sort(suggestions.begin(), suggestions.end(), [](const QVariant &left,
                                                         const QVariant &right) {
        const QVariantMap leftMap = left.toMap();
        const QVariantMap rightMap = right.toMap();
        const int localDifference = rightMap.value(QStringLiteral("localScore")).toInt()
            - leftMap.value(QStringLiteral("localScore")).toInt();
        return localDifference != 0
            ? localDifference < 0
            : leftMap.value(QStringLiteral("providerScore")).toInt()
                > rightMap.value(QStringLiteral("providerScore")).toInt();
    });
    m_metadataSuggestions = suggestions;
}

QString LibraryController::recommendedPlaylistCover(
    qint64 playlistId, const QVector<LibraryTrackRecord> &records) const
{
    QStringList candidates{QStringLiteral("vinyl"), QStringLiteral("compact-disc"),
                           QStringLiteral("cassette"), QStringLiteral("music-note")};
    QMap<QString, int> totals;
    for(const LibraryTrackRecord &record : records) {
        for(const QString &genre : record.track.genres.isEmpty()
                 ? QStringList{record.track.genre} : record.track.genres) {
            const QString normalized = genre.trimmed().toLower();
            if(!normalized.isEmpty()) {
                ++totals[normalized];
            }
        }
    }
    QString dominant;
    int highest = 0;
    for(auto it = totals.cbegin(); it != totals.cend(); ++it) {
        if(it.value() > highest) {
            dominant = it.key();
            highest = it.value();
        }
    }
    const QString genreSignature = dominant + QLatin1Char(' ') + totals.keys().join(QLatin1Char(' '));
    if(genreSignature.contains(QStringLiteral("rock")) || genreSignature.contains(QStringLiteral("metal"))) {
        candidates = {QStringLiteral("guitar"), QStringLiteral("drums"), QStringLiteral("vinyl")};
    } else if(genreSignature.contains(QStringLiteral("elect")) || genreSignature.contains(QStringLiteral("dance"))
              || genreSignature.contains(QStringLiteral("house")) || genreSignature.contains(QStringLiteral("techno"))) {
        candidates = {QStringLiteral("waveform"), QStringLiteral("headphones"), QStringLiteral("speaker")};
    } else if(genreSignature.contains(QStringLiteral("jazz")) || genreSignature.contains(QStringLiteral("blues"))) {
        candidates = {QStringLiteral("trumpet"), QStringLiteral("piano"), QStringLiteral("microphone")};
    } else if(genreSignature.contains(QStringLiteral("class")) || genreSignature.contains(QStringLiteral("soundtrack"))) {
        candidates = {QStringLiteral("piano"), QStringLiteral("music-note"), QStringLiteral("compact-disc")};
    } else if(genreSignature.contains(QStringLiteral("pop")) || genreSignature.contains(QStringLiteral("vocal"))) {
        candidates = {QStringLiteral("microphone"), QStringLiteral("music-note"), QStringLiteral("compact-disc")};
    }
    const qsizetype index = static_cast<qsizetype>(qAbs(playlistId) + records.size()) % candidates.size();
    return candidates.at(index);
}

void LibraryController::updateAutomaticPlaylistCover(qint64 playlistId)
{
    const QVector<PlaylistRecord> playlists = m_repository.playlists();
    const auto iterator = std::find_if(playlists.cbegin(), playlists.cend(),
                                       [playlistId](const PlaylistRecord &playlist) {
        return playlist.id == playlistId;
    });
    if(iterator == playlists.cend() || iterator->coverCustom) {
        return;
    }
    m_repository.setPlaylistCover(playlistId,
                                  recommendedPlaylistCover(playlistId, m_repository.playlistTracks(playlistId)),
                                  false);
}

void LibraryController::setError(const QString &message)
{
    if(message.isEmpty() || m_errorMessage == message) {
        return;
    }
    m_errorMessage = message;
    emit errorMessageChanged();
}

bool LibraryController::playRecords(const QVector<LibraryTrackRecord> &records, int startIndex)
{
    if(records.isEmpty() || startIndex < 0 || startIndex >= records.size()) {
        return false;
    }
    QVector<Track> tracks;
    tracks.reserve(records.size());
    for(const LibraryTrackRecord &record : records) {
        tracks.append(record.track);
    }
    m_queue->clear();
    m_queue->appendTracks(std::move(tracks));
    m_queue->setCurrentIndex(startIndex);
    m_player->reshuffleUpcoming();
    m_player->playIndex(startIndex);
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
