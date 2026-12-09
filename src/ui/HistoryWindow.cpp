#include "HistoryWindow.h"
#include "HistoryDelegate.h"
#include "../db/Database.h"
#include "../util/KeySender.h"

#include <QAction>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QStackedWidget>
#include <QToolButton>
#include <QClipboard>
#include <QDir>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QLineEdit>
#include <QListView>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QMouseEvent>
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
    setWindowTitle(QStringLiteral("Clipboard history"));
    setAccessibleName(QStringLiteral("Clipboard history"));
    setMinimumSize(360, 300);
    resize(520, 520);
    buildUi();
}

void HistoryWindow::buildUi()
{
    QVBoxLayout *root = new QVBoxLayout(this);
    root->setContentsMargins(16, 16, 16, 12);
    root->setSpacing(10);
    auto *header = new QHBoxLayout;
    auto *title = new QLabel(QStringLiteral("Clipboard history"), this);
    QFont titleFont = title->font();
    titleFont.setPointSizeF(titleFont.pointSizeF() + 3);
    titleFont.setBold(true);
    title->setFont(titleFont);
    header->addWidget(title);
    header->addStretch();
    m_count = new QLabel(this);
    header->addWidget(m_count);
    root->addLayout(header);

    m_search = new QLineEdit(this);
    m_search->setObjectName(QStringLiteral("historySearch"));
    m_search->setAccessibleName(QStringLiteral("Search clipboard history"));
    m_search->setPlaceholderText(QStringLiteral("Search text, files, or formats…"));
    m_search->setMinimumHeight(34);
    m_search->setClearButtonEnabled(true);
    m_search->installEventFilter(this);
    root->addWidget(m_search);
    auto *filters = new QHBoxLayout;
    m_pinnedOnly = new QToolButton(this);
    m_pinnedOnly->setObjectName(QStringLiteral("pinnedOnly"));
    m_pinnedOnly->setText(QStringLiteral("Pinned only"));
    m_pinnedOnly->setCheckable(true);
    m_pinnedOnly->setToolTip(QStringLiteral("Show only pinned clipboard items"));
    filters->addWidget(m_pinnedOnly);
    filters->addStretch();
    auto *order = new QLabel(QStringLiteral("Pinned first · newest copies first"), this);
    filters->addWidget(order);
    root->addLayout(filters);

    m_model = new HistoryModel(this);
    m_delegate = new HistoryDelegate(m_db->imagesDir(), this);
    m_list = new QListView(this);
    m_list->setObjectName(QStringLiteral("historyList"));
    m_list->setAccessibleName(QStringLiteral("Clipboard items"));
    m_list->setMouseTracking(true);
    m_list->setModel(m_model);
    m_list->setItemDelegate(m_delegate);
    m_list->setSelectionMode(QAbstractItemView::SingleSelection);
    m_list->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_list->setUniformItemSizes(false);
    m_list->setTextElideMode(Qt::ElideMiddle);
    m_list->installEventFilter(this);
    m_list->viewport()->installEventFilter(this);
    m_content = new QStackedWidget(this);
    m_content->addWidget(m_list);
    m_empty = new QWidget(this);
    auto *emptyLayout = new QVBoxLayout(m_empty);
    emptyLayout->setContentsMargins(24, 24, 24, 24);
    emptyLayout->addStretch();
    m_emptyTitle = new QLabel(m_empty);
    m_emptyTitle->setObjectName(QStringLiteral("emptyTitle"));
    QFont emptyFont = m_emptyTitle->font();
    emptyFont.setBold(true);
    m_emptyTitle->setFont(emptyFont);
    m_emptyTitle->setAlignment(Qt::AlignCenter);
    m_emptyDescription = new QLabel(m_empty);
    m_emptyDescription->setWordWrap(true);
    m_emptyDescription->setAlignment(Qt::AlignCenter);
    m_resetSearch = new QPushButton(QStringLiteral("Reset filters"), m_empty);
    m_resetSearch->setObjectName(QStringLiteral("resetFilters"));
    emptyLayout->addWidget(m_emptyTitle);
    emptyLayout->addWidget(m_emptyDescription);
    emptyLayout->addWidget(m_resetSearch, 0, Qt::AlignCenter);
    emptyLayout->addStretch();
    m_content->addWidget(m_empty);
    root->addWidget(m_content, 1);
    m_keyboardHint = new QLabel(this);
    m_keyboardHint->setWordWrap(true);
    root->addWidget(m_keyboardHint);
    connect(m_resetSearch, &QPushButton::clicked, this, [this]() {
        m_pinnedOnly->setChecked(false);
        m_search->clear();
        m_search->setFocus();
    });
    connect(m_pinnedOnly, &QToolButton::toggled, this, [this](bool checked) {
        m_model->setPinnedOnly(checked);
        updateListState();
    });
    auto addShortcut = [this](const QString &text, const QKeySequence &keys, auto callback) {
        auto *action = new QAction(text, this);
        action->setShortcut(keys);
        addAction(action);
        connect(action, &QAction::triggered, this, callback);
    };
    addShortcut(QStringLiteral("Search history"), QKeySequence::Find, [this]() {
        m_search->setFocus();
        m_search->selectAll();
    });
    addShortcut(QStringLiteral("Copy selected item"), QKeySequence(QStringLiteral("Ctrl+C")), [this]() {
        // Keep normal text-copy behavior while the search field has a selection.
        if (m_search->hasFocus() && m_search->hasSelectedText()) {
            m_search->copy();
            return;
        }
        const Item item = selectedItem();
        if (item.id > 0) { copyItem(item); hide(); }
    });
    addShortcut(QStringLiteral("Pin or unpin selected item"), QKeySequence(QStringLiteral("Ctrl+P")), [this]() {
        const Item item = selectedItem();
        if (item.id > 0) onPinToggled(item.id);
    });

    connect(m_search, &QLineEdit::textChanged, this, &HistoryWindow::onSearchChanged);
    connect(m_list, &QListView::clicked, this, &HistoryWindow::onActivated);

    connect(m_delegate, &HistoryDelegate::pinToggled, this, &HistoryWindow::onPinToggled);
    connect(m_delegate, &HistoryDelegate::deleteRequested, this, &HistoryWindow::onDeleteRequested);

    m_list->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_list, &QWidget::customContextMenuRequested, this, [this](const QPoint &pos) {
        const QModelIndex idx = m_list->indexAt(pos);
        if (!idx.isValid())
            return;
        const Item item = m_model->itemAt(idx.row());
        QMenu menu(this);
        QAction *copy = menu.addAction(QStringLiteral("Copy\tCtrl+C"));
        QAction *paste = menu.addAction(QStringLiteral("Copy and Paste (Ctrl+V)"));
        menu.addSeparator();
        QAction *pin = menu.addAction(item.pinned ? QStringLiteral("Unpin\tCtrl+P") : QStringLiteral("Pin\tCtrl+P"));
        QAction *del = menu.addAction(QStringLiteral("Delete\tDelete"));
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
            onPinToggled(item.id);
        } else if (chosen == del) {
            onDeleteRequested(item.id);
        } else if (chosen == clear) {
            clearUnpinnedHistory();
        }
    });
}

void HistoryWindow::reload()
{
    const Item previous = selectedItem();
    const int previousRow = m_list->currentIndex().row();
    m_model->setItems(m_db->list());
    const int row = m_model->rowOfId(previous.id);
    if (m_model->rowCount() > 0)
        m_list->setCurrentIndex(m_model->index(row >= 0 ? row : qBound(0, previousRow, m_model->rowCount() - 1), 0));
    updateListState();
}

void HistoryWindow::updateListState()
{
    const int count = m_model->rowCount();
    m_count->setText(QString::number(count) + (count == 1 ? QStringLiteral(" item") : QStringLiteral(" items")));
    m_content->setCurrentWidget(count ? static_cast<QWidget *>(m_list) : m_empty);
    const bool filtered = !m_search->text().isEmpty() || m_pinnedOnly->isChecked();
    m_emptyTitle->setText(filtered ? QStringLiteral("No matching items") : QStringLiteral("Your clipboard history starts here"));
    m_emptyDescription->setText(filtered
        ? QStringLiteral("Try another search, or reset the filters to see all your items.")
        : QStringLiteral("Copy text, an image, or a file in any app. It will appear here. If monitoring is paused, resume it from the tray menu."));
    m_resetSearch->setVisible(filtered);
    m_keyboardHint->setText(m_db->setting(QStringLiteral("paste_on_enter"), QStringLiteral("1")) == QLatin1String("1")
        ? QStringLiteral("↑↓ Select   Enter Paste   Ctrl+C Copy   Ctrl+P Pin   Esc Close")
        : QStringLiteral("↑↓ Select   Enter Copy   Ctrl+C Copy   Ctrl+P Pin   Esc Close"));
    if (count && !m_list->currentIndex().isValid())
        m_list->setCurrentIndex(m_model->index(0, 0));
}

void HistoryWindow::showNearCursor()
{
    reload();
    const QScreen *screen = QGuiApplication::screenAt(QCursor::pos());
    if (!screen) screen = QGuiApplication::primaryScreen();
    const QRect bounds = (screen ? screen->availableGeometry() : QRect(0, 0, 800, 600)).adjusted(8, 8, -8, -8);
    // Clamp the final size before positioning, including on smaller screens.
    setMinimumSize(qMin(360, bounds.width()), qMin(300, bounds.height()));
    resize(qMin(520, bounds.width()), qMin(520, bounds.height()));
    const QPoint cursor = QCursor::pos();
    move(qBound(bounds.left(), cursor.x() - width() / 2, bounds.right() - width() + 1),
         qBound(bounds.top(), cursor.y() - height() / 2, bounds.bottom() - height() + 1));
    show();
    m_search->setFocus();
    m_search->selectAll();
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
    if (watched == m_list->viewport()
        && (event->type() == QEvent::MouseButtonPress || event->type() == QEvent::MouseButtonRelease)) {
        const QPoint pos = static_cast<QMouseEvent *>(event)->position().toPoint();
        const QModelIndex index = m_list->indexAt(pos);
        if (index.isValid()) {
            const QRect rect = m_list->visualRect(index);
            const int headerHeight = rect.height() - HistoryDelegate::kRowHeight;
            if (pos.y() < rect.top() + headerHeight)
                return true;
        }
    }
    if ((watched == m_search || watched == m_list) && event->type() == QEvent::KeyPress) {
        auto *keyEvent = static_cast<QKeyEvent *>(event);
        const int key = keyEvent->key();

        if (keyEvent->matches(QKeySequence::Copy) && !m_search->hasSelectedText()) {
            const Item item = selectedItem();
            if (item.id > 0) { copyItem(item); hide(); }
            return true;
        }
        if (watched == m_list && key == Qt::Key_Delete) {
            const Item item = selectedItem();
            if (item.id > 0) onDeleteRequested(item.id);
            return true;
        }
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
            activateSelectedItem();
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
        activateSelectedItem();
        event->accept();
        return;
    }
    QWidget::keyPressEvent(event);
}

void HistoryWindow::focusOutEvent(QFocusEvent *event)
{
    QWidget::focusOutEvent(event);
    // Qt::Popup handles outside clicks; child menus and dialogs may take focus.
}

void HistoryWindow::onSearchChanged(const QString &text)
{
    m_model->setFilter(text);
    updateListState();
    if (m_model->rowCount() > 0)
        m_list->setCurrentIndex(m_model->index(0, 0));
}

void HistoryWindow::onActivated(const QModelIndex &index)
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
    const Item item = m_db->itemById(id);
    if (item.id <= 0) return;
    if (QMessageBox::question(this, QStringLiteral("Delete clipboard item?"),
            QStringLiteral("This removes the item from saved history. This cannot be undone."),
            QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Yes)
        return;
    if (!m_db->remove(id))
        QMessageBox::warning(this, QStringLiteral("Could not delete item"), QStringLiteral("Your item is still saved. Please try again."));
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

void HistoryWindow::activateSelectedItem()
{
    const Item item = selectedItem();
    if (item.id <= 0)
        return;
    if (m_db->setting(QStringLiteral("paste_on_enter"), QStringLiteral("1")) == QLatin1String("1")) {
        pasteItem(item);
    } else {
        copyItem(item);
        hide();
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

void HistoryWindow::clearUnpinnedHistory()
{
    if (QMessageBox::question(this, QStringLiteral("Clear unpinned history?"),
            QStringLiteral("All unpinned items will be deleted. Pinned items will stay saved. This cannot be undone."),
            QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Yes)
        return;
    if (!m_db->clearHistory())
        QMessageBox::warning(this, QStringLiteral("Could not clear history"), QStringLiteral("Please try again."));
    reload();
}
