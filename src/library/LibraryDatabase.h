// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>

struct sqlite3;

namespace RoMusic {

class LibraryRepository;

class LibraryDatabase final
{
public:
    static constexpr int LatestSchemaVersion = 3;

    explicit LibraryDatabase(QString databasePath = defaultDatabasePath());
    ~LibraryDatabase();

    LibraryDatabase(const LibraryDatabase &) = delete;
    LibraryDatabase &operator=(const LibraryDatabase &) = delete;

    static QString defaultDatabasePath();

    bool open();
    void close();

    bool isOpen() const;
    QString databasePath() const;
    QString lastError() const;
    int schemaVersion() const;
    QString journalMode() const;
    bool foreignKeysEnabled() const;

private:
    friend class LibraryRepository;

    bool configureConnection();
    bool applyMigrations();
    bool applyMigration(int targetVersion, const char *sql);
    bool validateSchema();
    bool execute(const char *sql);
    int scalarInt(const char *sql, int fallback = -1) const;
    QString scalarText(const char *sql) const;
    void setSqliteError(const QString &context);
    sqlite3 *handle() const;

    QString m_databasePath;
    QString m_lastError;
    sqlite3 *m_database = nullptr;
};

} // namespace RoMusic
