// SPDX-License-Identifier: GPL-3.0-or-later
#include "LibraryScanner.h"

#include "library/LibraryDatabase.h"
#include "metadata/MetadataReader.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QtConcurrentRun>

#include <utility>

namespace RoMusic {
namespace {

bool supportedAudioFile(const QFileInfo &file)
{
    static const QStringList extensions = {
        QStringLiteral("mp3"), QStringLiteral("flac"), QStringLiteral("wav"),
        QStringLiteral("ogg"), QStringLiteral("opus"), QStringLiteral("m4a"),
        QStringLiteral("aac"), QStringLiteral("alac"), QStringLiteral("aiff"),
        QStringLiteral("aif"), QStringLiteral("wv"), QStringLiteral("ape"),
    };
    return file.isFile() && extensions.contains(file.suffix().toLower());
}

bool excludedPath(const QString &path, const QStringList &exclusions)
{
    for(const QString &excluded : exclusions) {
        if(path == excluded || path.startsWith(excluded + QLatin1Char('/'))) {
            return true;
        }
    }
    return false;
}

} // namespace

LibraryScanner::LibraryScanner(QString databasePath, QObject *parent)
    : QObject(parent)
    , m_databasePath(std::move(databasePath))
    , m_cancelRequested(std::make_shared<std::atomic_bool>(false))
{
    m_debounceTimer.setSingleShot(true);
    m_debounceTimer.setInterval(750);
    m_periodicTimer.setInterval(60'000);

    connect(&m_fileWatcher, &QFileSystemWatcher::directoryChanged,
            this, &LibraryScanner::scheduleRescan);
    connect(&m_debounceTimer, &QTimer::timeout, this, &LibraryScanner::start);
    connect(&m_periodicTimer, &QTimer::timeout, this, &LibraryScanner::start);
    connect(&m_scanWatcher, &QFutureWatcher<LibraryScanSummary>::finished, this, [this] {
        m_lastSummary = m_scanWatcher.result();
        const QString previousError = m_lastError;
        m_lastError = m_lastSummary.error;
        if(previousError != m_lastError) {
            emit lastErrorChanged();
        }
        if(m_lastError.isEmpty() && !m_lastSummary.cancelled) {
            applyWatchDirectories(m_lastSummary.directories);
            emit libraryChanged();
        }
        emit scanningChanged();
        emit scanFinished(m_lastSummary);
        if(m_rescanPending && !m_lastSummary.cancelled) {
            m_rescanPending = false;
            start();
        }
    });
}

LibraryScanner::~LibraryScanner()
{
    cancel();
    m_scanWatcher.waitForFinished();
}

bool LibraryScanner::scanning() const
{
    return m_scanWatcher.isRunning();
}

QString LibraryScanner::lastError() const
{
    return m_lastError;
}

int LibraryScanner::discoveredFiles() const
{
    return m_lastSummary.discoveredFiles;
}

int LibraryScanner::metadataReadFiles() const
{
    return m_lastSummary.metadataReadFiles;
}

void LibraryScanner::setConfiguration(QVector<LibraryRootRecord> roots,
                                      QHash<qint64, QStringList> exclusionsByRoot)
{
    m_roots = std::move(roots);
    m_exclusionsByRoot = std::move(exclusionsByRoot);
    if(!m_roots.isEmpty()) {
        m_periodicTimer.start();
    } else {
        m_periodicTimer.stop();
        applyWatchDirectories({});
    }
}

void LibraryScanner::start()
{
    if(scanning()) {
        m_rescanPending = true;
        return;
    }
    m_cancelRequested = std::make_shared<std::atomic_bool>(false);
    const QString databasePath = m_databasePath;
    const QVector<LibraryRootRecord> roots = m_roots;
    const QHash<qint64, QStringList> exclusionsByRoot = m_exclusionsByRoot;
    const auto cancelRequested = m_cancelRequested;
    emit scanningChanged();
    m_scanWatcher.setFuture(QtConcurrent::run(
        [databasePath, roots, exclusionsByRoot, cancelRequested] {
            return scan(databasePath, roots, exclusionsByRoot, cancelRequested);
        }));
}

void LibraryScanner::cancel()
{
    if(m_cancelRequested) {
        m_cancelRequested->store(true);
    }
    m_rescanPending = false;
}

LibraryScanSummary LibraryScanner::scan(const QString &databasePath,
                                        const QVector<LibraryRootRecord> &roots,
                                        const QHash<qint64, QStringList> &exclusionsByRoot,
                                        const std::shared_ptr<std::atomic_bool> &cancelRequested)
{
    LibraryScanSummary summary;
    LibraryDatabase database(databasePath);
    if(!database.open()) {
        summary.error = database.lastError();
        return summary;
    }
    LibraryRepository repository(database);

    for(const LibraryRootRecord &root : roots) {
        if(!root.enabled || cancelRequested->load()) {
            continue;
        }
        if(!QFileInfo(root.path).isDir()) {
            summary.error = QStringLiteral("Kütüphane klasörü bulunamadı: %1").arg(root.path);
            return summary;
        }

        const qint64 generation = repository.beginScan(root.id);
        if(generation < 0) {
            summary.error = repository.lastError();
            return summary;
        }
        const QStringList exclusions = exclusionsByRoot.value(root.id);
        QStringList pendingDirectories{root.path};
        while(!pendingDirectories.isEmpty() && !cancelRequested->load()) {
            const QString directoryPath = pendingDirectories.takeLast();
            if(excludedPath(directoryPath, exclusions)) {
                continue;
            }
            summary.directories.append(directoryPath);
            const QFileInfoList entries = QDir(directoryPath).entryInfoList(
                QDir::Dirs | QDir::Files | QDir::NoDotAndDotDot | QDir::Readable | QDir::NoSymLinks,
                QDir::DirsFirst | QDir::Name | QDir::IgnoreCase);
            for(const QFileInfo &entry : entries) {
                const QString path = entry.canonicalFilePath().isEmpty()
                    ? entry.absoluteFilePath() : entry.canonicalFilePath();
                if(excludedPath(path, exclusions)) {
                    continue;
                }
                if(entry.isDir()) {
                    pendingDirectories.append(path);
                    continue;
                }
                if(!supportedAudioFile(entry)) {
                    continue;
                }
                ++summary.discoveredFiles;
                const qint64 modifiedMs = entry.lastModified().toMSecsSinceEpoch();
                if(repository.fileNeedsScan(root.id, path, entry.size(), modifiedMs)) {
                    const Track track = MetadataReader::read(QUrl::fromLocalFile(path));
                    if(repository.upsertScannedTrack(root.id, track, entry.size(), modifiedMs, generation) < 0) {
                        summary.error = repository.lastError();
                        return summary;
                    }
                    ++summary.metadataReadFiles;
                } else {
                    if(!repository.markFileSeen(root.id, path, generation)) {
                        summary.error = repository.lastError();
                        return summary;
                    }
                    ++summary.unchangedFiles;
                }
            }
        }
        if(cancelRequested->load()) {
            summary.cancelled = true;
            return summary;
        }
        if(!repository.finishScan(root.id, generation)) {
            summary.error = repository.lastError();
            return summary;
        }
    }
    summary.directories.removeDuplicates();
    summary.watchedDirectories = summary.directories.size();
    return summary;
}

void LibraryScanner::scheduleRescan()
{
    m_debounceTimer.start();
}

void LibraryScanner::applyWatchDirectories(const QStringList &directories)
{
    const QStringList current = m_fileWatcher.directories();
    if(!current.isEmpty()) {
        m_fileWatcher.removePaths(current);
    }
    if(!directories.isEmpty()) {
        m_fileWatcher.addPaths(directories);
    }
}

} // namespace RoMusic
