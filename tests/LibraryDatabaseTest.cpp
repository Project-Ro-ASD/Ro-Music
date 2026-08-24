// SPDX-License-Identifier: GPL-3.0-or-later
#include "library/LibraryDatabase.h"

#include <QDir>
#include <QFile>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest>

#include <sqlite3.h>

using RoMusic::LibraryDatabase;

namespace {

class SqliteConnection final
{
public:
    explicit SqliteConnection(const QString &path)
    {
        const QByteArray encodedPath = QFile::encodeName(path);
        sqlite3_open_v2(encodedPath.constData(), &database, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE, nullptr);
    }

    ~SqliteConnection()
    {
        if(database) {
            sqlite3_close(database);
        }
    }

    bool execute(const char *sql) const
    {
        return database && sqlite3_exec(database, sql, nullptr, nullptr, nullptr) == SQLITE_OK;
    }

    int scalarInt(const char *sql, int fallback = -1) const
    {
        sqlite3_stmt *statement = nullptr;
        if(!database || sqlite3_prepare_v2(database, sql, -1, &statement, nullptr) != SQLITE_OK) {
            return fallback;
        }
        const int value = sqlite3_step(statement) == SQLITE_ROW ? sqlite3_column_int(statement, 0) : fallback;
        sqlite3_finalize(statement);
        return value;
    }

    sqlite3 *database = nullptr;
};

} // namespace

class LibraryDatabaseTest final : public QObject
{
    Q_OBJECT

private slots:
    void defaultPathUsesXdgDataLocation();
    void createsVersionedWalSchema();
    void reopensWithoutRepeatingMigration();
    void modelsRecordingFileVariantsAndArtistCredits();
    void rejectsNewerSchema();
    void rejectsIncompleteCurrentSchema();
    void rollsBackFailedMigration();
    void upgradesVersionOneWithoutLosingRows();
};

void LibraryDatabaseTest::defaultPathUsesXdgDataLocation()
{
    const QString dataLocation = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QCOMPARE(LibraryDatabase::defaultDatabasePath(), QDir(dataLocation).filePath(QStringLiteral("library.sqlite3")));
}

void LibraryDatabaseTest::createsVersionedWalSchema()
{
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    const QString path = temporaryDirectory.filePath(QStringLiteral("nested/library.sqlite3"));

    LibraryDatabase database(path);
    QVERIFY2(database.open(), qPrintable(database.lastError()));
    QCOMPARE(database.schemaVersion(), LibraryDatabase::LatestSchemaVersion);
    QCOMPARE(database.journalMode(), QStringLiteral("wal"));
    QVERIFY(database.foreignKeysEnabled());

    SqliteConnection check(path);
    QVERIFY(check.database);
    QCOMPARE(check.scalarInt("SELECT count(*) FROM sqlite_master WHERE type='table' AND name IN "
                             "('schema_migrations','artists','artist_credits','artist_credit_items','albums',"
                             "'recordings','library_roots','media_files','exclusions','genres','recording_genres',"
                             "'favorites','recording_stats','playlists','playlist_items','queue_items','playback_state');"),
             17);
}

void LibraryDatabaseTest::reopensWithoutRepeatingMigration()
{
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    const QString path = temporaryDirectory.filePath(QStringLiteral("library.sqlite3"));

    {
        LibraryDatabase database(path);
        QVERIFY2(database.open(), qPrintable(database.lastError()));
    }
    {
        LibraryDatabase database(path);
        QVERIFY2(database.open(), qPrintable(database.lastError()));
        QCOMPARE(database.schemaVersion(), LibraryDatabase::LatestSchemaVersion);
    }

    SqliteConnection check(path);
    QCOMPARE(check.scalarInt("SELECT count(*) FROM schema_migrations;"), 3);
}

void LibraryDatabaseTest::modelsRecordingFileVariantsAndArtistCredits()
{
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    const QString path = temporaryDirectory.filePath(QStringLiteral("library.sqlite3"));

    LibraryDatabase database(path);
    QVERIFY2(database.open(), qPrintable(database.lastError()));

    SqliteConnection connection(path);
    QVERIFY(connection.execute("PRAGMA foreign_keys = ON;"));
    QVERIFY(connection.execute(
        "INSERT INTO library_roots(id,path) VALUES(1,'/music');"
        "INSERT INTO artists(id,name) VALUES(1,'Artist A'),(2,'Artist B');"
        "INSERT INTO artist_credits(id) VALUES(1);"
        "INSERT INTO artist_credit_items(artist_credit_id,position,artist_id,join_phrase) "
        "VALUES(1,0,1,' & '),(1,1,2,'');"
        "INSERT INTO albums(id,title,album_artist_credit_id) VALUES(1,'Album',1);"
        "INSERT INTO recordings(id,title,artist_credit_id,album_id,duration_us) "
        "VALUES(1,'Song',1,1,180000000);"
        "INSERT INTO media_files(recording_id,library_root_id,path,codec,sample_rate,bit_depth) "
        "VALUES(1,1,'/music/song.flac','FLAC',96000,24),"
        "      (1,1,'/music/song.mp3','MP3',44100,NULL);"));

    QCOMPARE(connection.scalarInt("SELECT count(*) FROM media_files WHERE recording_id=1;"), 2);
    QCOMPARE(connection.scalarInt("SELECT count(*) FROM artist_credit_items WHERE artist_credit_id=1;"), 2);
    QVERIFY(!connection.execute(
        "INSERT INTO artist_credit_items(artist_credit_id,position,artist_id) VALUES(1,2,999);"));
}

void LibraryDatabaseTest::rejectsNewerSchema()
{
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    const QString path = temporaryDirectory.filePath(QStringLiteral("library.sqlite3"));

    {
        SqliteConnection connection(path);
        QVERIFY(connection.database);
        QVERIFY(connection.execute("PRAGMA user_version = 999;"));
    }

    LibraryDatabase database(path);
    QVERIFY(!database.open());
    QVERIFY(!database.isOpen());
    QVERIFY(database.lastError().contains(QStringLiteral("daha yeni")));
}

void LibraryDatabaseTest::rejectsIncompleteCurrentSchema()
{
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    const QString path = temporaryDirectory.filePath(QStringLiteral("library.sqlite3"));

    {
        SqliteConnection connection(path);
        QVERIFY(connection.database);
        QVERIFY(connection.execute("PRAGMA user_version = 3;"));
    }

    LibraryDatabase database(path);
    QVERIFY(!database.open());
    QVERIFY(!database.isOpen());
    QVERIFY(database.lastError().contains(QStringLiteral("eksik")));
}

void LibraryDatabaseTest::rollsBackFailedMigration()
{
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    const QString path = temporaryDirectory.filePath(QStringLiteral("library.sqlite3"));

    {
        SqliteConnection connection(path);
        QVERIFY(connection.database);
        QVERIFY(connection.execute("CREATE TABLE artists(conflict INTEGER);"));
    }

    LibraryDatabase database(path);
    QVERIFY(!database.open());
    QVERIFY(!database.isOpen());

    SqliteConnection check(path);
    QCOMPARE(check.scalarInt("PRAGMA user_version;"), 0);
    QCOMPARE(check.scalarInt(
                 "SELECT count(*) FROM sqlite_master WHERE type='table' AND name='schema_migrations';"),
             0);
}

void LibraryDatabaseTest::upgradesVersionOneWithoutLosingRows()
{
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    const QString path = temporaryDirectory.filePath(QStringLiteral("library.sqlite3"));

    {
        LibraryDatabase current(path);
        QVERIFY2(current.open(), qPrintable(current.lastError()));
    }
    {
        SqliteConnection versionOne(path);
        QVERIFY(versionOne.execute(R"SQL(
PRAGMA foreign_keys=OFF;
DROP TABLE exclusions;
DROP TABLE recording_genres;
DROP TABLE genres;
DROP TABLE favorites;
DROP TABLE recording_stats;
DROP TABLE playlist_items;
DROP TABLE playlists;
DROP TABLE queue_items;
DROP TABLE playback_state;
ALTER TABLE media_files DROP COLUMN palette_json;
ALTER TABLE media_files DROP COLUMN available;
ALTER TABLE media_files DROP COLUMN artwork_url;
ALTER TABLE media_files DROP COLUMN last_seen_scan;
ALTER TABLE library_roots DROP COLUMN scan_generation;
DELETE FROM schema_migrations WHERE version=2;
DELETE FROM schema_migrations WHERE version=3;
PRAGMA user_version=1;
INSERT INTO library_roots(id,path) VALUES(1,'/music');
INSERT INTO artists(id,name) VALUES(1,'Artist');
INSERT INTO artist_credits(id) VALUES(1);
INSERT INTO artist_credit_items(artist_credit_id,position,artist_id) VALUES(1,0,1);
INSERT INTO recordings(id,title,artist_credit_id,duration_us) VALUES(1,'Song',1,1000000);
INSERT INTO media_files(id,recording_id,library_root_id,path) VALUES(1,1,1,'/music/song.flac');
)SQL"));
    }

    LibraryDatabase upgraded(path);
    QVERIFY2(upgraded.open(), qPrintable(upgraded.lastError()));
    QCOMPARE(upgraded.schemaVersion(), LibraryDatabase::LatestSchemaVersion);
    SqliteConnection check(path);
    QCOMPARE(check.scalarInt("SELECT count(*) FROM recordings;"), 1);
    QCOMPARE(check.scalarInt("SELECT count(*) FROM media_files WHERE available=1;"), 1);
    QCOMPARE(check.scalarInt("SELECT count(*) FROM schema_migrations;"), 3);
}

QTEST_GUILESS_MAIN(LibraryDatabaseTest)

#include "LibraryDatabaseTest.moc"
