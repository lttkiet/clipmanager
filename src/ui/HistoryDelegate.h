#pragma once

#include "../db/Item.h"
#include <QStyledItemDelegate>

class HistoryDelegate : public QStyledItemDelegate
{
    Q_OBJECT
public:
    explicit HistoryDelegate(const QString &imagesDir, QObject *parent = nullptr);

    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override;
    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override;
    bool editorEvent(QEvent *event, QAbstractItemModel *model, const QStyleOptionViewItem &option,
                     const QModelIndex &index) override;

    bool helpEvent(QHelpEvent *event, QAbstractItemView *view, const QStyleOptionViewItem &option,
                   const QModelIndex &index) override;

    static constexpr int kRowHeight = 68;
    static constexpr int kIconLane = 54;

signals:
    void pinToggled(qint64 itemId);
    void deleteRequested(qint64 itemId);

private:
    QString m_imagesDir;
};