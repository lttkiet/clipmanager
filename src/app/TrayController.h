#pragma once

#include <QObject>

class QSystemTrayIcon;
class QMenu;
class QAction;
class Database;
class ClipboardMonitor;
class HistoryWindow;

class TrayController : public QObject
{
    Q_OBJECT
public:
    explicit TrayController(Database *db, ClipboardMonitor *monitor, HistoryWindow *window,
                            QObject *parent = nullptr);

    void setPausedVisual(bool paused);
    void show();

signals:
    void settingsApplied();
    void quitRequested();

private:
    void openSettings();

    Database *m_db;
    QSystemTrayIcon *m_tray = nullptr;
    QMenu *m_menu = nullptr;
    QAction *m_pauseAction = nullptr;
};