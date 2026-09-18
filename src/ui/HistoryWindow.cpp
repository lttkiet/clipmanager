#include "HistoryWindow.h"
#include "HistoryDelegate.h"
#include "../db/Database.h"
#include "../util/KeySender.h"

#include <QAction>
#include <QClipboard>
#include <QDir>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QLineEdit>
#include <QListView>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QScreen>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

HistoryWindow::HistoryWindow(Database *db, int maxItems, QWidget *parent)
    : QWidget(parent, Qt::Popup | Qt::FramelessWindowHint)
    , m_db(db)
{
    Q_UNUSED(maxItems);
    setAttribute(Qt::WA_ShowWithoutActivating, false);
    setMinimumWidth(420);
    buildUi();
}

void HistoryWindow::buildUi()
{
    QVBoxLayout *root = new QVBoxLayout(this);
    root->setContentsMargins(6, 6, 6, 6);
    root->setSpacing(4);

    m_search = new QLineEdit(this);
    m_search->setPlaceholderText(QStringLiteral("Search history\u2026"));
    m_search->setClearButtonEnabled(true);
    m_search->installEventFilter(this);
    root->addWidget(m_search);

    m_model = new HistoryModel(this);
    m_delegate = new HistoryDelegate(m_db->imagesDir(), this);
    m_list = new QListView(this);
    m_list->setModel(m_model);
    m_list->setItemDelegate(m_delegate);
    m_list->setSelectionMode(QAbstractItemView::SingleSelection);
    m_list->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_list->setUniformItemSizes(true);
    m_list->setTextElideMode(Qt::ElideMiddle);
    m_list->installEventFilter(this);
    root->addWidget(m_list, 1);

    connect(m_search, &QLineEdit::textChanged, this, &HistoryWindow::onSearchChanged);
    connect(m_list, &QListView::clicked, this, &HistoryWindow::onActivated);
    connect(m_list, &QListView::doubleClicked, this, &HistoryWindow::onDoubleClicked);
    connect(m_delegate, &HistoryDelegate::pinToggled, this, &HistoryWindow::onPinToggled);
    connect(m_delegate, &HistoryDelegate::deleteRequested, this, &HistoryWindow::onDeleteRequested);

    m_list->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_list, &QWidget::customContextMenuRequested, this, [this](const QPoint &pos) {
        const QModelIndex idx = m_list->indexAt(pos);
        if (!idx.isValid())
            return;
        const Item item = m_model->itemAt(idx.row());
        QMenu menu(this);
        QAction *copy = menu.addAction(QStringLiteral("Copy"));
        QAction *paste = menu.addAction(QStringLiteral("Copy and Paste (Ctrl+V)"));
        menu.addSeparator();
        QAction *pin = menu.addAction(item.pinned ? QStringLiteral("Unpin") : QStringLiteral("Pin"));
        QAction *del = menu.addAction(QStringLiteral("Delete"));
        QAction *clear = menu.addAction(QStringLiteral("Clear unpinned history"));
        QAction *chosen = menu.exec(m_list->viewport()->mapToGlobal(pos));
        if (!chosen)
            return;
        if (chosen == copy) {
            copyItem(item);
            hide();
        } else if (chosen == paste) {
            pasteItem(item);
        } else if (chosen == pin) {
            m_db->updatePinned(item.id, !item.pinned);
            reload();
        } else if (chosen == del) {
            m_db->remove(item.id);
            reload();
        } else if (chosen == clear) {
            m_db->clearHistory();
            reload();
        }
    });
}

void HistoryWindow::reload()
{
    m_model->setItems(m_db->list());
    if (m_model->rowCount() == 0) {
        m_search->setFocus();
    }
}

void HistoryWindow::showNearCursor()
{
    reload();
    show();

    const QPoint cursor = QCursor::pos();
    const QScreen *screen = QGuiApplication::screenAt(cursor);
    if (!screen)
        screen = QGuiApplication::primaryScreen();
    const QRect screenRect = screen ? screen->availableGeometry() : QRect(0, 0, 800, 600);
    const QSize hint = sizeHint().expandedTo(size());
    int x = cursor.x() - hint.width() / 2;
    int y = cursor.y() - hint.height() / 2;
    x = qBound(screenRect.left() + 8, x, screenRect.right() - hint.width() - 8);
    y = qBound(screenRect.top() + 8, y, screenRect.bottom() - hint.height() - 8);
    move(x, y);

    adjustSize();
    const int h = qMin(hint.height(), 460);
    resize(hint.width(), h);

    m_search->clear();
    m_search->setFocus();
    if (m_model->rowCount() > 0)
        m_list->setCurrentIndex(m_model->index(0, 0));
}

void HistoryWindow::toggle()
{
    if (isVisible()) {
        hide();
        return;
    }
    showNearCursor();
}

bool HistoryWindow::eventFilter(QObject *watched, QEvent *event)
{
    if ((watched == m_search || watched == m_list) && event->type() == QEvent::KeyPress) {
        auto *keyEvent = static_cast<QKeyEvent *>(event);
        const int key = keyEvent->key();

        if (key == Qt::Key_Escape) {
            hide();
            return true;
        }

        if (key == Qt::Key_Up || key == Qt::Key_Down) {
            const int count = m_model->rowCount();
            if (count == 0)
                return true;

            int row = m_list->currentIndex().isValid() ? m_list->currentIndex().row() : 0;
            row += key == Qt::Key_Up ? -1 : 1;
            row = qBound(0, row, count - 1);
            const QModelIndex index = m_model->index(row, 0);
            m_list->setCurrentIndex(index);
            m_list->scrollTo(index);
            return true;
        }

        if (key == Qt::Key_Return || key == Qt::Key_Enter) {
            const Item item = selectedItem();
            if (item.id > 0)
                pasteItem(item);
            return true;
        }
    }

    return QWidget::eventFilter(watched, event);
}

void HistoryWindow::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Escape) {
        hide();
        event->accept();
        return;
    }
    if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
        const Item item = selectedItem();
        if (item.id > 0) {
            pasteItem(item);
            event->accept();
        }
        return;
    }
    QWidget::keyPressEvent(event);
}

void HistoryWindow::focusOutEvent(QFocusEvent *event)
{
    QWidget::focusOutEvent(event);
    hide();
}

void HistoryWindow::onSearchChanged(const QString &text)
{
    m_model->setFilter(text);
    if (m_model->rowCount() > 0)
        m_list->setCurrentIndex(m_model->index(0, 0));
}

void HistoryWindow::onActivated(const QModelIndex &index)
{
    const Item item = m_model->itemAt(index.row());
    if (item.id > 0)
        pasteItem(item);
}

void HistoryWindow::onDoubleClicked(const QModelIndex &index)
{
    const Item item = m_model->itemAt(index.row());
    if (item.id > 0)
        pasteItem(item);
}

void HistoryWindow::onPinToggled(qint64 id)
{
    const Item item = m_db->itemById(id);
    if (item.id > 0) {
        m_db->updatePinned(id, !item.pinned);
        if (!item.pinned && m_db->pinnedCount() > m_db->maxItems()) {
            QMessageBox::warning(this, QStringLiteral("Pinned items exceed history size"),
                                 QStringLiteral("Pinned items (%1) exceed the max history size (%2).\n"
                                                "Pinned items are never evicted.")
                                     .arg(m_db->pinnedCount())
                                     .arg(m_db->maxItems()));
        }
        reload();
    }
}

void HistoryWindow::onDeleteRequested(qint64 id)
{
    m_db->remove(id);
    reload();
}

Item HistoryWindow::selectedItem() const
{
    const QModelIndex idx = m_list->currentIndex();
    return idx.isValid() ? m_model->itemAt(idx.row()) : Item{};
}

void HistoryWindow::copyItem(const Item &item) const
{
    QClipboard *clipboard = QGuiApplication::clipboard();

    switch (item.kind) {
    case ItemKind::Text: {
        if (item.html.isEmpty()) {
            clipboard->setText(item.text);
        } else {
            auto *mime = new QMimeData;
            mime->setText(item.text);
            mime->setHtml(item.html);
            clipboard->setMimeData(mime);
        }
        break;
    }
    case ItemKind::Image: {
        const QString png = QDir(m_db->imagesDir()).filePath(item.imagePath);
        QImage img(png);
        if (!img.isNull())
            clipboard->setImage(img);
        break;
    }
    case ItemKind::Files: {
        auto *mime = new QMimeData;
        QList<QUrl> urls;
        for (const QString &path : item.files)
            urls.append(QUrl::fromLocalFile(path));
        mime->setUrls(urls);
        clipboard->setMimeData(mime);
        break;
    }
    }
}

void HistoryWindow::pasteItem(const Item &item)
{
    if (item.id <= 0)
        return;
    copyItem(item);
    hide();
    QTimer::singleShot(50, this, []() {
        KeySender::sendKeyPress(Qt::ControlModifier, Qt::Key_V);
    });
}
