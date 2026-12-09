#include "HistoryModel.h"

HistoryModel::HistoryModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

void HistoryModel::setItems(const QVector<Item> &items)
{
    beginResetModel();
    m_all = items;
    rebuildVisible();
    endResetModel();
}

void HistoryModel::setFilter(const QString &filter)
{
    m_filter = filter.trimmed();
    beginResetModel();
    rebuildVisible();
    endResetModel();
}

void HistoryModel::setPinnedOnly(bool pinnedOnly)
{
    beginResetModel();
    m_pinnedOnly = pinnedOnly;
    rebuildVisible();
    endResetModel();
}

int HistoryModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_visible.size();
}

QVariant HistoryModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_visible.size())
        return {};
    const Item &item = m_visible.at(index.row());
    if (role == Qt::DisplayRole || role == Qt::AccessibleTextRole)
        return (item.pinned ? QStringLiteral("Pinned: ") : QString()) + item.text;
    if (role == Qt::ToolTipRole)
        return item.text.left(1000) + QStringLiteral("\n\nCtrl+C: Copy  ·  Ctrl+P: Pin/unpin  ·  Delete: Delete");
    if (role == Qt::AccessibleDescriptionRole)
        return item.kindToString() + QStringLiteral(". Use Ctrl+P to pin or unpin, Delete to remove.");
    if (role == ItemRole)
        return QVariant::fromValue(m_visible.at(index.row()));
    return {};
}

QHash<int, QByteArray> HistoryModel::roleNames() const
{
    QHash<int, QByteArray> names;
    names.insert(ItemRole, QByteArrayLiteral("item"));
    return names;
}

Item HistoryModel::itemAt(int row) const
{
    if (row < 0 || row >= m_visible.size())
        return Item{};
    return m_visible.at(row);
}

int HistoryModel::rowOfId(qint64 id) const
{
    for (int i = 0; i < m_visible.size(); ++i) {
        if (m_visible.at(i).id == id)
            return i;
    }
    return -1;
}

void HistoryModel::rebuildVisible()
{
    if (m_filter.isEmpty() && !m_pinnedOnly) {
        m_visible = m_all;
        return;
    }
    const QString needle = m_filter.toCaseFolded();
    m_visible.clear();
    for (const Item &item : m_all) {
        if (m_pinnedOnly && !item.pinned)
            continue;
        QString haystack = item.text;
        if (!item.format.isEmpty())
            haystack += QLatin1Char(' ') + item.format;
        haystack += QLatin1Char(' ') + item.kindToString();
        if (!item.files.isEmpty())
            haystack += QLatin1Char('\n') + item.files.join(QLatin1Char('\n'));
        if (haystack.toCaseFolded().contains(needle))
            m_visible.append(item);
    }
}