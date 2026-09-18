#include "test_util.h"

#include <db/Database.h>

#include <QDateTime>
#include <QTemporaryDir>

#include <algorithm>

namespace {
Item textItem(const QString &text, const QString &format = QString())
{
    Item item;
    item.kind = ItemKind::Text;
    item.text = text;
    item.format = format;
    item.contentHash = QStringLiteral("hash-") + text;
    item.createdAt = item.updatedAt = QDateTime::currentMSecsSinceEpoch();
    return item;
}
} // namespace

void testInsertAndDedup()
{
    QTemporaryDir dir;
    Database db(dir.path());
    CHECK(db.open());

    const qint64 id1 = db.addOrBump(textItem(QStringLiteral("hello")));
    CHECK(id1 > 0);
    CHECK(db.count() == 1);

    // Same content -> bumped, no duplicate row.
    const qint64 id1b = db.addOrBump(textItem(QStringLiteral("hello")));
    CHECK(id1b == id1);
    CHECK(db.count() == 1);

    const qint64 id2 = db.addOrBump(textItem(QStringLiteral("world")));
    CHECK(id2 > 0 && id2 != id1);
    CHECK(db.count() == 2);

    const QVector<Item> items = db.list();
    CHECK(items.size() == 2);
    CHECK(items.first().id == id2); // most recent on top
}

void testCapEvictsOldest()
{
    QTemporaryDir dir;
    Database db(dir.path());
    CHECK(db.open());
    CHECK(db.setSetting(QStringLiteral("max_items"), QStringLiteral("2")));

    const qint64 a = db.addOrBump(textItem(QStringLiteral("a")));
    const qint64 b = db.addOrBump(textItem(QStringLiteral("b")));
    const qint64 c = db.addOrBump(textItem(QStringLiteral("c")));
    CHECK(a > 0 && b > 0 && c > 0);
    CHECK(db.count() == 2);

    const QVector<Item> items = db.list();
    CHECK(items.size() == 2);
    CHECK(std::find_if(items.begin(), items.end(), [&](const Item &it) { return it.id == a; })
          == items.end());
    CHECK(std::find_if(items.begin(), items.end(), [&](const Item &it) { return it.contentHash == QStringLiteral("hash-a"); })
          == items.end());
}

void testPinnedSurvivesEviction()
{
    QTemporaryDir dir;
    Database db(dir.path());
    CHECK(db.open());
    CHECK(db.setSetting(QStringLiteral("max_items"), QStringLiteral("2")));

    const qint64 a = db.addOrBump(textItem(QStringLiteral("a")));
    CHECK(db.updatePinned(a, true));

    db.addOrBump(textItem(QStringLiteral("b")));
    db.addOrBump(textItem(QStringLiteral("c")));
    db.addOrBump(textItem(QStringLiteral("d")));

    // Pinned items survive eviction; the cap applies to unpinned items, so
    // the total is cap + number-of-pinned.
    CHECK(db.count() == 3);
    CHECK(db.pinnedCount() == 1);
    const QVector<Item> items = db.list();
    CHECK(items.size() == 3);
    CHECK(items.first().id == a);
    CHECK(items.first().pinned);
}

void testFifoEvictsOldestInsert()
{
    QTemporaryDir dir;
    Database db(dir.path());
    CHECK(db.open());
    CHECK(db.setSetting(QStringLiteral("max_items"), QStringLiteral("2")));

    const qint64 a = db.addOrBump(textItem(QStringLiteral("a")));
    const qint64 b = db.addOrBump(textItem(QStringLiteral("b")));
    CHECK(a > 0 && b > 0);

    CHECK(db.addOrBump(textItem(QStringLiteral("a"))) == a); // re-copy bump

    const qint64 c = db.addOrBump(textItem(QStringLiteral("c")));
    CHECK(c > 0);
    CHECK(db.count() == 2);

    // FIFO: the oldest *inserted* item is evicted, even though it was just re-used.
    const QVector<Item> items = db.list();
    CHECK(std::find_if(items.begin(), items.end(), [&](const Item &it) { return it.id == a; })
          == items.end());
    CHECK(std::find_if(items.begin(), items.end(), [&](const Item &it) { return it.id == b; })
          != items.end());
    CHECK(std::find_if(items.begin(), items.end(), [&](const Item &it) { return it.id == c; })
          != items.end());
}

void testCapTrimmedOnSettingChange()
{
    QTemporaryDir dir;
    Database db(dir.path());
    CHECK(db.open());
    CHECK(db.setSetting(QStringLiteral("max_items"), QStringLiteral("10")));

    const qint64 id1 = db.addOrBump(textItem(QStringLiteral("x")));
    const qint64 id2 = db.addOrBump(textItem(QStringLiteral("y")));
    const qint64 id3 = db.addOrBump(textItem(QStringLiteral("z")));
    CHECK(id1 > 0 && id2 > 0 && id3 > 0);

    CHECK(db.setSetting(QStringLiteral("max_items"), QStringLiteral("1")));
    CHECK(db.count() == 1);
    const QVector<Item> items = db.list();
    CHECK(items.size() == 1);
    CHECK(items.first().id == id3);
}

void testRemoveAndClear()
{
    QTemporaryDir dir;
    Database db(dir.path());
    CHECK(db.open());

    db.addOrBump(textItem(QStringLiteral("x")));
    db.addOrBump(textItem(QStringLiteral("y")));
    CHECK(db.count() == 2);

    const QVector<Item> items = db.list();
    CHECK(db.remove(items.first().id));
    CHECK(db.count() == 1);

    CHECK(db.clearHistory());
    CHECK(db.count() == 0);
}

void testFilesRoundtrip()
{
    QTemporaryDir dir;
    Database db(dir.path());
    CHECK(db.open());

    Item item;
    item.kind = ItemKind::Files;
    item.files = QStringList{ QStringLiteral("/tmp/a.txt"), QStringLiteral("/tmp/b.txt") };
    item.contentHash = QStringLiteral("file-hash");
    const qint64 id = db.addOrBump(item);
    CHECK(id > 0);

    const Item back = db.itemById(id);
    CHECK(back.kind == ItemKind::Files);
    CHECK(back.files == item.files);
}

void testImageMetadataRoundtrip()
{
    QTemporaryDir dir;
    Database db(dir.path());
    CHECK(db.open());

    Item item;
    item.kind = ItemKind::Image;
    item.imagePath = QStringLiteral("abc.png");
    item.thumbnailPath = QStringLiteral("abc.thumb.png");
    item.contentHash = QStringLiteral("img-hash");
    const qint64 id = db.addOrBump(item);
    CHECK(id > 0);

    const Item back = db.itemById(id);
    CHECK(back.kind == ItemKind::Image);
    CHECK(back.imagePath == QLatin1String("abc.png"));
    CHECK(back.thumbnailPath == QLatin1String("abc.thumb.png"));
}

void testSettings()
{
    QTemporaryDir dir;
    Database db(dir.path());
    CHECK(db.open());
    CHECK(db.setSetting(QStringLiteral("foo"), QStringLiteral("bar")));
    CHECK(db.setting(QStringLiteral("foo")) == QLatin1String("bar"));
    CHECK(db.setting(QStringLiteral("missing"), QStringLiteral("def")) == QLatin1String("def"));
    CHECK(db.maxItems() == 100);
}

int runDatabaseTests()
{
    std::printf("== database ==\n");
    testInsertAndDedup();
    testCapEvictsOldest();
    testPinnedSurvivesEviction();
    testFifoEvictsOldestInsert();
    testCapTrimmedOnSettingChange();
    testRemoveAndClear();
    testFilesRoundtrip();
    testImageMetadataRoundtrip();
    testSettings();
    return g_failures;
}