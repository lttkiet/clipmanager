#include "Database.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QStringList>
#include <QVariant>

#include <utility>

namespace {
QString toEpoch() { return QString::number(QDateTime::currentMSecsSinceEpoch()); }
} // namespace

Database::Database(const QString &dataDir)
    : m_dataDir(dataDir)
{
    QDir d(m_dataDir);
    d.mkpath(m_dataDir);
    d.mkpath(QStringLiteral("images"));

    m_dbPath = m_dataDir + QStringLiteral("/clipboard.sqlite3");
    m_imagesDir = m_dataDir + QStringLiteral("/images");
}

Database::~Database()
{
    if (m_db.isOpen())
        m_db.close();
    m_db = QSqlDatabase();
    QSqlDatabase::removeDatabase(QStringLiteral("qm_clipmanager"));
}

bool Database::open()
{
    if (m_db.isOpen())
        return true;

    m_db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), QStringLiteral("qm_clipmanager"));
    m_db.setDatabaseName(m_dbPath);
    if (!m_db.open()) {
        qWarning("failed to open database: %s", qPrintable(m_db.lastError().text()));
        return false;
    }
    QSqlQuery pragma(m_db);
    pragma.exec(QStringLiteral("PRAGMA journal_mode=WAL"));
    pragma.exec(QStringLiteral("PRAGMA foreign_keys=ON"));

    migrate();
    m_maxItems = setting(QStringLiteral("max_items"), QStringLiteral("100")).toInt();
    if (m_maxItems <= 0)
        m_maxItems = 100;

    m_open = true;
    return true;
}

void Database::migrate()
{
    QSqlQuery q(m_db);
    q.exec(QStringLiteral(R"SQL(
        CREATE TABLE IF NOT EXISTS items(
            id            INTEGER PRIMARY KEY AUTOINCREMENT,
            created_at    INTEGER NOT NULL,
            updated_at    INTEGER NOT NULL,
            kind          TEXT NOT NULL,
            format        TEXT,
            text          TEXT,
            html          TEXT,
            image_path    TEXT,
            thumbnail_path TEXT,
            content_hash  TEXT NOT NULL UNIQUE,
            pinned        INTEGER NOT NULL DEFAULT 0
        )
    )SQL"));
    q.exec(QStringLiteral(R"SQL(
        CREATE TABLE IF NOT EXISTS item_files(
            item_id  INTEGER NOT NULL REFERENCES items(id) ON DELETE CASCADE,
            idx      INTEGER NOT NULL,
            path     TEXT NOT NULL,
            PRIMARY KEY(item_id, idx)
        )
    )SQL"));
    q.exec(QStringLiteral(R"SQL(
        CREATE TABLE IF NOT EXISTS settings(
            key   TEXT PRIMARY KEY,
            value TEXT
        )
    )SQL"));
    q.exec(QStringLiteral("CREATE INDEX IF NOT EXISTS idx_items_updated ON items(updated_at DESC)"));
    q.exec(QStringLiteral("CREATE INDEX IF NOT EXISTS idx_items_pinned ON items(pinned)"));
    q.exec(QStringLiteral("CREATE INDEX IF NOT EXISTS idx_items_kind ON items(kind)"));
    q.exec(QStringLiteral("SELECT content FROM sqlite_master LIMIT 1"));
}

qint64 Database::addOrBump(const Item &item)
{
    if (!m_open || item.contentHash.isEmpty())
        return -1;

    const QString now = toEpoch();

    {
        QSqlQuery find(m_db);
        find.prepare(QStringLiteral("SELECT id, pinned FROM items WHERE content_hash = ?"));
        find.addBindValue(item.contentHash);
        if (find.exec() && find.next()) {
            const qint64 existingId = find.value(0).toLongLong();
            const bool wasPinned = find.value(1).toInt() != 0;
            QSqlQuery bump(m_db);
            bump.prepare(QStringLiteral("UPDATE items SET updated_at = ? WHERE id = ?"));
            bump.addBindValue(now);
            bump.addBindValue(existingId);
            bump.exec();
            if (!wasPinned)
                enforceCap();
            return existingId;
        }
    }

    QSqlQuery ins(m_db);
    ins.prepare(QStringLiteral(R"SQL(
        INSERT INTO items(id, created_at, updated_at, kind, format, text, html,
                          image_path, thumbnail_path, content_hash, pinned)
        VALUES (NULL, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)
    )SQL"));
    ins.addBindValue(now);
    ins.addBindValue(now);
    ins.addBindValue(item.kindToString());
    ins.addBindValue(item.format.isNull() ? QVariant() : QVariant(item.format));
    ins.addBindValue(item.text.isNull() ? QVariant() : QVariant(item.text));
    ins.addBindValue(item.html.isNull() ? QVariant() : QVariant(item.html));
    ins.addBindValue(item.imagePath.isNull() ? QVariant() : QVariant(item.imagePath));
    ins.addBindValue(item.thumbnailPath.isNull() ? QVariant() : QVariant(item.thumbnailPath));
    ins.addBindValue(item.contentHash);
    ins.addBindValue(item.pinned ? 1 : 0);

    if (!ins.exec()) {
        qWarning("insert failed: %s", qPrintable(ins.lastError().text()));
        return -1;
    }

    const qint64 newId = ins.lastInsertId().toLongLong();
    if (item.kind == ItemKind::Files)
        writeFiles(newId, item);

    enforceCap();
    return newId;
}

bool Database::writeFiles(qint64 itemId, const Item &item)
{
    bool ok = true;
    for (int i = 0; i < item.files.size(); ++i) {
        QSqlQuery q(m_db);
        q.prepare(QStringLiteral("INSERT INTO item_files(item_id, idx, path) VALUES (?, ?, ?)"));
        q.addBindValue(itemId);
        q.addBindValue(i);
        q.addBindValue(item.files.at(i));
        if (!q.exec())
            ok = false;
    }
    return ok;
}

QStringList Database::readFiles(qint64 itemId) const
{
    QStringList out;
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral("SELECT path FROM item_files WHERE item_id = ? ORDER BY idx"));
    q.addBindValue(itemId);
    if (q.exec()) {
        while (q.next())
            out.append(q.value(0).toString());
    }
    return out;
}

bool Database::updatePinned(qint64 id, bool pinned)
{
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral("UPDATE items SET pinned = ? WHERE id = ?"));
    q.addBindValue(pinned ? 1 : 0);
    q.addBindValue(id);
    const bool ok = q.exec();
    if (ok && !pinned)
        enforceCap();
    return ok;
}

bool Database::remove(qint64 id)
{
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral("DELETE FROM items WHERE id = ?"));
    q.addBindValue(id);
    const bool ok = q.exec();
    if (ok)
        pruneOrphanImages();
    return ok;
}

bool Database::clearHistory()
{
    QSqlQuery q(m_db);
    q.exec(QStringLiteral("DELETE FROM items WHERE pinned = 0"));
    pruneOrphanImages();
    return !q.lastError().isValid();
}

Item Database::itemById(qint64 id) const
{
    Item item;
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral(R"SQL(
        SELECT id, created_at, updated_at, kind, format, text, html,
               image_path, thumbnail_path, content_hash, pinned
        FROM items WHERE id = ?
    )SQL"));
    q.addBindValue(id);
    if (q.exec() && q.next()) {
        item.id = q.value(0).toLongLong();
        item.createdAt = q.value(1).toLongLong();
        item.updatedAt = q.value(2).toLongLong();
        item.kind = Item::kindFromString(q.value(3).toString());
        item.format = q.value(4).toString();
        item.text = q.value(5).toString();
        item.html = q.value(6).toString();
        item.imagePath = q.value(7).toString();
        item.thumbnailPath = q.value(8).toString();
        item.contentHash = q.value(9).toString();
        item.pinned = q.value(10).toInt() != 0;
        item.files = readFiles(item.id);
    }
    return item;
}

QVector<Item> Database::list() const
{
    QVector<Item> out;
    QSqlQuery q(m_db);
    q.exec(QStringLiteral(R"SQL(
        SELECT id, created_at, updated_at, kind, format, text, html,
               image_path, thumbnail_path, content_hash, pinned
        FROM items ORDER BY pinned DESC, updated_at DESC
    )SQL"));
    while (q.next()) {
        Item item;
        item.id = q.value(0).toLongLong();
        item.createdAt = q.value(1).toLongLong();
        item.updatedAt = q.value(2).toLongLong();
        item.kind = Item::kindFromString(q.value(3).toString());
        item.format = q.value(4).toString();
        item.text = q.value(5).toString();
        item.html = q.value(6).toString();
        item.imagePath = q.value(7).toString();
        item.thumbnailPath = q.value(8).toString();
        item.contentHash = q.value(9).toString();
        item.pinned = q.value(10).toInt() != 0;
        item.files = readFiles(item.id);
        out.append(item);
    }
    return out;
}

int Database::count() const
{
    QSqlQuery q(m_db);
    if (q.exec(QStringLiteral("SELECT COUNT(*) FROM items")) && q.next())
        return q.value(0).toInt();
    return 0;
}

int Database::pinnedCount() const
{
    QSqlQuery q(m_db);
    if (q.exec(QStringLiteral("SELECT COUNT(*) FROM items WHERE pinned = 1")) && q.next())
        return q.value(0).toInt();
    return 0;
}

void Database::enforceCap()
{
    if (m_maxItems <= 0)
        return;
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral(
        "DELETE FROM items WHERE pinned = 0 AND id IN ("
        "  SELECT id FROM items WHERE pinned = 0"
        "  ORDER BY created_at DESC, id DESC LIMIT -1 OFFSET ?)"));
    q.addBindValue(m_maxItems);
    q.exec();
    pruneOrphanImages();
}

void Database::pruneOrphanImages()
{
    QDir dir(m_imagesDir);
    const QFileInfoList files = dir.entryInfoList({ QStringLiteral("*.png") }, QDir::Files);

    QSet<QString> referenced;
    {
        QSqlQuery q(m_db);
        q.exec(QStringLiteral("SELECT image_path, thumbnail_path FROM items WHERE kind = 'image'"));
        while (q.next()) {
            referenced.insert(q.value(0).toString());
            referenced.insert(q.value(1).toString());
        }
    }

    for (const QFileInfo &fi : files) {
        if (!referenced.contains(fi.fileName()))
            QFile::remove(fi.absoluteFilePath());
    }
}

QString Database::setting(const QString &key, const QString &def) const
{
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral("SELECT value FROM settings WHERE key = ?"));
    q.addBindValue(key);
    if (q.exec() && q.next())
        return q.value(0).toString();
    return def;
}

bool Database::setSetting(const QString &key, const QString &value)
{
    if (key == QStringLiteral("max_items"))
        m_maxItems = value.toInt();
    if (m_maxItems <= 0)
        m_maxItems = 100;

    QSqlQuery q(m_db);
    q.prepare(QStringLiteral(
        "INSERT INTO settings(key, value) VALUES (?, ?)"
        " ON CONFLICT(key) DO UPDATE SET value = excluded.value"));
    q.addBindValue(key);
    q.addBindValue(value);
    const bool ok = q.exec();
    if (ok && key == QStringLiteral("max_items"))
        enforceCap();
    return ok;
}

int Database::maxItems() const { return m_maxItems; }