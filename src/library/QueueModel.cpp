// SPDX-License-Identifier: GPL-3.0-or-later
#include "QueueModel.h"

#include <algorithm>
#include <random>
#include <utility>

namespace RoMusic {

QueueModel::QueueModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

int QueueModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_tracks.size();
}

QVariant QueueModel::data(const QModelIndex &index, int role) const
{
    if(!index.isValid() || index.row() < 0 || index.row() >= m_tracks.size()) {
        return {};
    }

    const auto &track = m_tracks.at(index.row());
    switch(role) {
    case IdRole:
        return track.id;
    case UrlRole:
        return track.url;
    case TitleRole:
        return track.title;
    case ArtistRole:
        return track.artist;
    case AlbumRole:
        return track.album;
    case DurationRole:
        return track.durationUs / 1000;
    case CoverUrlRole:
        return track.coverUrl;
    case IsCurrentRole:
        return index.row() == m_currentIndex;
    default:
        return {};
    }
}

QHash<int, QByteArray> QueueModel::roleNames() const
{
    return {
        {IdRole, "trackId"},
        {UrlRole, "trackUrl"},
        {TitleRole, "title"},
        {ArtistRole, "artist"},
        {AlbumRole, "album"},
        {DurationRole, "durationMs"},
        {CoverUrlRole, "coverUrl"},
        {IsCurrentRole, "isCurrent"},
    };
}

int QueueModel::count() const
{
    return m_tracks.size();
}

int QueueModel::currentIndex() const
{
    return m_currentIndex;
}

void QueueModel::setCurrentIndex(int index)
{
    if(index < -1 || index >= m_tracks.size() || index == m_currentIndex) {
        return;
    }

    const int previous = m_currentIndex;
    m_currentIndex = index;
    if(previous >= 0) {
        emit dataChanged(this->index(previous), this->index(previous), {IsCurrentRole});
    }
    if(m_currentIndex >= 0) {
        emit dataChanged(this->index(m_currentIndex), this->index(m_currentIndex), {IsCurrentRole});
    }
    emit currentIndexChanged();
}

void QueueModel::appendTracks(QVector<Track> tracks)
{
    if(tracks.isEmpty()) {
        return;
    }
    const int first = m_tracks.size();
    const int last = first + tracks.size() - 1;
    beginInsertRows({}, first, last);
    for(auto &track : tracks) {
        m_tracks.append(std::move(track));
    }
    endInsertRows();
    emit countChanged();
}

bool QueueModel::removeTrack(int index)
{
    if(index < 0 || index >= m_tracks.size()) {
        return false;
    }
    const int previousCurrent = m_currentIndex;
    beginRemoveRows({}, index, index);
    m_tracks.removeAt(index);
    if(m_tracks.isEmpty()) {
        m_currentIndex = -1;
    } else if(index < previousCurrent) {
        m_currentIndex = previousCurrent - 1;
    } else if(index == previousCurrent) {
        m_currentIndex = std::min(previousCurrent, static_cast<int>(m_tracks.size()) - 1);
    }
    endRemoveRows();
    emit countChanged();
    if(m_currentIndex != previousCurrent || index == previousCurrent) {
        emit currentIndexChanged();
        if(m_currentIndex >= 0) {
            emit dataChanged(this->index(m_currentIndex), this->index(m_currentIndex), {IsCurrentRole});
        }
    }
    return true;
}

bool QueueModel::moveTrack(int from, int to)
{
    if(from < 0 || from >= m_tracks.size() || to < 0 || to >= m_tracks.size() || from == to) {
        return false;
    }
    const int previousCurrent = m_currentIndex;
    const int destination = to > from ? to + 1 : to;
    if(!beginMoveRows({}, from, from, {}, destination)) {
        return false;
    }
    m_tracks.move(from, to);
    if(previousCurrent == from) {
        m_currentIndex = to;
    } else if(from < previousCurrent && previousCurrent <= to) {
        --m_currentIndex;
    } else if(to <= previousCurrent && previousCurrent < from) {
        ++m_currentIndex;
    }
    endMoveRows();
    if(m_currentIndex != previousCurrent) {
        emit currentIndexChanged();
    }
    emit dataChanged(index(std::min(from, to)), index(std::max(from, to)), {IsCurrentRole});
    emit orderChanged();
    return true;
}

bool QueueModel::shuffleAfterCurrent(quint32 seed)
{
    const int first = std::max(0, m_currentIndex + 1);
    if(m_tracks.size() - first < 2) {
        return false;
    }

    beginResetModel();
    std::mt19937 generator(seed);
    std::shuffle(m_tracks.begin() + first, m_tracks.end(), generator);
    endResetModel();
    emit orderChanged();
    return true;
}

bool QueueModel::clearAfterCurrent()
{
    if(m_currentIndex < 0) {
        if(m_tracks.isEmpty()) {
            return false;
        }
        clear();
        return true;
    }

    const int first = m_currentIndex + 1;
    if(first >= m_tracks.size()) {
        return false;
    }
    const int last = m_tracks.size() - 1;
    beginRemoveRows({}, first, last);
    m_tracks.erase(m_tracks.begin() + first, m_tracks.end());
    endRemoveRows();
    emit countChanged();
    return true;
}

void QueueModel::clear()
{
    if(m_tracks.isEmpty()) {
        return;
    }
    beginResetModel();
    m_tracks.clear();
    m_currentIndex = -1;
    endResetModel();
    emit countChanged();
    emit currentIndexChanged();
}

const Track *QueueModel::trackAt(int index) const
{
    return index >= 0 && index < m_tracks.size() ? &m_tracks.at(index) : nullptr;
}

const QVector<Track> &QueueModel::tracks() const
{
    return m_tracks;
}

} // namespace RoMusic
