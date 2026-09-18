#pragma once

#include "../db/Item.h"
#include <QObject>

class Database;
class QClipboard;

class ClipboardMonitor : public QObject
{
    Q_OBJECT
public:
    explicit ClipboardMonitor(Database *db, QObject *parent = nullptr);

    void start();
    void setPaused(bool paused);
    bool isPaused() const { return m_paused; }

signals:
    void itemChanged(const Item &item);

private slots:
    void onClipboardChanged();

private:
    void capture();
    Item captureImage(const QImage &img) const;
    Item captureText(const QString &text, const QString &html);
    Item captureFiles(const QStringList &paths);
    void storeImageFiles(Item &item) const;
    static QString textHash(const QString &text, const QString &html);

    Database *m_db;
    QClipboard *m_clipboard;
    bool m_paused = false;
};