// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "Track.h"

#include <QAbstractListModel>
#include <QVector>

namespace RoMusic {

class QueueModel final : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(int currentIndex READ currentIndex WRITE setCurrentIndex NOTIFY currentIndexChanged)

public:
    enum Role {
        IdRole = Qt::UserRole + 1,
        UrlRole,
        TitleRole,
        ArtistRole,
        AlbumRole,
        DurationRole,
        CoverUrlRole,
        IsCurrentRole,
    };
    Q_ENUM(Role)

    explicit QueueModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const;
    int currentIndex() const;
    void setCurrentIndex(int index);

    void appendTracks(QVector<Track> tracks);
    bool removeTrack(int index);
    bool moveTrack(int from, int to);
    bool shuffleAfterCurrent(quint32 seed);
    bool clearAfterCurrent();
    void clear();
    const Track *trackAt(int index) const;
    const QVector<Track> &tracks() const;

signals:
    void countChanged();
    void currentIndexChanged();
    void orderChanged();

private:
    QVector<Track> m_tracks;
    int m_currentIndex = -1;
};

} // namespace RoMusic
