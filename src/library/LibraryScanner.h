// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "library/LibraryRepository.h"

#include <QFileSystemWatcher>
#include <QFutureWatcher>
#include <QHash>
#include <QObject>
#include <QTimer>

#include <atomic>
#include <memory>

namespace RoMusic {

struct LibraryScanSummary
{
    int discoveredFiles = 0;
    int metadataReadFiles = 0;
    int unchangedFiles = 0;
    int watchedDirectories = 0;
    bool cancelled = false;
    QString error;
    QStringList directories;
};

class LibraryScanner final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool scanning READ scanning NOTIFY scanningChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)
    Q_PROPERTY(int discoveredFiles READ discoveredFiles NOTIFY scanFinished)
    Q_PROPERTY(int metadataReadFiles READ metadataReadFiles NOTIFY scanFinished)

public:
    explicit LibraryScanner(QString databasePath, QObject *parent = nullptr);
    ~LibraryScanner() override;

    bool scanning() const;
    QString lastError() const;
    int discoveredFiles() const;
    int metadataReadFiles() const;

    void setConfiguration(QVector<LibraryRootRecord> roots,
                          QHash<qint64, QStringList> exclusionsByRoot);

    Q_INVOKABLE void start();
    Q_INVOKABLE void cancel();

signals:
    void scanningChanged();
    void lastErrorChanged();
    void scanFinished(const RoMusic::LibraryScanSummary &summary);
    void libraryChanged();

private:
    static LibraryScanSummary scan(const QString &databasePath,
                                   const QVector<LibraryRootRecord> &roots,
                                   const QHash<qint64, QStringList> &exclusionsByRoot,
                                   const std::shared_ptr<std::atomic_bool> &cancelRequested);
    void scheduleRescan();
    void applyWatchDirectories(const QStringList &directories);

    QString m_databasePath;
    QVector<LibraryRootRecord> m_roots;
    QHash<qint64, QStringList> m_exclusionsByRoot;
    QFileSystemWatcher m_fileWatcher;
    QFutureWatcher<LibraryScanSummary> m_scanWatcher;
    QTimer m_debounceTimer;
    QTimer m_periodicTimer;
    std::shared_ptr<std::atomic_bool> m_cancelRequested;
    LibraryScanSummary m_lastSummary;
    QString m_lastError;
    bool m_rescanPending = false;
};

} // namespace RoMusic

Q_DECLARE_METATYPE(RoMusic::LibraryScanSummary)
