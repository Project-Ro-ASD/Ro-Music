// SPDX-License-Identifier: GPL-3.0-or-later
#include "LibraryRepository.h"

#include "LibraryDatabase.h"

#include <QDateTime>
#include <QColor>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUrl>

#include <sqlite3.h>

#include <algorithm>

namespace RoMusic {
namespace {

class Statement final
{
public:
    Statement(sqlite3 *database, const char *sql)
    {
        sqlite3_prepare_v2(database, sql, -1, &m_statement, nullptr);
    }

    ~Statement()
    {
        sqlite3_finalize(m_statement);
    }

    Statement(const Statement &) = delete;
    Statement &operator=(const Statement &) = delete;

    bool isValid() const { return m_statement != nullptr; }
    sqlite3_stmt *get() const { return m_statement; }

    void bind(qint64 index, qint64 value) const { sqlite3_bind_int64(m_statement, index, value); }
    void bind(qint64 index, int value) const { sqlite3_bind_int(m_statement, index, value); }
    void bind(qint64 index, double value) const { sqlite3_bind_double(m_statement, index, value); }
    void bind(qint64 index, const QString &value) const
    {
        const QByteArray bytes = value.toUtf8();
        sqlite3_bind_text(m_statement, index, bytes.constData(), bytes.size(), SQLITE_TRANSIENT);
    }
    void bindNull(qint64 index) const { sqlite3_bind_null(m_statement, index); }

private:
    sqlite3_stmt *m_statement = nullptr;
};

QString textColumn(sqlite3_stmt *statement, int column)
{
    const auto *value = sqlite3_column_text(statement, column);
    return value ? QString::fromUtf8(reinterpret_cast<const char *>(value)) : QString{};
}

QString serializedPalette(const QVariantMap &palette)
{
    QJsonObject object;
    for(auto iterator = palette.cbegin(); iterator != palette.cend(); ++iterator) {
        const QColor color = iterator.value().value<QColor>();
        if(color.isValid()) {
            object.insert(iterator.key(), color.name(QColor::HexArgb));
        }
    }
    return QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Compact));
}

QVariantMap deserializedPalette(const QString &serialized)
{
    QVariantMap palette;
    const QJsonObject object = QJsonDocument::fromJson(serialized.toUtf8()).object();
    for(auto iterator = object.constBegin(); iterator != object.constEnd(); ++iterator) {
        const QColor color(iterator.value().toString());
        if(color.isValid()) {
            palette.insert(iterator.key(), color);
        }
    }
    return palette;
}

bool execute(sqlite3_stmt *statement)
{
    return sqlite3_step(statement) == SQLITE_DONE;
}

qint64 getOrCreateArtist(sqlite3 *database, const QString &name)
{
    Statement find(database, "SELECT id FROM artists WHERE name=? COLLATE NOCASE ORDER BY id LIMIT 1;");
    if(!find.isValid()) {
        return -1;
    }
    find.bind(1, name);
    if(sqlite3_step(find.get()) == SQLITE_ROW) {
        return sqlite3_column_int64(find.get(), 0);
    }

    Statement insert(database, "INSERT INTO artists(name) VALUES(?);");
    if(!insert.isValid()) {
        return -1;
    }
    insert.bind(1, name);
    return execute(insert.get()) ? sqlite3_last_insert_rowid(database) : -1;
}

qint64 getOrCreateArtistCredit(sqlite3 *database, const QStringList &artistNames)
{
    QStringList normalized;
    for(const QString &name : artistNames) {
        const QString trimmed = name.trimmed();
        if(!trimmed.isEmpty() && !normalized.contains(trimmed, Qt::CaseInsensitive)) {
            normalized.append(trimmed);
        }
    }
    if(normalized.isEmpty()) {
        return -1;
    }

    Statement candidates(database, R"SQL(
SELECT credit.id
FROM artist_credits credit
WHERE (SELECT count(*) FROM artist_credit_items item
       WHERE item.artist_credit_id=credit.id)=?;
)SQL");
    candidates.bind(1, normalized.size());
    while(sqlite3_step(candidates.get()) == SQLITE_ROW) {
        const qint64 creditId = sqlite3_column_int64(candidates.get(), 0);
        Statement names(database, R"SQL(
SELECT artist.name FROM artist_credit_items item
JOIN artists artist ON artist.id=item.artist_id
WHERE item.artist_credit_id=? ORDER BY item.position;
)SQL");
        names.bind(1, creditId);
        QStringList stored;
        while(sqlite3_step(names.get()) == SQLITE_ROW) {
            stored.append(textColumn(names.get(), 0));
        }
        bool equal = stored.size() == normalized.size();
        for(qsizetype index = 0; equal && index < stored.size(); ++index) {
            equal = stored.at(index).compare(normalized.at(index), Qt::CaseInsensitive) == 0;
        }
        if(equal) {
            return creditId;
        }
    }

    Statement insertCredit(database, "INSERT INTO artist_credits DEFAULT VALUES;");
    if(!insertCredit.isValid() || !execute(insertCredit.get())) {
        return -1;
    }
    const qint64 creditId = sqlite3_last_insert_rowid(database);
    Statement insertItem(database, R"SQL(
INSERT INTO artist_credit_items(artist_credit_id,position,artist_id,join_phrase,role)
VALUES(?,?,?,?,?);
)SQL");
    if(!insertItem.isValid()) {
        return -1;
    }
    for(qsizetype index = 0; index < normalized.size(); ++index) {
        const qint64 artistId = getOrCreateArtist(database, normalized.at(index));
        if(artistId < 0) {
            return -1;
        }
        sqlite3_reset(insertItem.get());
        sqlite3_clear_bindings(insertItem.get());
        insertItem.bind(1, creditId);
        insertItem.bind(2, static_cast<qint64>(index));
        insertItem.bind(3, artistId);
        insertItem.bind(4, index + 1 < normalized.size() ? QStringLiteral(", ") : QString{});
        insertItem.bind(5, index == 0 ? QStringLiteral("primary") : QStringLiteral("featured"));
        if(!execute(insertItem.get())) {
            return -1;
        }
    }
    return creditId;
}

qint64 getOrCreateAlbum(sqlite3 *database, const QString &title, qint64 artistCreditId)
{
    if(title.trimmed().isEmpty()) {
        return -1;
    }
    Statement find(database, R"SQL(
SELECT id FROM albums
WHERE title=? COLLATE NOCASE AND album_artist_credit_id=?
ORDER BY id LIMIT 1;
)SQL");
    if(!find.isValid()) {
        return -1;
    }
    find.bind(1, title);
    find.bind(2, artistCreditId);
    if(sqlite3_step(find.get()) == SQLITE_ROW) {
        return sqlite3_column_int64(find.get(), 0);
    }

    Statement insert(database, "INSERT INTO albums(title,album_artist_credit_id) VALUES(?,?);");
    if(!insert.isValid()) {
        return -1;
    }
    insert.bind(1, title);
    insert.bind(2, artistCreditId);
    return execute(insert.get()) ? sqlite3_last_insert_rowid(database) : -1;
}

qint64 getOrCreateGenre(sqlite3 *database, const QString &name)
{
    if(name.trimmed().isEmpty()) {
        return -1;
    }
    Statement insert(database, "INSERT OR IGNORE INTO genres(name) VALUES(?);");
    insert.bind(1, name.trimmed());
    if(!execute(insert.get())) {
        return -1;
    }
    Statement find(database, "SELECT id FROM genres WHERE name=? COLLATE NOCASE LIMIT 1;");
    find.bind(1, name.trimmed());
    return sqlite3_step(find.get()) == SQLITE_ROW ? sqlite3_column_int64(find.get(), 0) : -1;
}

LibraryTrackRecord trackRecord(sqlite3_stmt *statement, bool encodedUrl = false)
{
    LibraryTrackRecord record;
    record.recordingId = sqlite3_column_int64(statement, 0);
    record.mediaFileId = sqlite3_column_int64(statement, 1);
    record.libraryRootId = sqlite3_column_int64(statement, 2);
    record.track.id = QStringLiteral("library:%1").arg(record.recordingId);
    const QString storedUrl = textColumn(statement, 3);
    record.track.url = encodedUrl ? QUrl(storedUrl) : QUrl::fromLocalFile(storedUrl);
    record.track.title = textColumn(statement, 4);
    record.track.artist = textColumn(statement, 5);
    record.track.artists = record.track.artist.split(QStringLiteral(", "), Qt::SkipEmptyParts);
    record.track.album = textColumn(statement, 6);
    record.track.durationUs = sqlite3_column_int64(statement, 7);
    record.track.coverUrl = QUrl(textColumn(statement, 8));
    record.favorite = sqlite3_column_int(statement, 9) != 0;
    record.playCount = sqlite3_column_int(statement, 10);
    record.lastPlayedAt = sqlite3_column_int64(statement, 11);
    record.track.genre = textColumn(statement, 12);
    record.track.genres = record.track.genre.split(QStringLiteral(", "), Qt::SkipEmptyParts);
    record.track.mediaFileId = record.mediaFileId;
    record.track.palette = deserializedPalette(textColumn(statement, 13));
    return record;
}

constexpr const char *LibraryRowsCte = R"SQL(
WITH library_rows AS (
    SELECT recording.id AS recording_id,
           media.id AS media_file_id,
           media.library_root_id,
           media.path,
           COALESCE(NULLIF(chosen.title, ''), recording.title) AS title,
           COALESCE(NULLIF(chosen.artist, ''), (
               SELECT group_concat(piece, '') FROM (
                   SELECT artist.name || item.join_phrase AS piece
                   FROM artist_credit_items item
                   JOIN artists artist ON artist.id=item.artist_id
                   WHERE item.artist_credit_id=recording.artist_credit_id
                   ORDER BY item.position
               )
           ), 'Bilinmeyen sanatçı') AS artist,
           COALESCE(NULLIF(chosen.album, ''), album.title, '') AS album,
           COALESCE(recording.duration_us, media.duration_us, 0) AS duration_us,
           COALESCE(media.artwork_url, '') AS artwork_url,
           favorite.recording_id IS NOT NULL AS favorite,
           COALESCE(stats.play_count, 0) AS play_count,
           COALESCE(stats.last_played_at, 0) AS last_played_at,
           COALESCE((
               SELECT group_concat(genre.name, ', ')
               FROM recording_genres relation
               JOIN genres genre ON genre.id=relation.genre_id
               WHERE relation.recording_id=recording.id
           ), '') AS genre,
           media.palette_json
    FROM media_files media
    JOIN library_roots root ON root.id=media.library_root_id AND root.enabled=1
    JOIN recordings recording ON recording.id=media.recording_id
    LEFT JOIN albums album ON album.id=recording.album_id
    LEFT JOIN metadata_selections selection ON selection.recording_id=recording.id
    LEFT JOIN metadata_candidates chosen ON chosen.id=selection.candidate_id
    LEFT JOIN favorites favorite ON favorite.recording_id=recording.id
    LEFT JOIN recording_stats stats ON stats.recording_id=recording.id
    WHERE media.available=1
)
)SQL";

} // namespace

LibraryRepository::LibraryRepository(LibraryDatabase &database)
    : m_database(database)
{
}

QString LibraryRepository::lastError() const
{
    return m_lastError;
}

QString LibraryRepository::normalizedPath(const QString &path) const
{
    const QFileInfo info(path);
    const QString canonical = info.canonicalFilePath();
    return QDir::cleanPath(canonical.isEmpty() ? info.absoluteFilePath() : canonical);
}

qint64 LibraryRepository::addLibraryRoot(const QString &path)
{
    m_lastError.clear();
    const QString normalized = normalizedPath(path);
    if(!QFileInfo(normalized).isDir()) {
        m_lastError = QStringLiteral("Kütüphane kökü mevcut bir klasör olmalıdır: %1").arg(normalized);
        return -1;
    }
    Statement insert(m_database.handle(), R"SQL(
INSERT INTO library_roots(path,enabled) VALUES(?,1)
ON CONFLICT(path) DO UPDATE SET enabled=1;
)SQL");
    if(!insert.isValid()) {
        setDatabaseError(QStringLiteral("Kütüphane kökü sorgusu hazırlanamadı"));
        return -1;
    }
    insert.bind(1, normalized);
    if(!execute(insert.get())) {
        setDatabaseError(QStringLiteral("Kütüphane kökü eklenemedi"));
        return -1;
    }
    Statement find(m_database.handle(), "SELECT id FROM library_roots WHERE path=?;");
    find.bind(1, normalized);
    if(sqlite3_step(find.get()) != SQLITE_ROW) {
        setDatabaseError(QStringLiteral("Kütüphane kökü okunamadı"));
        return -1;
    }
    return sqlite3_column_int64(find.get(), 0);
}

bool LibraryRepository::setLibraryRootEnabled(qint64 rootId, bool enabled)
{
    m_lastError.clear();
    Statement update(m_database.handle(), "UPDATE library_roots SET enabled=? WHERE id=?;");
    update.bind(1, enabled ? 1 : 0);
    update.bind(2, rootId);
    if(!execute(update.get()) || sqlite3_changes(m_database.handle()) != 1) {
        setDatabaseError(QStringLiteral("Kütüphane kökü güncellenemedi"));
        return false;
    }
    return true;
}

QVector<LibraryRootRecord> LibraryRepository::libraryRoots()
{
    m_lastError.clear();
    QVector<LibraryRootRecord> result;
    Statement query(m_database.handle(),
                    "SELECT id,path,enabled,scan_generation FROM library_roots ORDER BY path COLLATE NOCASE;");
    if(!query.isValid()) {
        setDatabaseError(QStringLiteral("Kütüphane kökleri okunamadı"));
        return result;
    }
    while(sqlite3_step(query.get()) == SQLITE_ROW) {
        result.append({sqlite3_column_int64(query.get(), 0), textColumn(query.get(), 1),
                       sqlite3_column_int(query.get(), 2) != 0, sqlite3_column_int64(query.get(), 3)});
    }
    return result;
}

bool LibraryRepository::addExclusion(qint64 rootId, const QString &path)
{
    m_lastError.clear();
    const QString normalized = normalizedPath(path);
    Statement rootQuery(m_database.handle(), "SELECT path FROM library_roots WHERE id=?;");
    rootQuery.bind(1, rootId);
    if(sqlite3_step(rootQuery.get()) != SQLITE_ROW) {
        m_lastError = QStringLiteral("Hariç tutma için kütüphane kökü bulunamadı.");
        return false;
    }
    const QString rootPath = textColumn(rootQuery.get(), 0);
    if(normalized != rootPath && !normalized.startsWith(rootPath + QLatin1Char('/'))) {
        m_lastError = QStringLiteral("Hariç tutulan yol kütüphane kökünün içinde olmalıdır.");
        return false;
    }
    Statement insert(m_database.handle(),
                     "INSERT OR IGNORE INTO exclusions(library_root_id,path) VALUES(?,?);");
    insert.bind(1, rootId);
    insert.bind(2, normalized);
    if(!execute(insert.get())) {
        setDatabaseError(QStringLiteral("Hariç tutma eklenemedi"));
        return false;
    }
    return true;
}

bool LibraryRepository::removeExclusion(qint64 rootId, const QString &path)
{
    m_lastError.clear();
    Statement remove(m_database.handle(), "DELETE FROM exclusions WHERE library_root_id=? AND path=?;");
    remove.bind(1, rootId);
    remove.bind(2, normalizedPath(path));
    if(!execute(remove.get())) {
        setDatabaseError(QStringLiteral("Hariç tutma silinemedi"));
        return false;
    }
    return true;
}

QStringList LibraryRepository::exclusions(qint64 rootId)
{
    m_lastError.clear();
    QStringList result;
    Statement query(m_database.handle(),
                    "SELECT path FROM exclusions WHERE library_root_id=? ORDER BY path COLLATE NOCASE;");
    query.bind(1, rootId);
    while(sqlite3_step(query.get()) == SQLITE_ROW) {
        result.append(textColumn(query.get(), 0));
    }
    return result;
}

qint64 LibraryRepository::beginScan(qint64 rootId)
{
    m_lastError.clear();
    Statement update(m_database.handle(),
                     "UPDATE library_roots SET scan_generation=scan_generation+1 WHERE id=? AND enabled=1;");
    update.bind(1, rootId);
    if(!execute(update.get()) || sqlite3_changes(m_database.handle()) != 1) {
        m_lastError = QStringLiteral("Etkin kütüphane kökü tarama için bulunamadı.");
        return -1;
    }
    Statement query(m_database.handle(), "SELECT scan_generation FROM library_roots WHERE id=?;");
    query.bind(1, rootId);
    return sqlite3_step(query.get()) == SQLITE_ROW ? sqlite3_column_int64(query.get(), 0) : -1;
}

bool LibraryRepository::fileNeedsScan(qint64 rootId, const QString &path, qint64 sizeBytes, qint64 modifiedMs)
{
    m_lastError.clear();
    Statement query(m_database.handle(), R"SQL(
SELECT size_bytes,modified_ms,available FROM media_files WHERE library_root_id=? AND path=?;
)SQL");
    query.bind(1, rootId);
    query.bind(2, normalizedPath(path));
    if(sqlite3_step(query.get()) != SQLITE_ROW) {
        return true;
    }
    return sqlite3_column_int64(query.get(), 0) != sizeBytes
        || sqlite3_column_int64(query.get(), 1) != modifiedMs
        || sqlite3_column_int(query.get(), 2) == 0;
}

bool LibraryRepository::markFileSeen(qint64 rootId, const QString &path, qint64 scanGeneration)
{
    m_lastError.clear();
    Statement update(m_database.handle(), R"SQL(
UPDATE media_files SET last_seen_scan=?,last_seen_at=unixepoch(),available=1
WHERE library_root_id=? AND path=?;
)SQL");
    update.bind(1, scanGeneration);
    update.bind(2, rootId);
    update.bind(3, normalizedPath(path));
    if(!execute(update.get()) || sqlite3_changes(m_database.handle()) != 1) {
        setDatabaseError(QStringLiteral("Dosyanın tarama durumu güncellenemedi"));
        return false;
    }
    return true;
}

qint64 LibraryRepository::upsertScannedTrack(qint64 rootId, const Track &track, qint64 sizeBytes,
                                             qint64 modifiedMs, qint64 scanGeneration)
{
    m_lastError.clear();
    const QString path = normalizedPath(track.url.toLocalFile());
    if(path.isEmpty() || !track.url.isLocalFile()) {
        m_lastError = QStringLiteral("Yalnız yerel müzik dosyaları kütüphaneye eklenebilir.");
        return -1;
    }
    if(!beginTransaction()) {
        return -1;
    }

    QStringList artistNames = track.artists;
    if(artistNames.isEmpty()) {
        artistNames = {track.artist.trimmed().isEmpty()
                           ? QStringLiteral("Bilinmeyen sanatçı") : track.artist.trimmed()};
    }
    const QString albumArtist = track.albumArtist.trimmed().isEmpty()
        ? artistNames.join(QStringLiteral(", ")) : track.albumArtist.trimmed();
    const qint64 creditId = getOrCreateArtistCredit(m_database.handle(), artistNames);
    const qint64 albumCreditId = getOrCreateArtistCredit(m_database.handle(), {albumArtist});
    const qint64 albumId = albumCreditId >= 0
        ? getOrCreateAlbum(m_database.handle(), track.album.trimmed(), albumCreditId) : -1;
    if(creditId < 0 || albumCreditId < 0) {
        setDatabaseError(QStringLiteral("Sanatçı ilişkisi oluşturulamadı"));
        rollbackTransaction();
        return -1;
    }

    qint64 recordingId = -1;
    Statement existing(m_database.handle(), "SELECT recording_id FROM media_files WHERE path=?;");
    existing.bind(1, path);
    if(sqlite3_step(existing.get()) == SQLITE_ROW) {
        recordingId = sqlite3_column_int64(existing.get(), 0);
        Statement update(m_database.handle(), R"SQL(
UPDATE recordings SET title=?,artist_credit_id=?,album_id=?,duration_us=? WHERE id=?;
)SQL");
        update.bind(1, track.title.trimmed().isEmpty() ? QFileInfo(path).completeBaseName() : track.title.trimmed());
        update.bind(2, creditId);
        if(albumId >= 0) {
            update.bind(3, albumId);
        } else {
            update.bindNull(3);
        }
        update.bind(4, std::max<qint64>(0, track.durationUs));
        update.bind(5, recordingId);
        if(!execute(update.get())) {
            setDatabaseError(QStringLiteral("Kayıt metadata'sı güncellenemedi"));
            rollbackTransaction();
            return -1;
        }
    } else {
        Statement insert(m_database.handle(), R"SQL(
INSERT INTO recordings(title,artist_credit_id,album_id,duration_us) VALUES(?,?,?,?);
)SQL");
        insert.bind(1, track.title.trimmed().isEmpty() ? QFileInfo(path).completeBaseName() : track.title.trimmed());
        insert.bind(2, creditId);
        if(albumId >= 0) {
            insert.bind(3, albumId);
        } else {
            insert.bindNull(3);
        }
        insert.bind(4, std::max<qint64>(0, track.durationUs));
        if(!execute(insert.get())) {
            setDatabaseError(QStringLiteral("Kayıt oluşturulamadı"));
            rollbackTransaction();
            return -1;
        }
        recordingId = sqlite3_last_insert_rowid(m_database.handle());
    }

    Statement file(m_database.handle(), R"SQL(
INSERT INTO media_files(recording_id,library_root_id,path,size_bytes,modified_ms,duration_us,
                        artwork_url,last_seen_scan,last_seen_at,available,palette_json)
VALUES(?,?,?,?,?,?,?, ?,unixepoch(),1,?)
ON CONFLICT(path) DO UPDATE SET
    recording_id=excluded.recording_id,
    library_root_id=excluded.library_root_id,
    size_bytes=excluded.size_bytes,
    modified_ms=excluded.modified_ms,
    duration_us=excluded.duration_us,
    artwork_url=excluded.artwork_url,
    palette_json=excluded.palette_json,
    last_seen_scan=excluded.last_seen_scan,
    last_seen_at=unixepoch(),
    available=1;
)SQL");
    file.bind(1, recordingId);
    file.bind(2, rootId);
    file.bind(3, path);
    file.bind(4, std::max<qint64>(0, sizeBytes));
    file.bind(5, modifiedMs);
    file.bind(6, std::max<qint64>(0, track.durationUs));
    file.bind(7, track.coverUrl.toString(QUrl::FullyEncoded));
    file.bind(8, scanGeneration);
    file.bind(9, serializedPalette(track.palette));
    if(!execute(file.get())) {
        setDatabaseError(QStringLiteral("Müzik dosyası kaydedilemedi"));
        rollbackTransaction();
        return -1;
    }

    Statement clearGenres(m_database.handle(), "DELETE FROM recording_genres WHERE recording_id=?;");
    clearGenres.bind(1, recordingId);
    if(!execute(clearGenres.get())) {
        setDatabaseError(QStringLiteral("Eski tür ilişkisi temizlenemedi"));
        rollbackTransaction();
        return -1;
    }
    QStringList genres = track.genres;
    if(genres.isEmpty() && !track.genre.trimmed().isEmpty()) {
        genres = {track.genre.trimmed()};
    }
    for(const QString &genre : genres) {
        const qint64 genreId = getOrCreateGenre(m_database.handle(), genre);
        if(genreId < 0) {
            setDatabaseError(QStringLiteral("Tür oluşturulamadı"));
            rollbackTransaction();
            return -1;
        }
        Statement addGenre(m_database.handle(),
                           "INSERT INTO recording_genres(recording_id,genre_id) VALUES(?,?);");
        addGenre.bind(1, recordingId);
        addGenre.bind(2, genreId);
        if(!execute(addGenre.get())) {
            setDatabaseError(QStringLiteral("Tür ilişkisi oluşturulamadı"));
            rollbackTransaction();
            return -1;
        }
    }
    if(!commitTransaction()) {
        rollbackTransaction();
        return -1;
    }
    return recordingId;
}

bool LibraryRepository::finishScan(qint64 rootId, qint64 scanGeneration)
{
    m_lastError.clear();
    Statement update(m_database.handle(), R"SQL(
UPDATE media_files SET available=0
WHERE library_root_id=? AND last_seen_scan<>?;
)SQL");
    update.bind(1, rootId);
    update.bind(2, scanGeneration);
    if(!execute(update.get())) {
        setDatabaseError(QStringLiteral("Tarama sonucu tamamlanamadı"));
        return false;
    }
    return true;
}

QVector<LibraryTrackRecord> LibraryRepository::tracks(const QString &search, bool favoritesOnly,
                                                      int limit, const QString &sortMode)
{
    m_lastError.clear();
    QVector<LibraryTrackRecord> result;
    const QByteArray orderBy = sortMode == QStringLiteral("recent")
        ? QByteArrayLiteral("last_played_at DESC,title COLLATE NOCASE,path COLLATE NOCASE")
        : (sortMode == QStringLiteral("mostPlayed")
               ? QByteArrayLiteral("play_count DESC,last_played_at DESC,title COLLATE NOCASE")
               : QByteArrayLiteral("title COLLATE NOCASE,path COLLATE NOCASE"));
    const QByteArray sql = QByteArray(LibraryRowsCte) + R"SQL(
SELECT recording_id,media_file_id,library_root_id,path,title,artist,album,duration_us,
       artwork_url,favorite,play_count,last_played_at,genre,palette_json
FROM library_rows
WHERE (?='' OR title LIKE ? ESCAPE '\' OR artist LIKE ? ESCAPE '\'
             OR album LIKE ? ESCAPE '\' OR genre LIKE ? ESCAPE '\')
  AND (?=0 OR favorite=1)
)SQL" + "ORDER BY " + orderBy + R"SQL(
LIMIT CASE WHEN ?>0 THEN ? ELSE -1 END;
)SQL";
    Statement query(m_database.handle(), sql.constData());
    if(!query.isValid()) {
        setDatabaseError(QStringLiteral("Kütüphane sorgusu hazırlanamadı"));
        return result;
    }
    QString escaped = search;
    escaped.replace(QLatin1Char('\\'), QStringLiteral("\\\\"));
    escaped.replace(QLatin1Char('%'), QStringLiteral("\\%"));
    escaped.replace(QLatin1Char('_'), QStringLiteral("\\_"));
    const QString pattern = QLatin1Char('%') + escaped + QLatin1Char('%');
    query.bind(1, search);
    query.bind(2, pattern);
    query.bind(3, pattern);
    query.bind(4, pattern);
    query.bind(5, pattern);
    query.bind(6, favoritesOnly ? 1 : 0);
    query.bind(7, limit);
    query.bind(8, limit);
    int step = SQLITE_ROW;
    while((step = sqlite3_step(query.get())) == SQLITE_ROW) {
        result.append(trackRecord(query.get()));
    }
    if(step != SQLITE_DONE) {
        setDatabaseError(QStringLiteral("Kütüphane sorgusu tamamlanamadı"));
    }
    return result;
}

QMap<QString, int> LibraryRepository::collectionCounts(LibraryCollectionKind kind)
{
    m_lastError.clear();
    QByteArray sql;
    switch(kind) {
    case LibraryCollectionKind::Album:
        sql = R"SQL(
SELECT COALESCE(NULLIF(chosen.album, ''), album.title) AS name,
       count(DISTINCT recording.id)
FROM recordings recording
LEFT JOIN albums album ON recording.album_id=album.id
LEFT JOIN metadata_selections selection ON selection.recording_id=recording.id
LEFT JOIN metadata_candidates chosen ON chosen.id=selection.candidate_id
JOIN media_files media ON media.recording_id=recording.id AND media.available=1
JOIN library_roots root ON root.id=media.library_root_id AND root.enabled=1
WHERE length(trim(COALESCE(NULLIF(chosen.album, ''), album.title, '')))>0
GROUP BY name COLLATE NOCASE
ORDER BY name COLLATE NOCASE;
)SQL";
        break;
    case LibraryCollectionKind::Artist:
        sql = R"SQL(
WITH collection_artists(name, recording_id) AS (
    SELECT chosen.artist, recording.id
    FROM recordings recording
    JOIN metadata_selections selection ON selection.recording_id=recording.id
    JOIN metadata_candidates chosen ON chosen.id=selection.candidate_id
    JOIN media_files media ON media.recording_id=recording.id AND media.available=1
    JOIN library_roots root ON root.id=media.library_root_id AND root.enabled=1
    WHERE length(trim(chosen.artist))>0
    UNION
    SELECT artist.name, recording.id
    FROM artists artist
    JOIN artist_credit_items item ON item.artist_id=artist.id
    JOIN recordings recording ON recording.artist_credit_id=item.artist_credit_id
    LEFT JOIN metadata_selections selection ON selection.recording_id=recording.id
    LEFT JOIN metadata_candidates chosen ON chosen.id=selection.candidate_id
    JOIN media_files media ON media.recording_id=recording.id AND media.available=1
    JOIN library_roots root ON root.id=media.library_root_id AND root.enabled=1
    WHERE length(trim(artist.name))>0 AND length(trim(COALESCE(chosen.artist, '')))=0
)
SELECT name, count(DISTINCT recording_id)
FROM collection_artists
GROUP BY name COLLATE NOCASE
ORDER BY name COLLATE NOCASE;
)SQL";
        break;
    case LibraryCollectionKind::Genre:
        sql = R"SQL(
SELECT genre.name, count(DISTINCT recording.id)
FROM genres genre
JOIN recording_genres relation ON relation.genre_id=genre.id
JOIN recordings recording ON recording.id=relation.recording_id
JOIN media_files media ON media.recording_id=recording.id AND media.available=1
JOIN library_roots root ON root.id=media.library_root_id AND root.enabled=1
WHERE length(trim(genre.name))>0
GROUP BY genre.id
ORDER BY genre.name COLLATE NOCASE;
)SQL";
        break;
    }

    Statement query(m_database.handle(), sql.constData());
    if(!query.isValid()) {
        setDatabaseError(QStringLiteral("Koleksiyon sayıları sorgusu hazırlanamadı"));
        return {};
    }

    QMap<QString, int> result;
    int step = SQLITE_ROW;
    while((step = sqlite3_step(query.get())) == SQLITE_ROW) {
        result.insert(textColumn(query.get(), 0), sqlite3_column_int(query.get(), 1));
    }
    if(step != SQLITE_DONE) {
        setDatabaseError(QStringLiteral("Koleksiyon sayıları okunamadı"));
        return {};
    }
    return result;
}

QVector<MetadataCandidate> LibraryRepository::metadataCandidates(qint64 recordingId,
                                                                 const QString &provider)
{
    m_lastError.clear();
    QVector<MetadataCandidate> result;
    QByteArray sql = R"SQL(
SELECT candidate.id,candidate.recording_id,candidate.provider,candidate.provider_item_id,
       candidate.recording_mbid,candidate.release_mbid,candidate.title,candidate.artist,
       candidate.album,candidate.version_info,COALESCE(candidate.duration_us,0),candidate.provider_score,
       candidate.fetched_at
FROM metadata_candidates candidate
WHERE candidate.recording_id=?
)SQL";
    if(!provider.trimmed().isEmpty()) {
        sql += R"SQL(
  AND (candidate.provider=? OR candidate.id=(
      SELECT selection.candidate_id FROM metadata_selections selection
      WHERE selection.recording_id=candidate.recording_id))
)SQL";
    }
    sql += R"SQL(
ORDER BY candidate.provider_score DESC,candidate.title COLLATE NOCASE,
         candidate.album COLLATE NOCASE;
)SQL";
    Statement query(m_database.handle(), sql.constData());
    query.bind(1, recordingId);
    if(!provider.trimmed().isEmpty()) {
        query.bind(2, provider);
    }
    int step = SQLITE_ROW;
    while((step = sqlite3_step(query.get())) == SQLITE_ROW) {
        MetadataCandidate candidate;
        candidate.id = sqlite3_column_int64(query.get(), 0);
        candidate.recordingId = sqlite3_column_int64(query.get(), 1);
        candidate.provider = textColumn(query.get(), 2);
        candidate.providerItemId = textColumn(query.get(), 3);
        candidate.recordingMbid = textColumn(query.get(), 4);
        candidate.releaseMbid = textColumn(query.get(), 5);
        candidate.title = textColumn(query.get(), 6);
        candidate.artist = textColumn(query.get(), 7);
        candidate.album = textColumn(query.get(), 8);
        candidate.versionInfo = textColumn(query.get(), 9);
        candidate.durationUs = sqlite3_column_int64(query.get(), 10);
        candidate.providerScore = sqlite3_column_int(query.get(), 11);
        candidate.fetchedAt = sqlite3_column_int64(query.get(), 12);
        result.append(candidate);
    }
    if(step != SQLITE_DONE) {
        setDatabaseError(QStringLiteral("Metadata adayları okunamadı"));
    }
    return result;
}

bool LibraryRepository::metadataCacheFresh(qint64 recordingId, const QString &provider,
                                           qint64 maximumAgeSeconds)
{
    m_lastError.clear();
    Statement query(m_database.handle(), R"SQL(
SELECT fetched_at >= unixepoch()-? FROM metadata_search_cache
WHERE recording_id=? AND provider=?;
)SQL");
    query.bind(1, std::max<qint64>(0, maximumAgeSeconds));
    query.bind(2, recordingId);
    query.bind(3, provider);
    return sqlite3_step(query.get()) == SQLITE_ROW && sqlite3_column_int(query.get(), 0) != 0;
}

bool LibraryRepository::storeMetadataCandidates(qint64 recordingId, const QString &provider,
                                                const QString &queryTitle,
                                                const QString &queryArtist,
                                                const QList<MetadataCandidate> &candidates)
{
    m_lastError.clear();
    if(recordingId <= 0 || provider.trimmed().isEmpty()) {
        m_lastError = QStringLiteral("Metadata önbelleği için geçersiz kayıt veya sağlayıcı.");
        return false;
    }
    if(!beginTransaction()) {
        return false;
    }
    Statement removeOld(m_database.handle(), R"SQL(
DELETE FROM metadata_candidates
WHERE recording_id=? AND provider=?
  AND id NOT IN (SELECT candidate_id FROM metadata_selections WHERE recording_id=?);
)SQL");
    removeOld.bind(1, recordingId);
    removeOld.bind(2, provider);
    removeOld.bind(3, recordingId);
    if(!execute(removeOld.get())) {
        setDatabaseError(QStringLiteral("Eski metadata adayları temizlenemedi"));
        rollbackTransaction();
        return false;
    }

    for(const MetadataCandidate &candidate : candidates) {
        if(candidate.providerItemId.trimmed().isEmpty() || candidate.title.trimmed().isEmpty()) {
            continue;
        }
        Statement insert(m_database.handle(), R"SQL(
INSERT INTO metadata_candidates(
    recording_id,provider,provider_item_id,recording_mbid,release_mbid,title,artist,
    album,version_info,duration_us,provider_score,fetched_at)
VALUES(?,?,?,?,?,?,?,?,?,?,?,unixepoch())
ON CONFLICT(recording_id,provider,provider_item_id) DO UPDATE SET
    recording_mbid=excluded.recording_mbid,
    release_mbid=excluded.release_mbid,
    title=excluded.title,
    artist=excluded.artist,
    album=excluded.album,
    version_info=excluded.version_info,
    duration_us=excluded.duration_us,
    provider_score=excluded.provider_score,
    fetched_at=unixepoch();
)SQL");
        insert.bind(1, recordingId);
        insert.bind(2, provider);
        insert.bind(3, candidate.providerItemId);
        insert.bind(4, candidate.recordingMbid);
        insert.bind(5, candidate.releaseMbid);
        insert.bind(6, candidate.title);
        insert.bind(7, candidate.artist);
        insert.bind(8, candidate.album);
        insert.bind(9, candidate.versionInfo);
        insert.bind(10, std::max<qint64>(0, candidate.durationUs));
        insert.bind(11, std::clamp(candidate.providerScore, 0, 100));
        if(!execute(insert.get())) {
            setDatabaseError(QStringLiteral("Metadata adayı saklanamadı"));
            rollbackTransaction();
            return false;
        }
    }

    Statement cache(m_database.handle(), R"SQL(
INSERT INTO metadata_search_cache(
    recording_id,provider,query_title,query_artist,result_count,fetched_at)
VALUES(?,?,?,?,?,unixepoch())
ON CONFLICT(recording_id,provider) DO UPDATE SET
    query_title=excluded.query_title,
    query_artist=excluded.query_artist,
    result_count=excluded.result_count,
    fetched_at=unixepoch();
)SQL");
    cache.bind(1, recordingId);
    cache.bind(2, provider);
    cache.bind(3, queryTitle);
    cache.bind(4, queryArtist);
    cache.bind(5, candidates.size());
    if(!execute(cache.get())) {
        setDatabaseError(QStringLiteral("Metadata önbelleği güncellenemedi"));
        rollbackTransaction();
        return false;
    }
    if(!commitTransaction()) {
        rollbackTransaction();
        return false;
    }
    return true;
}

qint64 LibraryRepository::selectedMetadataCandidateId(qint64 recordingId)
{
    m_lastError.clear();
    Statement query(m_database.handle(),
                    "SELECT candidate_id FROM metadata_selections WHERE recording_id=?;");
    query.bind(1, recordingId);
    return sqlite3_step(query.get()) == SQLITE_ROW
        ? sqlite3_column_int64(query.get(), 0) : -1;
}

bool LibraryRepository::selectMetadataCandidate(qint64 recordingId, qint64 candidateId)
{
    m_lastError.clear();
    Statement select(m_database.handle(), R"SQL(
INSERT INTO metadata_selections(recording_id,candidate_id,selected_at)
SELECT ?,id,unixepoch() FROM metadata_candidates
WHERE id=? AND recording_id=?
ON CONFLICT(recording_id) DO UPDATE SET
    candidate_id=excluded.candidate_id,
    selected_at=unixepoch();
)SQL");
    select.bind(1, recordingId);
    select.bind(2, candidateId);
    select.bind(3, recordingId);
    if(!execute(select.get()) || sqlite3_changes(m_database.handle()) != 1) {
        m_lastError = QStringLiteral("Seçilen metadata adayı bu parçaya ait değil.");
        return false;
    }
    return true;
}

bool LibraryRepository::clearMetadataSelection(qint64 recordingId)
{
    m_lastError.clear();
    Statement clear(m_database.handle(),
                    "DELETE FROM metadata_selections WHERE recording_id=?;");
    clear.bind(1, recordingId);
    if(!execute(clear.get())) {
        setDatabaseError(QStringLiteral("Metadata seçimi kaldırılamadı"));
        return false;
    }
    return true;
}

bool LibraryRepository::setFavorite(qint64 recordingId, bool favorite)
{
    m_lastError.clear();
    Statement statement(m_database.handle(), favorite
        ? "INSERT OR IGNORE INTO favorites(recording_id) VALUES(?);"
        : "DELETE FROM favorites WHERE recording_id=?;");
    statement.bind(1, recordingId);
    if(!execute(statement.get())) {
        setDatabaseError(QStringLiteral("Favori durumu değiştirilemedi"));
        return false;
    }
    return true;
}

bool LibraryRepository::markPlayed(qint64 recordingId, qint64 playedAt)
{
    m_lastError.clear();
    if(playedAt <= 0) {
        playedAt = QDateTime::currentSecsSinceEpoch();
    }
    Statement statement(m_database.handle(), R"SQL(
INSERT INTO recording_stats(recording_id,play_count,last_played_at) VALUES(?,1,?)
ON CONFLICT(recording_id) DO UPDATE SET
    play_count=recording_stats.play_count+1,
    last_played_at=excluded.last_played_at;
)SQL");
    statement.bind(1, recordingId);
    statement.bind(2, playedAt);
    if(!execute(statement.get())) {
        setDatabaseError(QStringLiteral("Oynatma istatistiği kaydedilemedi"));
        return false;
    }
    return true;
}

qint64 LibraryRepository::createPlaylist(const QString &name)
{
    m_lastError.clear();
    const QString trimmed = name.trimmed();
    if(trimmed.isEmpty()) {
        m_lastError = QStringLiteral("Çalma listesi adı boş olamaz.");
        return -1;
    }
    Statement insert(m_database.handle(), "INSERT INTO playlists(name) VALUES(?);");
    insert.bind(1, trimmed);
    if(!execute(insert.get())) {
        setDatabaseError(QStringLiteral("Çalma listesi oluşturulamadı"));
        return -1;
    }
    return sqlite3_last_insert_rowid(m_database.handle());
}

bool LibraryRepository::deletePlaylist(qint64 playlistId)
{
    m_lastError.clear();
    Statement statement(m_database.handle(), "DELETE FROM playlists WHERE id=?;");
    statement.bind(1, playlistId);
    if(!execute(statement.get())) {
        setDatabaseError(QStringLiteral("Çalma listesi silinemedi"));
        return false;
    }
    return true;
}

QVector<PlaylistRecord> LibraryRepository::playlists()
{
    m_lastError.clear();
    QVector<PlaylistRecord> result;
    Statement query(m_database.handle(), R"SQL(
SELECT playlist.id,playlist.name,count(item.recording_id),playlist.cover_key,playlist.cover_custom
FROM playlists playlist
LEFT JOIN playlist_items item ON item.playlist_id=playlist.id
GROUP BY playlist.id,playlist.name,playlist.cover_key,playlist.cover_custom
ORDER BY playlist.name COLLATE NOCASE;
)SQL");
    while(sqlite3_step(query.get()) == SQLITE_ROW) {
        result.append({sqlite3_column_int64(query.get(), 0), textColumn(query.get(), 1),
                       sqlite3_column_int(query.get(), 2), textColumn(query.get(), 3),
                       sqlite3_column_int(query.get(), 4) != 0});
    }
    return result;
}

bool LibraryRepository::setPlaylistCover(qint64 playlistId, const QString &coverKey, bool custom)
{
    m_lastError.clear();
    const QString trimmed = coverKey.trimmed();
    if(playlistId < 0 || trimmed.isEmpty()) {
        m_lastError = QStringLiteral("Çalma listesi kapağı geçersiz.");
        return false;
    }
    Statement update(m_database.handle(),
                     "UPDATE playlists SET cover_key=?,cover_custom=?,updated_at=unixepoch() WHERE id=?;");
    update.bind(1, trimmed);
    update.bind(2, custom ? 1 : 0);
    update.bind(3, playlistId);
    if(!execute(update.get()) || sqlite3_changes(m_database.handle()) != 1) {
        setDatabaseError(QStringLiteral("Çalma listesi kapağı kaydedilemedi"));
        return false;
    }
    return true;
}

bool LibraryRepository::playlistContains(qint64 playlistId, qint64 recordingId)
{
    m_lastError.clear();
    Statement query(m_database.handle(), R"SQL(
SELECT 1 FROM playlist_items
WHERE playlist_id=? AND recording_id=?
LIMIT 1;
)SQL");
    query.bind(1, playlistId);
    query.bind(2, recordingId);
    const int result = sqlite3_step(query.get());
    if(result == SQLITE_ROW) {
        return true;
    }
    if(result != SQLITE_DONE) {
        setDatabaseError(QStringLiteral("Çalma listesi içeriği denetlenemedi"));
    }
    return false;
}

QSet<qint64> LibraryRepository::playlistRecordingIds(qint64 playlistId)
{
    m_lastError.clear();
    QSet<qint64> result;
    Statement query(m_database.handle(), R"SQL(
SELECT recording_id FROM playlist_items WHERE playlist_id=?;
)SQL");
    query.bind(1, playlistId);
    int stepResult = SQLITE_ROW;
    while((stepResult = sqlite3_step(query.get())) == SQLITE_ROW) {
        result.insert(sqlite3_column_int64(query.get(), 0));
    }
    if(stepResult != SQLITE_DONE) {
        setDatabaseError(QStringLiteral("Çalma listesi içeriği denetlenemedi"));
        result.clear();
    }
    return result;
}

bool LibraryRepository::addToPlaylist(qint64 playlistId, qint64 recordingId)
{
    m_lastError.clear();
    Statement insert(m_database.handle(), R"SQL(
INSERT INTO playlist_items(playlist_id,position,recording_id)
SELECT ?,COALESCE(max(position)+1,0),? FROM playlist_items WHERE playlist_id=?;
)SQL");
    insert.bind(1, playlistId);
    insert.bind(2, recordingId);
    insert.bind(3, playlistId);
    if(!execute(insert.get())) {
        setDatabaseError(QStringLiteral("Parça çalma listesine eklenemedi"));
        return false;
    }
    Statement touch(m_database.handle(), "UPDATE playlists SET updated_at=unixepoch() WHERE id=?;");
    touch.bind(1, playlistId);
    execute(touch.get());
    return true;
}

bool LibraryRepository::addManyToPlaylist(qint64 playlistId,
                                           const QVector<qint64> &recordingIds)
{
    m_lastError.clear();
    if(playlistId < 0 || recordingIds.isEmpty()) {
        m_lastError = QStringLiteral("Çalma listesine eklenecek parça seçilmedi.");
        return false;
    }
    if(!beginTransaction()) {
        return false;
    }

    Statement nextPosition(m_database.handle(),
                           "SELECT COALESCE(max(position)+1,0) FROM playlist_items WHERE playlist_id=?;");
    nextPosition.bind(1, playlistId);
    if(sqlite3_step(nextPosition.get()) != SQLITE_ROW) {
        setDatabaseError(QStringLiteral("Çalma listesi sırası okunamadı"));
        rollbackTransaction();
        return false;
    }
    int position = sqlite3_column_int(nextPosition.get(), 0);
    Statement insert(m_database.handle(),
                     "INSERT INTO playlist_items(playlist_id,position,recording_id) VALUES(?,?,?);");
    for(const qint64 recordingId : recordingIds) {
        if(recordingId < 0) {
            m_lastError = QStringLiteral("Seçili parça kimliği geçersiz.");
            rollbackTransaction();
            return false;
        }
        sqlite3_reset(insert.get());
        sqlite3_clear_bindings(insert.get());
        insert.bind(1, playlistId);
        insert.bind(2, position++);
        insert.bind(3, recordingId);
        if(!execute(insert.get())) {
            setDatabaseError(QStringLiteral("Seçili parçalar çalma listesine eklenemedi"));
            rollbackTransaction();
            return false;
        }
    }
    Statement touch(m_database.handle(),
                    "UPDATE playlists SET updated_at=unixepoch() WHERE id=?;");
    touch.bind(1, playlistId);
    if(!execute(touch.get()) || !commitTransaction()) {
        if(m_lastError.isEmpty()) {
            setDatabaseError(QStringLiteral("Çalma listesi güncellenemedi"));
        }
        rollbackTransaction();
        return false;
    }
    return true;
}

bool LibraryRepository::removeFromPlaylist(qint64 playlistId, int position)
{
    m_lastError.clear();
    if(position < 0) {
        m_lastError = QStringLiteral("Çalma listesi konumu geçersiz.");
        return false;
    }
    QVector<qint64> recordingIds;
    Statement read(m_database.handle(),
                   "SELECT recording_id FROM playlist_items WHERE playlist_id=? ORDER BY position;");
    read.bind(1, playlistId);
    while(sqlite3_step(read.get()) == SQLITE_ROW) {
        recordingIds.append(sqlite3_column_int64(read.get(), 0));
    }
    if(position >= recordingIds.size()) {
        m_lastError = QStringLiteral("Çalma listesi konumu bulunamadı.");
        return false;
    }
    recordingIds.removeAt(position);

    if(!beginTransaction()) {
        return false;
    }
    Statement remove(m_database.handle(), "DELETE FROM playlist_items WHERE playlist_id=?;");
    remove.bind(1, playlistId);
    if(!execute(remove.get())) {
        setDatabaseError(QStringLiteral("Çalma listesi öğeleri silinemedi"));
        rollbackTransaction();
        return false;
    }
    Statement insert(m_database.handle(),
                     "INSERT INTO playlist_items(playlist_id,position,recording_id) VALUES(?,?,?);");
    for(qsizetype index = 0; index < recordingIds.size(); ++index) {
        sqlite3_reset(insert.get());
        sqlite3_clear_bindings(insert.get());
        insert.bind(1, playlistId);
        insert.bind(2, static_cast<int>(index));
        insert.bind(3, recordingIds.at(index));
        if(!execute(insert.get())) {
            setDatabaseError(QStringLiteral("Çalma listesi sırası yeniden yazılamadı"));
            rollbackTransaction();
            return false;
        }
    }
    if(!commitTransaction()) {
        rollbackTransaction();
        return false;
    }
    return true;
}

QVector<LibraryTrackRecord> LibraryRepository::playlistTracks(qint64 playlistId)
{
    m_lastError.clear();
    const QByteArray sql = QByteArray(LibraryRowsCte) + R"SQL(
SELECT row.recording_id,row.media_file_id,row.library_root_id,row.path,row.title,row.artist,row.album,
       row.duration_us,row.artwork_url,row.favorite,row.play_count,row.last_played_at,row.genre,row.palette_json
FROM playlist_items item
JOIN library_rows row ON row.recording_id=item.recording_id
WHERE item.playlist_id=?
ORDER BY item.position;
)SQL";
    QVector<LibraryTrackRecord> result;
    Statement query(m_database.handle(), sql.constData());
    query.bind(1, playlistId);
    while(sqlite3_step(query.get()) == SQLITE_ROW) {
        result.append(trackRecord(query.get()));
    }
    return result;
}

QVector<int> LibraryRepository::playlistTrackPositions(qint64 playlistId)
{
    m_lastError.clear();
    const QByteArray sql = QByteArray(LibraryRowsCte) + R"SQL(
SELECT item.position
FROM playlist_items item
JOIN library_rows row ON row.recording_id=item.recording_id
WHERE item.playlist_id=?
ORDER BY item.position;
)SQL";
    QVector<int> result;
    Statement query(m_database.handle(), sql.constData());
    query.bind(1, playlistId);
    while(sqlite3_step(query.get()) == SQLITE_ROW) {
        result.append(sqlite3_column_int(query.get(), 0));
    }
    return result;
}

bool LibraryRepository::saveQueue(const QVector<Track> &tracks, int currentIndex,
                                  qint64 positionMs, double volume)
{
    m_lastError.clear();
    if(currentIndex < -1 || currentIndex >= tracks.size() || positionMs < 0
       || volume < 0.0 || volume > 1.0) {
        m_lastError = QStringLiteral("Kuyruk durumu geçersiz.");
        return false;
    }
    if(!beginTransaction()) {
        return false;
    }
    if(sqlite3_exec(m_database.handle(), "DELETE FROM queue_items;", nullptr, nullptr, nullptr) != SQLITE_OK) {
        setDatabaseError(QStringLiteral("Eski kuyruk temizlenemedi"));
        rollbackTransaction();
        return false;
    }
    Statement insert(m_database.handle(), R"SQL(
INSERT INTO queue_items(position,media_file_id,url,title,artist,album,duration_us,artwork_url,genre,palette_json)
VALUES(?,?,?,?,?,?,?,?,?,?);
)SQL");
    for(qsizetype index = 0; index < tracks.size(); ++index) {
        const Track &track = tracks.at(index);
        sqlite3_reset(insert.get());
        sqlite3_clear_bindings(insert.get());
        insert.bind(1, static_cast<int>(index));
        if(track.mediaFileId >= 0) {
            insert.bind(2, track.mediaFileId);
        } else {
            insert.bindNull(2);
        }
        insert.bind(3, track.url.toString(QUrl::FullyEncoded));
        insert.bind(4, track.title);
        insert.bind(5, track.artist);
        insert.bind(6, track.album);
        insert.bind(7, std::max<qint64>(0, track.durationUs));
        insert.bind(8, track.coverUrl.toString(QUrl::FullyEncoded));
        insert.bind(9, track.genre);
        insert.bind(10, serializedPalette(track.palette));
        if(!execute(insert.get())) {
            setDatabaseError(QStringLiteral("Kuyruk öğesi kaydedilemedi"));
            rollbackTransaction();
            return false;
        }
    }
    Statement state(m_database.handle(), R"SQL(
UPDATE playback_state SET current_index=?,position_ms=?,volume=?,updated_at=unixepoch()
WHERE singleton_id=1;
)SQL");
    state.bind(1, currentIndex);
    state.bind(2, positionMs);
    state.bind(3, volume);
    if(!execute(state.get()) || !commitTransaction()) {
        setDatabaseError(QStringLiteral("Oynatma durumu kaydedilemedi"));
        rollbackTransaction();
        return false;
    }
    return true;
}

SavedQueue LibraryRepository::loadQueue()
{
    m_lastError.clear();
    SavedQueue result;
    Statement state(m_database.handle(),
                    "SELECT current_index,position_ms,volume FROM playback_state WHERE singleton_id=1;");
    if(sqlite3_step(state.get()) == SQLITE_ROW) {
        result.currentIndex = sqlite3_column_int(state.get(), 0);
        result.positionMs = sqlite3_column_int64(state.get(), 1);
        result.volume = sqlite3_column_double(state.get(), 2);
    }

    Statement query(m_database.handle(), R"SQL(
SELECT COALESCE(media.recording_id,-1),COALESCE(item.media_file_id,-1),
       COALESCE(media.library_root_id,-1),item.url,item.title,item.artist,item.album,
       item.duration_us,item.artwork_url,
       favorite.recording_id IS NOT NULL,
       COALESCE(stats.play_count,0),COALESCE(stats.last_played_at,0),item.genre,item.palette_json
FROM queue_items item
LEFT JOIN media_files media ON media.id=item.media_file_id
LEFT JOIN favorites favorite ON favorite.recording_id=media.recording_id
LEFT JOIN recording_stats stats ON stats.recording_id=media.recording_id
ORDER BY item.position;
)SQL");
    while(sqlite3_step(query.get()) == SQLITE_ROW) {
        result.tracks.append(trackRecord(query.get(), true));
    }
    if(result.currentIndex >= result.tracks.size()) {
        result.currentIndex = result.tracks.isEmpty() ? -1 : 0;
        result.positionMs = 0;
    }
    return result;
}

bool LibraryRepository::beginTransaction()
{
    if(sqlite3_exec(m_database.handle(), "BEGIN IMMEDIATE;", nullptr, nullptr, nullptr) != SQLITE_OK) {
        setDatabaseError(QStringLiteral("Veritabanı işlemi başlatılamadı"));
        return false;
    }
    return true;
}

bool LibraryRepository::commitTransaction()
{
    if(sqlite3_exec(m_database.handle(), "COMMIT;", nullptr, nullptr, nullptr) != SQLITE_OK) {
        setDatabaseError(QStringLiteral("Veritabanı işlemi kaydedilemedi"));
        return false;
    }
    return true;
}

void LibraryRepository::rollbackTransaction()
{
    sqlite3_exec(m_database.handle(), "ROLLBACK;", nullptr, nullptr, nullptr);
}

void LibraryRepository::setDatabaseError(const QString &context)
{
    m_lastError = QStringLiteral("%1: %2")
                      .arg(context, QString::fromUtf8(sqlite3_errmsg(m_database.handle())));
}

} // namespace RoMusic
