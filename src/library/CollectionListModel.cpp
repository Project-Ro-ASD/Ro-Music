// SPDX-License-Identifier: GPL-3.0-or-later
#include "CollectionListModel.h"

namespace RoMusic {

CollectionListModel::CollectionListModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

int CollectionListModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_entries.size();
}

QVariant CollectionListModel::data(const QModelIndex &index, int role) const
{
    if(!index.isValid() || index.row() < 0 || index.row() >= m_entries.size()) {
        return {};
    }
    const Entry &entry = m_entries.at(index.row());
    switch(role) {
    case NameRole:
        return entry.name;
    case TrackCountRole:
        return entry.trackCount;
    default:
        return {};
    }
}

QHash<int, QByteArray> CollectionListModel::roleNames() const
{
    return {
        {NameRole, "name"},
        {TrackCountRole, "trackCount"},
    };
}

int CollectionListModel::count() const
{
    return m_entries.size();
}

QVariantMap CollectionListModel::get(int row) const
{
    if(row < 0 || row >= m_entries.size()) {
        return {};
    }
    const Entry &entry = m_entries.at(row);
    return {
        {QStringLiteral("name"), entry.name},
        {QStringLiteral("trackCount"), entry.trackCount},
    };
}

void CollectionListModel::replace(const QMap<QString, int> &values)
{
    QVector<Entry> entries;
    entries.reserve(values.size());
    for(auto iterator = values.cbegin(); iterator != values.cend(); ++iterator) {
        entries.append({iterator.key(), iterator.value()});
    }

    const int previousCount = m_entries.size();
    beginResetModel();
    m_entries = std::move(entries);
    endResetModel();
    if(previousCount != m_entries.size()) {
        emit countChanged();
    }
}

} // namespace RoMusic
