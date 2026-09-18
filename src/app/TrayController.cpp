#include "TrayController.h"
#include "ClipboardMonitor.h"
#include "HotkeyParser.h"
#include "../db/Database.h"
#include "../ui/HistoryWindow.h"
#include "../ui/SettingsDialog.h"
#include "../util/AppPaths.h"

#include <QAction>
#include <QApplication>
#include <QMenu>
#include <QSystemTrayIcon>

TrayController::TrayController(Database *db, ClipboardMonitor *monitor, HistoryWindow *window,
                               QObject *parent)
    : QObject(parent)
    , m_db(db)
{
    m_tray = new QSystemTrayIcon(QIcon(AppPaths::resource(QStringLiteral(":/app-icon"))), this);
    m_tray->setToolTip(QStringLiteral("ClipManager"));

    m_menu = new QMenu;

    Hotkey hk;
    if (!HotkeyParser::parse(m_db->setting(QStringLiteral("hotkey")), &hk))
        hk = HotkeyParser::defaultHotkey();
    QAction *toggle = m_menu->addAction(
        QStringLiteral("Clipboard history (%1)").arg(hk.toString()));
    connect(toggle, &QAction::triggered, window, &HistoryWindow::toggle);

    m_pauseAction = m_menu->addAction(QStringLiteral("Pause monitoring"));
    m_pauseAction->setCheckable(true);
    connect(m_pauseAction, &QAction::toggled, monitor, &ClipboardMonitor::setPaused);

    m_menu->addSeparator();

    QAction *settings = m_menu->addAction(QStringLiteral("Settings\u2026"));
    connect(settings, &QAction::triggered, this, [this]() { openSettings(); });

    QAction *quit = m_menu->addAction(QStringLiteral("Quit"));
    connect(quit, &QAction::triggered, qApp, &QApplication::quit);

    m_tray->setContextMenu(m_menu);
    connect(m_tray, &QSystemTrayIcon::activated, this, [window](QSystemTrayIcon::ActivationReason reason) {
        if (reason == QSystemTrayIcon::Trigger)
            window->toggle();
    });

    connect(qApp, &QApplication::aboutToQuit, this, [this]() { m_tray->hide(); });
}

void TrayController::setPausedVisual(bool paused)
{
    if (m_pauseAction)
        m_pauseAction->setChecked(paused);
}

void TrayController::show()
{
    m_tray->show();
}

void TrayController::openSettings()
{
    auto *dialog = new SettingsDialog(m_db, nullptr);
    connect(dialog, &SettingsDialog::settingsApplied, this, &TrayController::settingsApplied);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->show();
    dialog->raise();
    dialog->activateWindow();
}