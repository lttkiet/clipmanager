#pragma once

#include "../db/Item.h"
#include "HistoryModel.h"
#include <QWidget>

class QLineEdit;
class QListView;
class QMenu;
class Database;
class QLabel;
class QToolButton;
class QStackedWidget;
class QPushButton;
class HistoryDelegate;

class HistoryWindow : public QWidget
{
    Q_OBJECT
public:
    explicit HistoryWindow(Database *db, int maxItems, QWidget *parent = nullptr);

    Database *db() const { return m_db; }
    void reload();
    void showNearCursor();
    void toggle();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void focusOutEvent(QFocusEvent *event) override;

private slots:
    void onSearchChanged(const QString &text);
    void onActivated(const QModelIndex &index);
    void onPinToggled(qint64 id);
    void onDeleteRequested(qint64 id);

private:
    void buildUi();
    void copyItem(const Item &item) const;
    void pasteItem(const Item &item);
    void activateSelectedItem();
    void updateListState();
    void clearUnpinnedHistory();
    Item selectedItem() const;

    Database *m_db;
    HistoryModel *m_model = nullptr;
    HistoryDelegate *m_delegate = nullptr;
    QListView *m_list = nullptr;
    QLineEdit *m_search = nullptr;
    QLabel *m_count = nullptr;
    QLabel *m_emptyTitle = nullptr;
    QLabel *m_emptyDescription = nullptr;
    QLabel *m_keyboardHint = nullptr;
    QToolButton *m_pinnedOnly = nullptr;
    QStackedWidget *m_content = nullptr;
    QWidget *m_empty = nullptr;
    QPushButton *m_resetSearch = nullptr;
};
