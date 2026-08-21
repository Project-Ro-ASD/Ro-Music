// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "library/LibraryRepository.h"

#include <QAbstractListModel>

namespace RoMusic {

class LibraryModel final : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(QString search READ search WRITE setSearch NOTIFY searchChanged)
    Q_PROPERTY(bool favoritesOnly READ favoritesOnly WRITE setFavoritesOnly NOTIFY favoritesOnlyChanged)
    Q_PROPERTY(QString sortMode READ sortMode WRITE setSortMode NOTIFY sortModeChanged)

public:
    enum Role {
        RecordingIdRole = Qt::UserRole + 1,
        MediaFileIdRole,
        UrlRole,
        TitleRole,
        ArtistRole,
        AlbumRole,
        GenreRole,
        DurationRole,
        CoverUrlRole,
        FavoriteRole,
        PlayCountRole,
        LastPlayedAtRole,
    };
    Q_ENUM(Role)

    explicit LibraryModel(LibraryRepository *repository, QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const;
    QString search() const;
    void setSearch(const QString &search);
    bool favoritesOnly() const;
    void setFavoritesOnly(bool favoritesOnly);
    QString sortMode() const;
    void setSortMode(const QString &sortMode);

    const LibraryTrackRecord *recordAt(int row) const;
    const QVector<LibraryTrackRecord> &records() const;

    Q_INVOKABLE void refresh();
    Q_INVOKABLE bool toggleFavorite(int row);

signals:
    void countChanged();
    void searchChanged();
    void favoritesOnlyChanged();
    void sortModeChanged();
    void errorOccurred(const QString &message);

private:
    LibraryRepository *m_repository = nullptr;
    QVector<LibraryTrackRecord> m_records;
    QString m_search;
    bool m_favoritesOnly = false;
    QString m_sortMode = QStringLiteral("title");
};

} // namespace RoMusic
