// SPDX-License-Identifier: GPL-3.0-or-later
#include "library/LibraryDatabase.h"
#include "library/LibraryRepository.h"

#include <QTemporaryDir>
#include <QtTest>

#include <sqlite3.h>

using RoMusic::LibraryDatabase;
using RoMusic::LibraryCollectionKind;
using RoMusic::LibraryRepository;
using RoMusic::MetadataCandidate;
using RoMusic::Track;

namespace {

Track makeTrack(const QString &path, const QString &title, const QString &artist,
                const QString &album = QStringLiteral("Album"))
{
    Track track;
    track.url = QUrl::fromLocalFile(path);
    track.title = title;
    track.artist = artist;
    track.album = album;
    track.durationUs = 180'000'000;
    return track;
}

} // namespace

class LibraryRepositoryTest final : public QObject
{
    Q_OBJECT

private slots:
    void managesRootsAndExclusions();
    void scansIncrementallyAndKeepsUnavailableHistory();
    void searchesFavoritesAndStatsWithUnicode();
    void persistsPlaylistsAndQueue();
    void preservesRecordingIdentityAcrossMetadataUpdates();
    void storesAndRevertsMetadataSelections();
};

void LibraryRepositoryTest::managesRootsAndExclusions()
{
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    QVERIFY(QDir().mkpath(temporaryDirectory.filePath(QStringLiteral("music/skip"))));

    const QString databasePath = temporaryDirectory.filePath(QStringLiteral("library.sqlite3"));
    LibraryDatabase database(databasePath);
    QVERIFY2(database.open(), qPrintable(database.lastError()));
    LibraryRepository repository(database);

    const QString rootPath = temporaryDirectory.filePath(QStringLiteral("music"));
    const qint64 rootId = repository.addLibraryRoot(rootPath);
    QVERIFY2(rootId > 0, qPrintable(repository.lastError()));
    QCOMPARE(repository.addLibraryRoot(rootPath + QStringLiteral("/../music")), rootId);
    QCOMPARE(repository.libraryRoots().size(), 1);

    const QString excludedPath = temporaryDirectory.filePath(QStringLiteral("music/skip"));
    QVERIFY2(repository.addExclusion(rootId, excludedPath), qPrintable(repository.lastError()));
    QCOMPARE(repository.exclusions(rootId), QStringList{QFileInfo(excludedPath).canonicalFilePath()});
    QVERIFY(!repository.addExclusion(rootId, temporaryDirectory.path()));
    QVERIFY(repository.removeExclusion(rootId, excludedPath));
    QVERIFY(repository.exclusions(rootId).isEmpty());
    QVERIFY(repository.setLibraryRootEnabled(rootId, false));
    QVERIFY(!repository.libraryRoots().constFirst().enabled);
}

void LibraryRepositoryTest::scansIncrementallyAndKeepsUnavailableHistory()
{
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    const QString rootPath = temporaryDirectory.filePath(QStringLiteral("music"));
    QVERIFY(QDir().mkpath(rootPath));

    const QString databasePath = temporaryDirectory.filePath(QStringLiteral("library.sqlite3"));
    LibraryDatabase database(databasePath);
    QVERIFY(database.open());
    LibraryRepository repository(database);
    const qint64 rootId = repository.addLibraryRoot(rootPath);

    const QString firstPath = rootPath + QStringLiteral("/one.flac");
    const QString secondPath = rootPath + QStringLiteral("/two.mp3");
    const qint64 generation1 = repository.beginScan(rootId);
    QVERIFY(generation1 > 0);
    QVERIFY(repository.upsertScannedTrack(rootId, makeTrack(firstPath, QStringLiteral("One"), QStringLiteral("A")),
                                          100, 1000, generation1) > 0);
    QVERIFY(repository.upsertScannedTrack(rootId, makeTrack(secondPath, QStringLiteral("Two"), QStringLiteral("B")),
                                          200, 2000, generation1) > 0);
    QVERIFY(repository.finishScan(rootId, generation1));
    QCOMPARE(repository.tracks().size(), 2);
    QVERIFY(!repository.fileNeedsScan(rootId, firstPath, 100, 1000));
    QVERIFY(repository.fileNeedsScan(rootId, firstPath, 101, 1000));

    const qint64 generation2 = repository.beginScan(rootId);
    QVERIFY(repository.markFileSeen(rootId, firstPath, generation2));
    QVERIFY(repository.finishScan(rootId, generation2));
    QCOMPARE(repository.tracks().size(), 1);
    QVERIFY(repository.fileNeedsScan(rootId, secondPath, 200, 2000));

    const qint64 generation3 = repository.beginScan(rootId);
    QVERIFY(repository.markFileSeen(rootId, firstPath, generation3));
    QVERIFY(repository.upsertScannedTrack(rootId, makeTrack(secondPath, QStringLiteral("Two"), QStringLiteral("B")),
                                          200, 2000, generation3) > 0);
    QVERIFY(repository.finishScan(rootId, generation3));
    QCOMPARE(repository.tracks().size(), 2);
}

void LibraryRepositoryTest::searchesFavoritesAndStatsWithUnicode()
{
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    const QString rootPath = temporaryDirectory.filePath(QStringLiteral("Müzik"));
    QVERIFY(QDir().mkpath(rootPath));

    LibraryDatabase database(temporaryDirectory.filePath(QStringLiteral("library.sqlite3")));
    QVERIFY(database.open());
    LibraryRepository repository(database);
    const qint64 rootId = repository.addLibraryRoot(rootPath);
    const qint64 generation = repository.beginScan(rootId);
    Track unicodeTrack = makeTrack(rootPath + QStringLiteral("/gökyüzü.flac"),
                                   QStringLiteral("Gökyüzü %100"), QStringLiteral("Şebnem Ferah, 東京"));
    unicodeTrack.artists = {QStringLiteral("Şebnem Ferah"), QStringLiteral("東京")};
    unicodeTrack.albumArtist = QStringLiteral("Şebnem Ferah");
    unicodeTrack.genre = QStringLiteral("Rock, Alternatif");
    unicodeTrack.genres = {QStringLiteral("Rock"), QStringLiteral("Alternatif")};
    const qint64 firstId = repository.upsertScannedTrack(rootId, unicodeTrack, 123, 456, generation);
    repository.upsertScannedTrack(
        rootId, makeTrack(rootPath + QStringLiteral("/other.flac"), QStringLiteral("Other"),
                          QStringLiteral("Artist'); DROP TABLE recordings; --")),
        124, 457, generation);
    QVERIFY(repository.finishScan(rootId, generation));

    QCOMPARE(repository.tracks(QStringLiteral("Gökyüzü")).size(), 1);
    const auto multiArtistResult = repository.tracks(QStringLiteral("東京"));
    QCOMPARE(multiArtistResult.constFirst().track.artist, QStringLiteral("Şebnem Ferah, 東京"));
    QCOMPARE(multiArtistResult.constFirst().track.artists,
             QStringList({QStringLiteral("Şebnem Ferah"), QStringLiteral("東京")}));
    QCOMPARE(repository.tracks(QStringLiteral("Alternatif")).size(), 1);
    QCOMPARE(repository.tracks(QStringLiteral("%100")).size(), 1);
    QCOMPARE(repository.tracks(QStringLiteral("DROP TABLE")).size(), 1);
    QCOMPARE(repository.collectionCounts(LibraryCollectionKind::Album)
                 .value(QStringLiteral("Album")), 2);
    QCOMPARE(repository.collectionCounts(LibraryCollectionKind::Artist)
                 .value(QStringLiteral("Şebnem Ferah")), 1);
    QCOMPARE(repository.collectionCounts(LibraryCollectionKind::Artist)
                 .value(QStringLiteral("東京")), 1);
    QCOMPARE(repository.collectionCounts(LibraryCollectionKind::Genre)
                 .value(QStringLiteral("Rock")), 1);
    QCOMPARE(repository.collectionCounts(LibraryCollectionKind::Genre)
                 .value(QStringLiteral("Alternatif")), 1);
    QVERIFY(repository.setFavorite(firstId, true));
    QCOMPARE(repository.tracks({}, true).size(), 1);
    QVERIFY(repository.markPlayed(firstId, 123456));
    QVERIFY(repository.markPlayed(firstId, 123457));
    const auto result = repository.tracks(QStringLiteral("Gökyüzü"));
    QCOMPARE(result.constFirst().playCount, 2);
    QCOMPARE(result.constFirst().lastPlayedAt, 123457);
    QCOMPARE(repository.tracks({}, false, 0, QStringLiteral("mostPlayed")).constFirst().recordingId, firstId);
    QCOMPARE(repository.tracks({}, false, 0, QStringLiteral("recent")).constFirst().recordingId, firstId);
}

void LibraryRepositoryTest::persistsPlaylistsAndQueue()
{
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    const QString rootPath = temporaryDirectory.filePath(QStringLiteral("music"));
    QVERIFY(QDir().mkpath(rootPath));
    const QString databasePath = temporaryDirectory.filePath(QStringLiteral("library.sqlite3"));

    qint64 playlistId = -1;
    QVector<Track> queueTracks;
    {
        LibraryDatabase database(databasePath);
        QVERIFY(database.open());
        LibraryRepository repository(database);
        const qint64 rootId = repository.addLibraryRoot(rootPath);
        const qint64 generation = repository.beginScan(rootId);
        repository.upsertScannedTrack(rootId, makeTrack(rootPath + QStringLiteral("/one.flac"),
                                                        QStringLiteral("One"), QStringLiteral("A")),
                                      100, 1000, generation);
        repository.upsertScannedTrack(rootId, makeTrack(rootPath + QStringLiteral("/two.flac"),
                                                        QStringLiteral("Two"), QStringLiteral("B")),
                                      200, 2000, generation);
        QVERIFY(repository.finishScan(rootId, generation));
        const auto tracks = repository.tracks();
        QCOMPARE(tracks.size(), 2);
        Track direct = makeTrack(QStringLiteral("/outside/direct.opus"),
                                 QStringLiteral("Direct"), QStringLiteral("Outside"));
        queueTracks = {tracks.at(0).track, tracks.at(1).track, direct};

        playlistId = repository.createPlaylist(QStringLiteral("Mix'); DROP TABLE playlists; --"));
        QVERIFY2(playlistId > 0, qPrintable(repository.lastError()));
        QVERIFY(repository.addToPlaylist(playlistId, tracks.at(0).recordingId));
        QVERIFY(repository.playlistContains(playlistId, tracks.at(0).recordingId));
        QVERIFY(!repository.playlistContains(playlistId, 999999));
        QVERIFY(repository.addToPlaylist(playlistId, tracks.at(1).recordingId));
        QCOMPARE(repository.playlistRecordingIds(playlistId),
                 QSet<qint64>({tracks.at(0).recordingId, tracks.at(1).recordingId}));
        QVERIFY(repository.setPlaylistCover(playlistId, QStringLiteral("guitar"), true));
        QCOMPARE(repository.playlistTracks(playlistId).size(), 2);
        QCOMPARE(repository.playlistTrackPositions(playlistId), QVector<int>({0, 1}));
        QVERIFY(repository.removeFromPlaylist(playlistId, 0));
        QCOMPARE(repository.playlistTracks(playlistId).size(), 1);
        QCOMPARE(repository.playlistTrackPositions(playlistId), QVector<int>({0}));
        QVERIFY(repository.saveQueue(queueTracks, 2, 42'000, 0.65));
    }

    LibraryDatabase reopened(databasePath);
    QVERIFY(reopened.open());
    LibraryRepository repository(reopened);
    QCOMPARE(repository.playlists().size(), 1);
    QCOMPARE(repository.playlists().constFirst().coverKey, QStringLiteral("guitar"));
    QVERIFY(repository.playlists().constFirst().coverCustom);
    QCOMPARE(repository.playlistTracks(playlistId).size(), 1);
    const auto queue = repository.loadQueue();
    QCOMPARE(queue.tracks.size(), 3);
    QCOMPARE(queue.currentIndex, 2);
    QCOMPARE(queue.positionMs, 42'000);
    QCOMPARE(queue.volume, 0.65);
    QCOMPARE(queue.tracks.constLast().track.url, QUrl::fromLocalFile(QStringLiteral("/outside/direct.opus")));
}

void LibraryRepositoryTest::preservesRecordingIdentityAcrossMetadataUpdates()
{
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    const QString rootPath = temporaryDirectory.filePath(QStringLiteral("music"));
    QVERIFY(QDir().mkpath(rootPath));

    LibraryDatabase database(temporaryDirectory.filePath(QStringLiteral("library.sqlite3")));
    QVERIFY(database.open());
    LibraryRepository repository(database);
    const qint64 rootId = repository.addLibraryRoot(rootPath);
    const QString path = rootPath + QStringLiteral("/song.flac");
    const qint64 generation1 = repository.beginScan(rootId);
    const qint64 recordingId = repository.upsertScannedTrack(
        rootId, makeTrack(path, QStringLiteral("Old"), QStringLiteral("Artist")), 100, 1000, generation1);
    QVERIFY(repository.finishScan(rootId, generation1));
    QVERIFY(repository.setFavorite(recordingId, true));

    const qint64 generation2 = repository.beginScan(rootId);
    QCOMPARE(repository.upsertScannedTrack(
                 rootId, makeTrack(path, QStringLiteral("New"), QStringLiteral("Yeni Sanatçı")),
                 101, 2000, generation2),
             recordingId);
    QVERIFY(repository.finishScan(rootId, generation2));

    const auto result = repository.tracks(QStringLiteral("New"));
    QCOMPARE(result.size(), 1);
    QCOMPARE(result.constFirst().recordingId, recordingId);
    QCOMPARE(result.constFirst().track.artist, QStringLiteral("Yeni Sanatçı"));
    QVERIFY(result.constFirst().favorite);
}

void LibraryRepositoryTest::storesAndRevertsMetadataSelections()
{
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    const QString rootPath = temporaryDirectory.filePath(QStringLiteral("music"));
    QVERIFY(QDir().mkpath(rootPath));

    const QString databasePath = temporaryDirectory.filePath(QStringLiteral("library.sqlite3"));
    LibraryDatabase database(databasePath);
    QVERIFY(database.open());
    LibraryRepository repository(database);
    const qint64 rootId = repository.addLibraryRoot(rootPath);
    const qint64 generation = repository.beginScan(rootId);
    const qint64 recordingId = repository.upsertScannedTrack(
        rootId, makeTrack(rootPath + QStringLiteral("/song.flac"),
                          QStringLiteral("Local Title"), QStringLiteral("Local Artist"),
                          QStringLiteral("Local Album")),
        100, 1000, generation);
    QVERIFY(recordingId > 0);
    QVERIFY(repository.finishScan(rootId, generation));

    MetadataCandidate candidate;
    candidate.recordingId = recordingId;
    candidate.provider = QStringLiteral("musicbrainz");
    candidate.providerItemId = QStringLiteral("recording:release");
    candidate.recordingMbid = QStringLiteral("recording");
    candidate.releaseMbid = QStringLiteral("release");
    candidate.title = QStringLiteral("Online Title");
    candidate.artist = QStringLiteral("Online Artist");
    candidate.album = QStringLiteral("Online Album");
    candidate.versionInfo = QStringLiteral("live, İstanbul");
    candidate.durationUs = 181'000'000;
    candidate.providerScore = 97;
    QVERIFY(repository.storeMetadataCandidates(
        recordingId, QStringLiteral("musicbrainz"), QStringLiteral("Local Title"),
        QStringLiteral("Local Artist"), {candidate}));
    QVERIFY(repository.metadataCacheFresh(recordingId, QStringLiteral("musicbrainz"), 60));
    const auto candidates = repository.metadataCandidates(recordingId);
    QCOMPARE(candidates.size(), 1);
    QCOMPARE(candidates.constFirst().providerScore, 97);
    QCOMPARE(candidates.constFirst().versionInfo, QStringLiteral("live, İstanbul"));
    QVERIFY(!repository.selectMetadataCandidate(recordingId + 1, candidates.constFirst().id));
    QVERIFY(repository.selectMetadataCandidate(recordingId, candidates.constFirst().id));
    QCOMPARE(repository.selectedMetadataCandidateId(recordingId), candidates.constFirst().id);

    const auto resolved = repository.tracks();
    QCOMPARE(resolved.constFirst().track.title, QStringLiteral("Online Title"));
    QCOMPARE(resolved.constFirst().track.artist, QStringLiteral("Online Artist"));
    QCOMPARE(resolved.constFirst().track.album, QStringLiteral("Online Album"));
    QCOMPARE(repository.collectionCounts(LibraryCollectionKind::Album)
                 .value(QStringLiteral("Online Album")), 1);
    QCOMPARE(repository.collectionCounts(LibraryCollectionKind::Artist)
                 .value(QStringLiteral("Online Artist")), 1);

    QVERIFY(repository.clearMetadataSelection(recordingId));
    const auto reverted = repository.tracks();
    QCOMPARE(reverted.constFirst().track.title, QStringLiteral("Local Title"));
    QCOMPARE(reverted.constFirst().track.artist, QStringLiteral("Local Artist"));
    QCOMPARE(reverted.constFirst().track.album, QStringLiteral("Local Album"));

    QVERIFY(repository.storeMetadataCandidates(
        recordingId, QStringLiteral("musicbrainz"), QStringLiteral("Local Title"),
        QStringLiteral("Local Artist"), {}));
    QVERIFY(repository.metadataCandidates(recordingId).isEmpty());
    QVERIFY(repository.metadataCacheFresh(recordingId, QStringLiteral("musicbrainz"), 60));

    sqlite3 *writer = nullptr;
    const QByteArray encodedPath = QFile::encodeName(databasePath);
    QCOMPARE(sqlite3_open_v2(encodedPath.constData(), &writer, SQLITE_OPEN_READWRITE, nullptr),
             SQLITE_OK);
    QVERIFY(writer);
    QCOMPARE(sqlite3_exec(writer,
                         "UPDATE metadata_search_cache SET fetched_at=0;",
                         nullptr, nullptr, nullptr), SQLITE_OK);
    sqlite3_close(writer);
    QVERIFY(!repository.metadataCacheFresh(recordingId, QStringLiteral("musicbrainz"), 60));

    MetadataCandidate legacy = candidate;
    legacy.providerItemId = QStringLiteral("legacy-recording");
    legacy.title = QStringLiteral("Legacy Candidate");
    QVERIFY(repository.storeMetadataCandidates(
        recordingId, QStringLiteral("musicbrainz-search-v3"), QStringLiteral("Legacy"),
        QStringLiteral("Artist"), {legacy}));
    MetadataCandidate current = candidate;
    current.providerItemId = QStringLiteral("current-recording");
    current.title = QStringLiteral("Current Candidate");
    QVERIFY(repository.storeMetadataCandidates(
        recordingId, QStringLiteral("musicbrainz-search-v4"), QStringLiteral("Current"),
        QStringLiteral("Artist"), {current}));
    const auto legacyCandidates = repository.metadataCandidates(
        recordingId, QStringLiteral("musicbrainz-search-v3"));
    QCOMPARE(legacyCandidates.size(), 1);
    QVERIFY(repository.selectMetadataCandidate(recordingId, legacyCandidates.constFirst().id));
    QCOMPARE(repository.metadataCandidates(
                 recordingId, QStringLiteral("musicbrainz-search-v4")).size(), 2);
    QVERIFY(repository.clearMetadataSelection(recordingId));
    const auto currentCandidates = repository.metadataCandidates(
        recordingId, QStringLiteral("musicbrainz-search-v4"));
    QCOMPARE(currentCandidates.size(), 1);
    QCOMPARE(currentCandidates.constFirst().title, QStringLiteral("Current Candidate"));
}

QTEST_GUILESS_MAIN(LibraryRepositoryTest)

#include "LibraryRepositoryTest.moc"
