// SPDX-License-Identifier: GPL-3.0-or-later
#include "LibraryModel.h"

namespace RoMusic {

LibraryModel::LibraryModel(LibraryRepository *repository, QObject *parent)
    : QAbstractListModel(parent)
    , m_repository(repository)
{
}

int LibraryModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_records.size();
}

QVariant LibraryModel::data(const QModelIndex &index, int role) const
{
    if(!index.isValid() || index.row() < 0 || index.row() >= m_records.size()) {
        return {};
    }
    const LibraryTrackRecord &record = m_records.at(index.row());
    switch(role) {
    case RecordingIdRole:
        return record.recordingId;
    case MediaFileIdRole:
        return record.mediaFileId;
    case UrlRole:
        return record.track.url;
    case TitleRole:
        return record.track.title;
    case ArtistRole:
        return record.track.artist;
    case AlbumRole:
        return record.track.album;
    case GenreRole:
        return record.track.genre;
    case DurationRole:
        return record.track.durationUs / 1000;
    case CoverUrlRole:
        return record.track.coverUrl;
    case FavoriteRole:
        return record.favorite;
    case PlayCountRole:
        return record.playCount;
    case LastPlayedAtRole:
        return record.lastPlayedAt;
    default:
        return {};
    }
}

QHash<int, QByteArray> LibraryModel::roleNames() const
{
    return {
        {RecordingIdRole, "recordingId"},
        {MediaFileIdRole, "mediaFileId"},
        {UrlRole, "trackUrl"},
        {TitleRole, "title"},
        {ArtistRole, "artist"},
        {AlbumRole, "album"},
        {GenreRole, "genre"},
        {DurationRole, "durationMs"},
        {CoverUrlRole, "coverUrl"},
        {FavoriteRole, "favorite"},
        {PlayCountRole, "playCount"},
        {LastPlayedAtRole, "lastPlayedAt"},
    };
}

int LibraryModel::count() const
{
    return m_records.size();
}

QString LibraryModel::search() const
{
    return m_search;
}

void LibraryModel::setSearch(const QString &search)
{
    if(m_search == search) {
        return;
    }
    m_search = search;
    emit searchChanged();
    refresh();
}

bool LibraryModel::favoritesOnly() const
{
    return m_favoritesOnly;
}

void LibraryModel::setFavoritesOnly(bool favoritesOnly)
{
    if(m_favoritesOnly == favoritesOnly) {
        return;
    }
    m_favoritesOnly = favoritesOnly;
    emit favoritesOnlyChanged();
    refresh();
}

QString LibraryModel::sortMode() const
{
    return m_sortMode;
}

void LibraryModel::setSortMode(const QString &sortMode)
{
    const QString normalized = sortMode == QStringLiteral("recent") || sortMode == QStringLiteral("mostPlayed")
        ? sortMode : QStringLiteral("title");
    if(m_sortMode == normalized) {
        return;
    }
    m_sortMode = normalized;
    emit sortModeChanged();
    refresh();
}

const LibraryTrackRecord *LibraryModel::recordAt(int row) const
{
    return row >= 0 && row < m_records.size() ? &m_records.at(row) : nullptr;
}

const QVector<LibraryTrackRecord> &LibraryModel::records() const
{
    return m_records;
}

void LibraryModel::refresh()
{
    if(!m_repository) {
        return;
    }
    QVector<LibraryTrackRecord> records = m_repository->tracks(m_search, m_favoritesOnly, 0, m_sortMode);
    if(!m_repository->lastError().isEmpty()) {
        emit errorOccurred(m_repository->lastError());
        return;
    }
    const int previousCount = m_records.size();
    beginResetModel();
    m_records = std::move(records);
    endResetModel();
    if(previousCount != m_records.size()) {
        emit countChanged();
    }
}

bool LibraryModel::toggleFavorite(int row)
{
    if(!m_repository || row < 0 || row >= m_records.size()) {
        return false;
    }
    const LibraryTrackRecord record = m_records.at(row);
    if(!m_repository->setFavorite(record.recordingId, !record.favorite)) {
        emit errorOccurred(m_repository->lastError());
        return false;
    }
    refresh();
    return true;
}

} // namespace RoMusic
