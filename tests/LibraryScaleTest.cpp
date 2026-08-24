// SPDX-License-Identifier: GPL-3.0-or-later
#include "library/CollectionListModel.h"
#include "library/LibraryDatabase.h"
#include "library/LibraryModel.h"
#include "library/LibraryRepository.h"

#include <QElapsedTimer>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

#include <sqlite3.h>

using RoMusic::CollectionListModel;
using RoMusic::LibraryDatabase;
using RoMusic::LibraryCollectionKind;
using RoMusic::LibraryModel;
using RoMusic::LibraryRepository;
using RoMusic::Track;

class LibraryScaleTest final : public QObject
{
    Q_OBJECT

private slots:
    void queriesMilestoneLibraries();
};

void LibraryScaleTest::queriesMilestoneLibraries()
{
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    const QString rootPath = temporaryDirectory.filePath(QStringLiteral("music"));
    QVERIFY(QDir().mkpath(rootPath));
    const QString databasePath = temporaryDirectory.filePath(QStringLiteral("library.sqlite3"));

    LibraryDatabase database(databasePath);
    QVERIFY2(database.open(), qPrintable(database.lastError()));
    LibraryRepository repository(database);
    const qint64 rootId = repository.addLibraryRoot(rootPath);
    QVERIFY(rootId > 0);

    sqlite3 *writer = nullptr;
    const QByteArray encodedPath = QFile::encodeName(databasePath);
    QCOMPARE(sqlite3_open_v2(encodedPath.constData(), &writer, SQLITE_OPEN_READWRITE, nullptr), SQLITE_OK);
    QVERIFY(writer);
    QCOMPARE(sqlite3_exec(writer, R"SQL(
PRAGMA foreign_keys=ON;
BEGIN IMMEDIATE;
INSERT INTO artists(id,name) VALUES(1,'Scale Artist');
INSERT INTO artist_credits(id) VALUES(1);
INSERT INTO artist_credit_items(artist_credit_id,position,artist_id) VALUES(1,0,1);
INSERT INTO albums(id,title,album_artist_credit_id) VALUES(1,'Scale Album',1);
COMMIT;
)SQL", nullptr, nullptr, nullptr), SQLITE_OK);

    sqlite3_stmt *recordingInsert = nullptr;
    sqlite3_stmt *fileInsert = nullptr;
    QCOMPARE(sqlite3_prepare_v2(writer,
                                "INSERT INTO recordings(title,artist_credit_id,album_id,duration_us) "
                                "VALUES(?,1,1,180000000);",
                                -1, &recordingInsert, nullptr),
             SQLITE_OK);
    QCOMPARE(sqlite3_prepare_v2(writer,
                                "INSERT INTO media_files(recording_id,library_root_id,path,size_bytes,modified_ms,"
                                "duration_us,last_seen_scan,available) VALUES(?,?,?,?,?,180000000,1,1);",
                                -1, &fileInsert, nullptr),
             SQLITE_OK);

    const QList<int> milestones = {100, 5'000, 25'000, 50'000};
    int inserted = 0;
    for(const int milestone : milestones) {
        QCOMPARE(sqlite3_exec(writer, "BEGIN IMMEDIATE;", nullptr, nullptr, nullptr), SQLITE_OK);
        for(int index = inserted; index < milestone; ++index) {
            const QString title = QStringLiteral("Track %1").arg(index, 5, 10, QLatin1Char('0'));
            const QString path = rootPath + QLatin1Char('/') + QString::number(index) + QStringLiteral(".flac");
            const QByteArray titleBytes = title.toUtf8();
            const QByteArray pathBytes = path.toUtf8();

            sqlite3_reset(recordingInsert);
            sqlite3_bind_text(recordingInsert, 1, titleBytes.constData(), titleBytes.size(), SQLITE_TRANSIENT);
            QCOMPARE(sqlite3_step(recordingInsert), SQLITE_DONE);
            const qint64 recordingId = sqlite3_last_insert_rowid(writer);

            sqlite3_reset(fileInsert);
            sqlite3_bind_int64(fileInsert, 1, recordingId);
            sqlite3_bind_int64(fileInsert, 2, rootId);
            sqlite3_bind_text(fileInsert, 3, pathBytes.constData(), pathBytes.size(), SQLITE_TRANSIENT);
            sqlite3_bind_int64(fileInsert, 4, 1'000 + index);
            sqlite3_bind_int64(fileInsert, 5, 10'000 + index);
            QCOMPARE(sqlite3_step(fileInsert), SQLITE_DONE);
        }
        QCOMPARE(sqlite3_exec(writer, "COMMIT;", nullptr, nullptr, nullptr), SQLITE_OK);
        inserted = milestone;

        QElapsedTimer timer;
        timer.start();
        const auto records = repository.tracks();
        const qint64 loadMs = timer.elapsed();
        QCOMPARE(records.size(), milestone);
        QVERIFY2(loadMs < 10'000, qPrintable(QStringLiteral("%1 kayıt sorgusu %2 ms sürdü").arg(milestone).arg(loadMs)));
        qInfo().noquote() << QStringLiteral("P1 scale: %1 kayıt %2 ms").arg(milestone).arg(loadMs);
    }

    QElapsedTimer searchTimer;
    searchTimer.start();
    const auto found = repository.tracks(QStringLiteral("Track 49999"));
    const qint64 searchMs = searchTimer.elapsed();
    QCOMPARE(found.size(), 1);
    QCOMPARE(found.constFirst().track.title, QStringLiteral("Track 49999"));
    QVERIFY2(searchMs < 2'000, qPrintable(QStringLiteral("50.000 kayıt araması %1 ms sürdü").arg(searchMs)));
    qInfo().noquote() << QStringLiteral("P1 scale search: %1 ms").arg(searchMs);

    QElapsedTimer modelTimer;
    modelTimer.start();
    LibraryModel model(&repository);
    model.refresh();
    const qint64 modelLoadMs = modelTimer.elapsed();
    QCOMPARE(model.count(), 50'000);
    QVERIFY2(modelLoadMs < 10'000,
             qPrintable(QStringLiteral("50.000 kayıt model yüklemesi %1 ms sürdü").arg(modelLoadMs)));
    qInfo().noquote() << QStringLiteral("P1 scale model: %1 ms").arg(modelLoadMs);

    QElapsedTimer collectionsTimer;
    collectionsTimer.start();
    const QMap<QString, int> albumCounts =
        repository.collectionCounts(LibraryCollectionKind::Album);
    const qint64 collectionsMs = collectionsTimer.elapsed();
    QCOMPARE(albumCounts.size(), 1);
    QCOMPARE(albumCounts.value(QStringLiteral("Scale Album")), 50'000);
    QVERIFY2(collectionsMs < 2'000,
             qPrintable(QStringLiteral("50.000 kayıt koleksiyon özeti %1 ms sürdü")
                            .arg(collectionsMs)));

    CollectionListModel collectionModel;
    collectionModel.replace(albumCounts);
    QCOMPARE(collectionModel.count(), 1);
    QCOMPARE(collectionModel.get(0).value(QStringLiteral("name")).toString(),
             QStringLiteral("Scale Album"));
    QCOMPARE(collectionModel.get(0).value(QStringLiteral("trackCount")).toInt(), 50'000);
    qInfo().noquote() << QStringLiteral("P2.5 scale collections: %1 ms").arg(collectionsMs);

    const QString changedPath = rootPath + QStringLiteral("/49999.flac");
    QVERIFY(!repository.fileNeedsScan(rootId, changedPath, 50'999, 59'999));
    Track changed;
    changed.url = QUrl::fromLocalFile(changedPath);
    changed.title = QStringLiteral("Track 49999 updated");
    changed.artist = QStringLiteral("Scale Artist");
    changed.albumArtist = changed.artist;
    changed.album = QStringLiteral("Scale Album");
    changed.durationUs = 180'000'000;
    const qint64 generation = repository.beginScan(rootId);
    QElapsedTimer incrementalTimer;
    incrementalTimer.start();
    QVERIFY(repository.upsertScannedTrack(rootId, changed, 51'000, 60'000, generation) > 0);
    const qint64 incrementalMs = incrementalTimer.elapsed();
    QVERIFY2(incrementalMs < 2'000,
             qPrintable(QStringLiteral("Tek dosya artımlı güncellemesi %1 ms sürdü").arg(incrementalMs)));
    qInfo().noquote() << QStringLiteral("P1 scale incremental update: %1 ms").arg(incrementalMs);

    sqlite3_finalize(fileInsert);
    sqlite3_finalize(recordingInsert);
    sqlite3_close(writer);
}

QTEST_GUILESS_MAIN(LibraryScaleTest)

#include "LibraryScaleTest.moc"
