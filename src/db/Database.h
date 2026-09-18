#pragma once

#include "Item.h"
#include <QSqlDatabase>
#include <QString>
#include <QVector>

class Database
{
public:
    explicit Database(const QString &dataDir);
    ~Database();

    bool open();
    bool isOpen() const { return m_open; }

    qint64 addOrBump(const Item &item);

    bool updatePinned(qint64 id, bool pinned);
    bool remove(qint64 id);
    bool clearHistory();

    QVector<Item> list() const;
    Item itemById(qint64 id) const;
    int count() const;
    int pinnedCount() const;

    QString setting(const QString &key, const QString &def = QString()) const;
    bool setSetting(const QString &key, const QString &value);
    int maxItems() const;

    QString imagesDir() const { return m_imagesDir; }

private:
    void migrate();
    void enforceCap();
    void pruneOrphanImages();
    bool writeFiles(qint64 itemId, const Item &item);
    QStringList readFiles(qint64 itemId) const;

    QString m_dataDir;
    QString m_dbPath;
    QString m_imagesDir;
    QSqlDatabase m_db;
    bool m_open = false;
    int m_maxItems = 100;
};