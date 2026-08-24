// SPDX-License-Identifier: GPL-3.0-or-later
#include "audio/PlaybackController.h"
#include "library/LibraryController.h"
#include "library/LibraryDatabase.h"
#include "library/LibraryModel.h"
#include "library/LibraryRepository.h"
#include "library/QueueModel.h"

#include <QColor>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

using RoMusic::LibraryController;
using RoMusic::LibraryDatabase;
using RoMusic::LibraryModel;
using RoMusic::LibraryRepository;
using RoMusic::PlaybackController;
using RoMusic::QueueModel;
using RoMusic::Track;

class LibraryControllerTest final : public QObject
{
    Q_OBJECT

private slots:
    void exposesCollectionsAndPersistsUserState();
};

void LibraryControllerTest::exposesCollectionsAndPersistsUserState()
{
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    const QString rootPath = temporaryDirectory.filePath(QStringLiteral("music"));
    QVERIFY(QDir().mkpath(rootPath));
    const QString filePath = rootPath + QStringLiteral("/song.flac");
    QFile fixture(filePath);
    QVERIFY(fixture.open(QIODevice::WriteOnly));
    QCOMPARE(fixture.write("fixture"), 7);
    fixture.close();
    const QString databasePath = temporaryDirectory.filePath(QStringLiteral("library.sqlite3"));

    {
        LibraryDatabase database(databasePath);
        QVERIFY(database.open());
        LibraryRepository repository(database);
        const qint64 rootId = repository.addLibraryRoot(rootPath);
        const qint64 generation = repository.beginScan(rootId);
        Track track;
        track.url = QUrl::fromLocalFile(filePath);
        track.title = QStringLiteral("Şarkı");
        track.artist = QStringLiteral("Sanatçı, Konuk");
        track.artists = {QStringLiteral("Sanatçı"), QStringLiteral("Konuk")};
        track.albumArtist = QStringLiteral("Sanatçı");
        track.album = QStringLiteral("Albüm");
        track.genre = QStringLiteral("Rock, Alternatif");
        track.genres = {QStringLiteral("Rock"), QStringLiteral("Alternatif")};
        track.durationUs = 120'000'000;
        track.palette.insert(QStringLiteral("accent"), QColor(QStringLiteral("#ff6688")));
        QVERIFY(repository.upsertScannedTrack(rootId, track, 7, 1000, generation) > 0);
        QVERIFY(repository.finishScan(rootId, generation));
    }

    QueueModel queue;
    PlaybackController player(&queue, nullptr, QStringLiteral("fakesink"));
    LibraryController controller(&player, &queue, true, databasePath, false, false);
    QVERIFY2(controller.ready(), qPrintable(controller.errorMessage()));
    auto *model = qobject_cast<LibraryModel *>(controller.model());
    QVERIFY(model);
    QCOMPARE(model->count(), 1);
    QCOMPARE(controller.albums().size(), 1);
    QCOMPARE(controller.artists().size(), 2);
    QCOMPARE(controller.genres().size(), 2);
    const auto albumTracks = controller.collectionTracks(QStringLiteral("album"),
                                                          QStringLiteral("Albüm"));
    QCOMPARE(albumTracks.size(), 1);
    QCOMPARE(albumTracks.constFirst().toMap().value(QStringLiteral("title")).toString(),
             QStringLiteral("Şarkı"));
    QCOMPARE(albumTracks.constFirst().toMap().value(QStringLiteral("artists")).toStringList(),
             QStringList({QStringLiteral("Sanatçı"), QStringLiteral("Konuk")}));
    const qint64 collectionRecordingId = albumTracks.constFirst().toMap()
                                              .value(QStringLiteral("recordingId")).toLongLong();
    QVERIFY(controller.playCollectionRecording(QStringLiteral("artist"),
                                                QStringLiteral("Sanatçı"),
                                                collectionRecordingId));

    QVERIFY(controller.toggleFavorite(0));
    model->setFavoritesOnly(true);
    QCOMPARE(model->count(), 1);
    model->setFavoritesOnly(false);

    const qint64 playlistId = controller.createPlaylist(QStringLiteral("Test Listesi"));
    QVERIFY(playlistId > 0);
    const auto availableTracks = controller.playlistSelectionTracks(playlistId);
    QCOMPARE(availableTracks.size(), 1);
    QVERIFY(!availableTracks.constFirst().toMap().value(QStringLiteral("alreadyIncluded")).toBool());
    QVERIFY(controller.addTrackToPlaylist(0, playlistId));
    QCOMPARE(controller.playlists().constFirst().toMap().value(QStringLiteral("count")).toInt(), 1);
    const QString automaticCover = controller.playlists().constFirst().toMap()
                                       .value(QStringLiteral("coverKey")).toString();
    QVERIFY(QStringList({QStringLiteral("guitar"), QStringLiteral("drums"),
                         QStringLiteral("vinyl")}).contains(automaticCover));
    QVERIFY(controller.setPlaylistCover(playlistId, QStringLiteral("cassette")));
    QCOMPARE(controller.playlists().constFirst().toMap().value(QStringLiteral("coverKey")).toString(),
             QStringLiteral("cassette"));
    const auto playlistTracks = controller.playlistTracks(playlistId);
    QCOMPARE(playlistTracks.size(), 1);
    const qint64 recordingId = playlistTracks.constFirst().toMap().value(QStringLiteral("recordingId")).toLongLong();
    QVERIFY(controller.playlistContainsRecording(playlistId, recordingId));
    const auto includedTracks = controller.playlistSelectionTracks(playlistId);
    QVERIFY(includedTracks.constFirst().toMap().value(QStringLiteral("alreadyIncluded")).toBool());
    const qint64 bulkPlaylistId = controller.createPlaylist(QStringLiteral("Toplu Seçim"));
    QVERIFY(bulkPlaylistId > 0);
    QVERIFY(controller.addRecordingsToPlaylist(bulkPlaylistId, QVariantList{recordingId}));
    QCOMPARE(controller.playlistTracks(bulkPlaylistId).size(), 1);
    const qint64 selectedPlaylistId = controller.createPlaylistWithRecording(
        QStringLiteral("Seçili Parça"), recordingId);
    QVERIFY(selectedPlaylistId > 0);
    QCOMPARE(controller.playlistTracks(selectedPlaylistId).size(), 1);
    QVERIFY(controller.togglePlaylistTrackFavorite(playlistId, 0));
    QVERIFY(controller.playPlaylistTrack(playlistId, 0));
    QCOMPARE(queue.count(), 1);
    QVERIFY(controller.removePlaylistTrack(playlistId, 0));
    QCOMPARE(controller.playlistTracks(playlistId).size(), 0);

    QVERIFY(controller.playTrack(0));
    QCOMPARE(queue.count(), 1);
    QCOMPARE(queue.trackAt(0)->palette.value(QStringLiteral("accent")).value<QColor>(),
             QColor(QStringLiteral("#ff6688")));
    QVERIFY(controller.saveQueueAsPlaylist(QStringLiteral("Kuyruktan Liste")));
    QCOMPARE(controller.playlists().size(), 4);
    QVERIFY(controller.deletePlaylist(playlistId));
    QCOMPARE(controller.playlists().size(), 3);
    player.setVolume(0.55);
    controller.savePlaybackState();

    LibraryDatabase checkDatabase(databasePath);
    QVERIFY(checkDatabase.open());
    LibraryRepository checkRepository(checkDatabase);
    const auto saved = checkRepository.loadQueue();
    QCOMPARE(saved.tracks.size(), 1);
    QCOMPARE(saved.currentIndex, 0);
    QCOMPARE(saved.volume, 0.55);
    QCOMPARE(saved.tracks.constFirst().track.genre, QStringLiteral("Rock, Alternatif"));
    QCOMPARE(saved.tracks.constFirst().track.palette.value(QStringLiteral("accent")).value<QColor>(),
             QColor(QStringLiteral("#ff6688")));
}

QTEST_GUILESS_MAIN(LibraryControllerTest)

#include "LibraryControllerTest.moc"
