// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QAbstractListModel>
#include <QMap>
#include <QVariantMap>

namespace RoMusic {

class CollectionListModel final : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)

public:
    enum Role {
        NameRole = Qt::UserRole + 1,
        TrackCountRole,
    };
    Q_ENUM(Role)

    explicit CollectionListModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const;
    Q_INVOKABLE QVariantMap get(int row) const;
    void replace(const QMap<QString, int> &values);

signals:
    void countChanged();

private:
    struct Entry {
        QString name;
        int trackCount = 0;
    };

    QVector<Entry> m_entries;
};

} // namespace RoMusic
