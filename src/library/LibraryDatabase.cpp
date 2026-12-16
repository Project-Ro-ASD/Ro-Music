// SPDX-License-Identifier: GPL-3.0-or-later
#include "LibraryDatabase.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>

#include <sqlite3.h>

#include <utility>

namespace RoMusic {
namespace {

constexpr const char *Migration1 = R"SQL(
CREATE TABLE schema_migrations (
    version INTEGER PRIMARY KEY,
    applied_at INTEGER NOT NULL DEFAULT (unixepoch())
);

CREATE TABLE artists (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    name TEXT NOT NULL CHECK (length(trim(name)) > 0),
    sort_name TEXT,
    musicbrainz_id TEXT UNIQUE
);

CREATE TABLE artist_credits (
    id INTEGER PRIMARY KEY AUTOINCREMENT
);

CREATE TABLE artist_credit_items (
    artist_credit_id INTEGER NOT NULL REFERENCES artist_credits(id) ON DELETE CASCADE,
    position INTEGER NOT NULL CHECK (position >= 0),
    artist_id INTEGER NOT NULL REFERENCES artists(id) ON DELETE RESTRICT,
    join_phrase TEXT NOT NULL DEFAULT '',
    role TEXT NOT NULL DEFAULT 'primary',
    PRIMARY KEY (artist_credit_id, position)
);

CREATE TABLE albums (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    title TEXT NOT NULL CHECK (length(trim(title)) > 0),
    album_artist_credit_id INTEGER REFERENCES artist_credits(id) ON DELETE SET NULL,
    release_year INTEGER,
    musicbrainz_release_group_id TEXT UNIQUE
);

CREATE TABLE recordings (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    title TEXT NOT NULL CHECK (length(trim(title)) > 0),
    artist_credit_id INTEGER REFERENCES artist_credits(id) ON DELETE SET NULL,
    album_id INTEGER REFERENCES albums(id) ON DELETE SET NULL,
    duration_us INTEGER CHECK (duration_us IS NULL OR duration_us >= 0),
    track_number INTEGER CHECK (track_number IS NULL OR track_number > 0),
    disc_number INTEGER CHECK (disc_number IS NULL OR disc_number > 0),
    musicbrainz_recording_id TEXT UNIQUE
);

CREATE TABLE library_roots (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    path TEXT NOT NULL UNIQUE CHECK (length(path) > 0),
    enabled INTEGER NOT NULL DEFAULT 1 CHECK (enabled IN (0, 1)),
    added_at INTEGER NOT NULL DEFAULT (unixepoch())
);

CREATE TABLE media_files (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    recording_id INTEGER NOT NULL REFERENCES recordings(id) ON DELETE CASCADE,
    library_root_id INTEGER REFERENCES library_roots(id) ON DELETE SET NULL,
    path TEXT NOT NULL UNIQUE CHECK (length(path) > 0),
    size_bytes INTEGER CHECK (size_bytes IS NULL OR size_bytes >= 0),
    modified_ms INTEGER,
    codec TEXT,
    sample_rate INTEGER CHECK (sample_rate IS NULL OR sample_rate > 0),
    bit_depth INTEGER CHECK (bit_depth IS NULL OR bit_depth > 0),
    channels INTEGER CHECK (channels IS NULL OR channels > 0),
    duration_us INTEGER CHECK (duration_us IS NULL OR duration_us >= 0),
    content_hash TEXT,
    last_seen_at INTEGER NOT NULL DEFAULT (unixepoch())
);

CREATE INDEX media_files_recording_idx ON media_files(recording_id);
CREATE INDEX media_files_library_root_idx ON media_files(library_root_id);
CREATE INDEX recordings_album_idx ON recordings(album_id);
CREATE INDEX artist_credit_items_artist_idx ON artist_credit_items(artist_id);
)SQL";

constexpr const char *Migration2 = R"SQL(
ALTER TABLE library_roots ADD COLUMN scan_generation INTEGER NOT NULL DEFAULT 0;
ALTER TABLE media_files ADD COLUMN last_seen_scan INTEGER NOT NULL DEFAULT 0;
ALTER TABLE media_files ADD COLUMN artwork_url TEXT;
ALTER TABLE media_files ADD COLUMN available INTEGER NOT NULL DEFAULT 1 CHECK (available IN (0, 1));
ALTER TABLE media_files ADD COLUMN palette_json TEXT NOT NULL DEFAULT '{}';

CREATE TABLE exclusions (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    library_root_id INTEGER NOT NULL REFERENCES library_roots(id) ON DELETE CASCADE,
    path TEXT NOT NULL CHECK (length(path) > 0),
    UNIQUE (library_root_id, path)
);

CREATE TABLE genres (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    name TEXT NOT NULL UNIQUE CHECK (length(trim(name)) > 0)
);

CREATE TABLE recording_genres (
    recording_id INTEGER NOT NULL REFERENCES recordings(id) ON DELETE CASCADE,
    genre_id INTEGER NOT NULL REFERENCES genres(id) ON DELETE CASCADE,
    PRIMARY KEY (recording_id, genre_id)
);

CREATE TABLE favorites (
    recording_id INTEGER PRIMARY KEY REFERENCES recordings(id) ON DELETE CASCADE,
    added_at INTEGER NOT NULL DEFAULT (unixepoch())
);

CREATE TABLE recording_stats (
    recording_id INTEGER PRIMARY KEY REFERENCES recordings(id) ON DELETE CASCADE,
    play_count INTEGER NOT NULL DEFAULT 0 CHECK (play_count >= 0),
    last_played_at INTEGER
);

CREATE TABLE playlists (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    name TEXT NOT NULL UNIQUE CHECK (length(trim(name)) > 0),
    created_at INTEGER NOT NULL DEFAULT (unixepoch()),
    updated_at INTEGER NOT NULL DEFAULT (unixepoch())
);

CREATE TABLE playlist_items (
    playlist_id INTEGER NOT NULL REFERENCES playlists(id) ON DELETE CASCADE,
    position INTEGER NOT NULL CHECK (position >= 0),
    recording_id INTEGER NOT NULL REFERENCES recordings(id) ON DELETE CASCADE,
    PRIMARY KEY (playlist_id, position)
);

CREATE TABLE queue_items (
    position INTEGER PRIMARY KEY CHECK (position >= 0),
    media_file_id INTEGER REFERENCES media_files(id) ON DELETE SET NULL,
    url TEXT NOT NULL CHECK (length(url) > 0),
    title TEXT NOT NULL,
    artist TEXT NOT NULL,
    album TEXT NOT NULL DEFAULT '',
    duration_us INTEGER NOT NULL DEFAULT 0 CHECK (duration_us >= 0),
    artwork_url TEXT NOT NULL DEFAULT '',
    genre TEXT NOT NULL DEFAULT '',
    palette_json TEXT NOT NULL DEFAULT '{}'
);

CREATE TABLE playback_state (
    singleton_id INTEGER PRIMARY KEY CHECK (singleton_id = 1),
    current_index INTEGER NOT NULL DEFAULT -1 CHECK (current_index >= -1),
    position_ms INTEGER NOT NULL DEFAULT 0 CHECK (position_ms >= 0),
    volume REAL NOT NULL DEFAULT 1.0 CHECK (volume >= 0.0 AND volume <= 1.0),
    updated_at INTEGER NOT NULL DEFAULT (unixepoch())
);

INSERT INTO playback_state(singleton_id) VALUES(1);
CREATE INDEX exclusions_root_idx ON exclusions(library_root_id);
CREATE INDEX playlist_items_recording_idx ON playlist_items(recording_id);
CREATE INDEX recording_stats_last_played_idx ON recording_stats(last_played_at DESC);
)SQL";

constexpr const char *Migration3 = R"SQL(
ALTER TABLE playlists ADD COLUMN cover_key TEXT NOT NULL DEFAULT '';
ALTER TABLE playlists ADD COLUMN cover_custom INTEGER NOT NULL DEFAULT 0 CHECK (cover_custom IN (0, 1));
)SQL";

constexpr const char *Migration4 = R"SQL(
CREATE TABLE metadata_candidates (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    recording_id INTEGER NOT NULL REFERENCES recordings(id) ON DELETE CASCADE,
    provider TEXT NOT NULL CHECK (length(trim(provider)) > 0),
    provider_item_id TEXT NOT NULL CHECK (length(trim(provider_item_id)) > 0),
    recording_mbid TEXT NOT NULL DEFAULT '',
    release_mbid TEXT NOT NULL DEFAULT '',
    title TEXT NOT NULL CHECK (length(trim(title)) > 0),
    artist TEXT NOT NULL DEFAULT '',
    album TEXT NOT NULL DEFAULT '',
    duration_us INTEGER CHECK (duration_us IS NULL OR duration_us >= 0),
    provider_score INTEGER NOT NULL DEFAULT 0 CHECK (provider_score BETWEEN 0 AND 100),
    fetched_at INTEGER NOT NULL DEFAULT (unixepoch()),
    UNIQUE (recording_id, provider, provider_item_id)
);

CREATE TABLE metadata_selections (
    recording_id INTEGER PRIMARY KEY REFERENCES recordings(id) ON DELETE CASCADE,
    candidate_id INTEGER NOT NULL REFERENCES metadata_candidates(id) ON DELETE RESTRICT,
    selected_at INTEGER NOT NULL DEFAULT (unixepoch())
);

CREATE TABLE metadata_search_cache (
    recording_id INTEGER NOT NULL REFERENCES recordings(id) ON DELETE CASCADE,
    provider TEXT NOT NULL CHECK (length(trim(provider)) > 0),
    query_title TEXT NOT NULL,
    query_artist TEXT NOT NULL DEFAULT '',
    result_count INTEGER NOT NULL DEFAULT 0 CHECK (result_count >= 0),
    fetched_at INTEGER NOT NULL DEFAULT (unixepoch()),
    PRIMARY KEY (recording_id, provider)
);

CREATE INDEX metadata_candidates_recording_idx ON metadata_candidates(recording_id, provider);
CREATE INDEX metadata_candidates_recording_mbid_idx ON metadata_candidates(recording_mbid);
)SQL";

constexpr const char *Migration5 = R"SQL(
ALTER TABLE metadata_candidates ADD COLUMN version_info TEXT NOT NULL DEFAULT '';
)SQL";

} // namespace

LibraryDatabase::LibraryDatabase(QString databasePath)
    : m_databasePath(std::move(databasePath))
{
}

LibraryDatabase::~LibraryDatabase()
{
    close();
}

QString LibraryDatabase::defaultDatabasePath()
{
    return QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation))
        .filePath(QStringLiteral("library.sqlite3"));
}

bool LibraryDatabase::open()
{
    if(m_database) {
        return true;
    }
    m_lastError.clear();
    if(m_databasePath.isEmpty()) {
        m_lastError = QStringLiteral("Veritabanı yolu boş olamaz.");
        return false;
    }

    if(m_databasePath != QStringLiteral(":memory:")) {
        const QString parentPath = QFileInfo(m_databasePath).absolutePath();
        if(!QDir().mkpath(parentPath)) {
            m_lastError = QStringLiteral("Veritabanı dizini oluşturulamadı: %1").arg(parentPath);
            return false;
        }
    }

    const QByteArray encodedPath = QFile::encodeName(m_databasePath);
    const int result = sqlite3_open_v2(encodedPath.constData(), &m_database,
                                       SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_FULLMUTEX,
                                       nullptr);
    if(result != SQLITE_OK) {
        setSqliteError(QStringLiteral("Veritabanı açılamadı"));
        close();
        return false;
    }

    sqlite3_extended_result_codes(m_database, 1);
    sqlite3_busy_timeout(m_database, 5000);
    const int existingVersion = schemaVersion();
    if(existingVersion > LatestSchemaVersion) {
        m_lastError = QStringLiteral("Veritabanı şema sürümü (%1) bu uygulamadan daha yeni (%2).")
                          .arg(existingVersion)
                          .arg(LatestSchemaVersion);
        close();
        return false;
    }
    if(!configureConnection() || !applyMigrations() || !validateSchema()) {
        close();
        return false;
    }
    return true;
}

void LibraryDatabase::close()
{
    if(m_database) {
        sqlite3_close(m_database);
        m_database = nullptr;
    }
}

bool LibraryDatabase::isOpen() const
{
    return m_database != nullptr;
}

QString LibraryDatabase::databasePath() const
{
    return m_databasePath;
}

QString LibraryDatabase::lastError() const
{
    return m_lastError;
}

int LibraryDatabase::schemaVersion() const
{
    return scalarInt("PRAGMA user_version;");
}

QString LibraryDatabase::journalMode() const
{
    return scalarText("PRAGMA journal_mode;").toLower();
}

bool LibraryDatabase::foreignKeysEnabled() const
{
    return scalarInt("PRAGMA foreign_keys;", 0) == 1;
}

bool LibraryDatabase::configureConnection()
{
    if(!execute("PRAGMA foreign_keys = ON;")) {
        return false;
    }
    if(!execute("PRAGMA trusted_schema = OFF;")) {
        return false;
    }
    if(!execute("PRAGMA journal_mode = WAL;")) {
        return false;
    }
    if(!foreignKeysEnabled()) {
        m_lastError = QStringLiteral("SQLite yabancı anahtar denetimi etkinleştirilemedi.");
        return false;
    }
    if(m_databasePath != QStringLiteral(":memory:") && journalMode() != QStringLiteral("wal")) {
        m_lastError = QStringLiteral("SQLite WAL günlükleme modu etkinleştirilemedi.");
        return false;
    }
    return true;
}

bool LibraryDatabase::applyMigrations()
{
    int version = schemaVersion();
    if(version < 0) {
        m_lastError = QStringLiteral("SQLite şema sürümü okunamadı.");
        return false;
    }
    if(version < 1 && !applyMigration(1, Migration1)) {
        return false;
    }
    if(version < 2 && !applyMigration(2, Migration2)) {
        return false;
    }
    if(version < 3 && !applyMigration(3, Migration3)) {
        return false;
    }
    if(version < 4 && !applyMigration(4, Migration4)) {
        return false;
    }
    if(version < 5 && !applyMigration(5, Migration5)) {
        return false;
    }
    version = schemaVersion();
    if(version != LatestSchemaVersion) {
        m_lastError = QStringLiteral("Veritabanı şema yükseltmesi tamamlanamadı: %1/%2.")
                          .arg(version)
                          .arg(LatestSchemaVersion);
        return false;
    }
    return true;
}

bool LibraryDatabase::validateSchema()
{
    if(scalarText("PRAGMA quick_check;") != QStringLiteral("ok")) {
        m_lastError = QStringLiteral("SQLite bütünlük denetimi başarısız.");
        return false;
    }
    constexpr const char *TableCountSql =
        "SELECT count(*) FROM sqlite_master WHERE type='table' AND name IN "
        "('schema_migrations','artists','artist_credits','artist_credit_items','albums',"
        "'recordings','library_roots','media_files','exclusions','genres','recording_genres',"
        "'favorites','recording_stats','playlists','playlist_items','queue_items','playback_state',"
        "'metadata_candidates','metadata_selections','metadata_search_cache');";
    if(scalarInt(TableCountSql) != 20
       || scalarInt("SELECT count(*) FROM schema_migrations WHERE version BETWEEN 1 AND 5;") != 5
       || scalarInt("SELECT count(*) FROM pragma_table_info('metadata_candidates') "
                    "WHERE name='version_info';") != 1) {
        m_lastError = QStringLiteral("SQLite şeması eksik veya migration kaydı tutarsız.");
        return false;
    }
    if(scalarInt("SELECT count(*) FROM pragma_foreign_key_check;") != 0) {
        m_lastError = QStringLiteral("SQLite yabancı anahtar bütünlüğü bozuk.");
        return false;
    }
    return true;
}

bool LibraryDatabase::applyMigration(int targetVersion, const char *sql)
{
    if(!execute("BEGIN IMMEDIATE;")) {
        return false;
    }
    if(!execute(sql)) {
        sqlite3_exec(m_database, "ROLLBACK;", nullptr, nullptr, nullptr);
        return false;
    }

    const QByteArray recordSql = QByteArrayLiteral("INSERT INTO schema_migrations(version) VALUES(")
        + QByteArray::number(targetVersion) + QByteArrayLiteral("); PRAGMA user_version = ")
        + QByteArray::number(targetVersion) + QByteArrayLiteral(";");
    if(!execute(recordSql.constData()) || !execute("COMMIT;")) {
        sqlite3_exec(m_database, "ROLLBACK;", nullptr, nullptr, nullptr);
        return false;
    }
    return true;
}

bool LibraryDatabase::execute(const char *sql)
{
    char *errorMessage = nullptr;
    const int result = sqlite3_exec(m_database, sql, nullptr, nullptr, &errorMessage);
    if(result == SQLITE_OK) {
        return true;
    }
    m_lastError = QStringLiteral("SQLite işlemi başarısız: %1")
                      .arg(QString::fromUtf8(errorMessage ? errorMessage : sqlite3_errmsg(m_database)));
    sqlite3_free(errorMessage);
    return false;
}

int LibraryDatabase::scalarInt(const char *sql, int fallback) const
{
    if(!m_database) {
        return fallback;
    }
    sqlite3_stmt *statement = nullptr;
    if(sqlite3_prepare_v2(m_database, sql, -1, &statement, nullptr) != SQLITE_OK) {
        return fallback;
    }
    const int value = sqlite3_step(statement) == SQLITE_ROW ? sqlite3_column_int(statement, 0) : fallback;
    sqlite3_finalize(statement);
    return value;
}

QString LibraryDatabase::scalarText(const char *sql) const
{
    if(!m_database) {
        return {};
    }
    sqlite3_stmt *statement = nullptr;
    if(sqlite3_prepare_v2(m_database, sql, -1, &statement, nullptr) != SQLITE_OK) {
        return {};
    }
    QString value;
    if(sqlite3_step(statement) == SQLITE_ROW) {
        const auto *text = sqlite3_column_text(statement, 0);
        if(text) {
            value = QString::fromUtf8(reinterpret_cast<const char *>(text));
        }
    }
    sqlite3_finalize(statement);
    return value;
}

void LibraryDatabase::setSqliteError(const QString &context)
{
    m_lastError = QStringLiteral("%1: %2").arg(context, QString::fromUtf8(sqlite3_errmsg(m_database)));
}

sqlite3 *LibraryDatabase::handle() const
{
    return m_database;
}

} // namespace RoMusic
