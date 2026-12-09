#include "test_util.h"
#include <db/Database.h>
#include <ui/HistoryWindow.h>
#include <ui/SettingsDialog.h>
#include <util/AutoStart.h>
#include <QLabel>
#include <QListView>
#include <QToolButton>
#include <QPushButton>
#include <QDialogButtonBox>
#include <QMouseEvent>
#include <QMessageBox>
#include <util/KeySender.h>
#include <QApplication>
#include <QClipboard>
#include <QEventLoop>
#include <QKeyEvent>
#include <QLineEdit>
#include <QTemporaryDir>
#include <QTimer>

int g_failures = 0;
bool AutoStart::setEnabled(bool) { return true; }
static int pasteCount = 0;

// Observe the native-key boundary without typing into the developer's desktop.
bool KeySender::sendKeyPress(Qt::KeyboardModifiers modifiers, int key)
{
    CHECK(modifiers == Qt::ControlModifier);
    CHECK(key == Qt::Key_V);
    ++pasteCount;
    return true;
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    app.setQuitOnLastWindowClosed(false);
    QTemporaryDir dir;
    Database db(dir.path());
    CHECK(db.open());
    HistoryWindow window(&db, 100);
    window.showNearCursor();
    CHECK(window.findChild<QLabel *>(QStringLiteral("emptyTitle"))->text() == QStringLiteral("Your clipboard history starts here"));
    Item item;
    item.text = QStringLiteral("  preserved text\n");
    item.contentHash = QStringLiteral("test-text");
    CHECK(db.addOrBump(item) > 0);
    for (const bool enabled : {false, true}) {
        CHECK(db.setSetting(QStringLiteral("paste_on_enter"), enabled ? QStringLiteral("1") : QStringLiteral("0")));
        // Exercise the search/list event filter and the window's key handler.
        for (const bool useSearch : {true, false}) {
            window.showNearCursor();
            QWidget *target = useSearch ? static_cast<QWidget *>(window.findChild<QLineEdit *>()) : &window;
            CHECK(target);
            QKeyEvent enter(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
            const int before = pasteCount;
            QApplication::sendEvent(target, &enter);
            QEventLoop loop;
            QTimer::singleShot(100, &loop, &QEventLoop::quit);
            loop.exec();
            CHECK(QApplication::clipboard()->text() == item.text);
            CHECK(pasteCount == before + (enabled ? 1 : 0));
            CHECK(!window.isVisible());
        }
    }
    Item pinned;
    pinned.text = QStringLiteral("Pinned reference");
    pinned.contentHash = QStringLiteral("pinned-reference");
    pinned.pinned = true;
    const qint64 pinnedId = db.addOrBump(pinned);
    CHECK(pinnedId > 0);
    window.showNearCursor();
    auto *search = window.findChild<QLineEdit *>(QStringLiteral("historySearch"));
    auto *list = window.findChild<QListView *>(QStringLiteral("historyList"));
    auto *filter = window.findChild<QToolButton *>(QStringLiteral("pinnedOnly"));
    CHECK(list->model()->rowCount() == 2);
    filter->setChecked(true);
    CHECK(list->model()->rowCount() == 1);
    CHECK(list->model()->index(0, 0).data(Qt::AccessibleTextRole).toString().contains(pinned.text));
    search->setText(QStringLiteral("no such entry"));
    CHECK(list->model()->rowCount() == 0);
    CHECK(window.findChild<QLabel *>(QStringLiteral("emptyTitle"))->text() == QStringLiteral("No matching items"));
    window.findChild<QPushButton *>(QStringLiteral("resetFilters"))->click();
    CHECK(search->text().isEmpty());
    CHECK(!filter->isChecked());
    CHECK(list->model()->rowCount() == 2);
    search->setText(QStringLiteral("preserved"));
    window.hide();
    window.showNearCursor();
    CHECK(search->text() == QStringLiteral("preserved"));
    CHECK(list->model()->rowCount() == 1);
    search->deselect();
    QKeyEvent copy(QEvent::KeyPress, Qt::Key_C, Qt::ControlModifier);
    QApplication::sendEvent(search, &copy);
    CHECK(QApplication::clipboard()->text() == item.text);
    CHECK(!window.isVisible());

    search->clear();
    window.showNearCursor();
    QApplication::processEvents();
    auto click = [&](const QPoint &pos) {
        const QPoint global = list->viewport()->mapToGlobal(pos);
        QMouseEvent press(QEvent::MouseButtonPress, pos, global, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
        QMouseEvent release(QEvent::MouseButtonRelease, pos, global, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
        QApplication::sendEvent(list->viewport(), &press);
        QApplication::sendEvent(list->viewport(), &release);
        QEventLoop loop;
        QTimer::singleShot(100, &loop, &QEventLoop::quit);
        loop.exec();
    };
    const int beforeClicks = pasteCount;
    QRect first = list->visualRect(list->model()->index(0, 0));
    // Section labels must not paste the item below them.
    click(first.topLeft() + QPoint(20, 8));
    CHECK(pasteCount == beforeClicks);
    CHECK(window.isVisible());
    // Clicking the pin must only toggle pinning, without activating the item.
    click(QPoint(first.right() - 18, first.top() + first.height() - 68 + 17));
    CHECK(!db.itemById(pinnedId).pinned);
    CHECK(pasteCount == beforeClicks);
    CHECK(window.isVisible());
    QTimer::singleShot(0, []() {
        for (QWidget *widget : QApplication::topLevelWidgets())
            if (auto *dialog = qobject_cast<QMessageBox *>(widget)) dialog->reject();
    });
    const int beforeDelete = db.count();
    CHECK(QMetaObject::invokeMethod(&window, "onDeleteRequested", Qt::DirectConnection, Q_ARG(qint64, 1)));
    CHECK(db.count() == beforeDelete);
    window.hide();

    SettingsDialog settings(&db);
    settings.show();
    auto *shortcut = settings.findChild<QLineEdit *>(QStringLiteral("toggleShortcut"));
    auto *buttons = settings.findChild<QDialogButtonBox *>();
    shortcut->setText(QStringLiteral("V"));
    buttons->button(QDialogButtonBox::Ok)->click();
    CHECK(settings.isVisible());
    CHECK(settings.findChild<QLabel *>(QStringLiteral("settingsError"))->isVisible());
    shortcut->setText(QStringLiteral("ctrl+alt+v"));
    buttons->button(QDialogButtonBox::Ok)->click();
    CHECK(settings.result() == QDialog::Accepted);
    CHECK(db.setting(QStringLiteral("hotkey")) == QStringLiteral("ctrl+alt+v"));
    return g_failures ? 1 : 0;
}
