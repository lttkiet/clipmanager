#pragma once

#include "../db/Item.h"
#include <QAbstractListModel>
#include <QString>
#include <QVector>

class HistoryModel : public QAbstractListModel
{
    Q_OBJECT
public:
    enum Role { ItemRole = Qt::UserRole + 1 };

    explicit HistoryModel(QObject *parent = nullptr);

    void setItems(const QVector<Item> &items);
    void setFilter(const QString &filter);
    void setPinnedOnly(bool pinnedOnly);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    Item itemAt(int row) const;
    int rowOfId(qint64 id) const;

private:
    void rebuildVisible();

    QVector<Item> m_all;
    QVector<Item> m_visible;
    QString m_filter;
    bool m_pinnedOnly = false;
};