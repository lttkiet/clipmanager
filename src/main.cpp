#include "app/ClipboardMonitor.h"
#include "app/HotkeyManager.h"
#include "app/HotkeyParser.h"
#include "app/TrayController.h"
#include "db/Database.h"
#include "db/Item.h"
#include "ui/HistoryWindow.h"
#include "util/AutoStart.h"
#include "util/AppPaths.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QLockFile>
#include <QMessageBox>
#include <QSystemTrayIcon>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("clipmanager"));
    QApplication::setOrganizationName(QStringLiteral("clipmanager"));
    QApplication::setApplicationDisplayName(QStringLiteral("ClipManager"));
    QApplication::setQuitOnLastWindowClosed(false);

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("System tray clipboard history manager (Windows/Linux)."));
    parser.addHelpOption();
    QCommandLineOption showOpt({ QStringLiteral("s"), QStringLiteral("show") },
                               QStringLiteral("Show the history window on start."));
    parser.addOption(showOpt);
    parser.process(app);

    const QString dataDir = AppPaths::dataDir();
    QDir().mkpath(dataDir);

    QLockFile lock(dataDir + QStringLiteral("/clipmanager.lock"));
    if (!lock.tryLock(100)) {
        qWarning("Another ClipManager instance is already running.");
        return 1;
    }

    Database db(dataDir);
    if (!db.open()) {
        qCritical("Cannot open database in %s", qPrintable(dataDir));
        return 1;
    }

    const bool startOnBoot = db.setting(QStringLiteral("start_on_boot"), QStringLiteral("1"))
                                 != QLatin1String("0");
    if (!AutoStart::setEnabled(startOnBoot))
        qWarning("Unable to update the automatic-start setting.");

    ClipboardMonitor monitor(&db);
    HistoryWindow window(&db, db.maxItems());
    QObject::connect(&monitor, &ClipboardMonitor::itemChanged, &window, [&window](const Item &) {
        window.reload();
    });

    TrayController tray(&db, &monitor, &window);
    tray.setPausedVisual(monitor.isPaused());

    HotkeyManager hotkeyManager;
    Hotkey hk;
    if (!HotkeyParser::parse(db.setting(QStringLiteral("hotkey")), &hk))
        hk = HotkeyParser::defaultHotkey();
    hotkeyManager.registerHotkey(hk);
    QObject::connect(&hotkeyManager, &HotkeyManager::activated, &window, &HistoryWindow::toggle);

    QObject::connect(&tray, &TrayController::settingsApplied, &hotkeyManager, [&]() {
        Hotkey nhk;
        if (!HotkeyParser::parse(db.setting(QStringLiteral("hotkey")), &nhk))
            nhk = HotkeyParser::defaultHotkey();
        hotkeyManager.registerHotkey(nhk);
        window.reload();
    });

    const bool forceShow = parser.isSet(showOpt);
    const bool startHidden = db.setting(QStringLiteral("start_hidden"), QStringLiteral("1"))
                                 != QLatin1String("0");

    if (!QSystemTrayIcon::isSystemTrayAvailable()) {
        QMessageBox::warning(nullptr, QStringLiteral("ClipManager"),
                             QStringLiteral("A system tray is not available.\n"
                                            "The history window will open instead."));
        window.reload();
        window.showNearCursor();
    } else {
        tray.show();
        if (forceShow || !startHidden)
            window.showNearCursor();
    }

    if (db.pinnedCount() > db.maxItems()) {
        QMessageBox::warning(nullptr, QStringLiteral("Pinned items exceed history size"),
                             QStringLiteral("Pinned items (%1) exceed the max history size (%2).\n"
                                            "Pinned items are never evicted, so the total history "
                                            "may keep growing beyond %2.")
                                 .arg(db.pinnedCount())
                                 .arg(db.maxItems()));
    }

    monitor.start();
    return app.exec();
}
