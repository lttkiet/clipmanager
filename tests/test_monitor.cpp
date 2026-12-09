#include "test_util.h"

#include <app/ClipboardMonitor.h>
#include <db/Database.h>

#include <QClipboard>
#include <QColor>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImage>
#include <QMimeData>
#include <QTemporaryDir>
#include <QUrl>

namespace {

void pumpEvents()
{
    for (int i = 0; i < 8; ++i)
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
}

// Offscreen platform clipboard survives across tests; reset it so start()
// doesn't capture a previous test's content.
QClipboard *resetClipboard()
{
    QClipboard *cb = QGuiApplication::clipboard();
    cb->clear();
    pumpEvents();
    return cb;
}

} // namespace

void testTextCapture()
{
    QTemporaryDir dir;
    Database db(dir.path());
    CHECK(db.open());

    ClipboardMonitor monitor(&db);
    monitor.start();
    pumpEvents();

    QGuiApplication::clipboard()->setText(QStringLiteral("hello world"));
    pumpEvents();
    QVector<Item> items = db.list();
    CHECK(items.size() == 1);
    CHECK(items.first().kind == ItemKind::Text);
    CHECK(items.first().format == QLatin1String("text"));

    // Re-copying the same text bumps rather than duplicates.
    QGuiApplication::clipboard()->setText(QStringLiteral("hello world"));
    pumpEvents();
    CHECK(db.count() == 1);
}

void testColorAndJsonCapture()
{
    QTemporaryDir dir;
    Database db(dir.path());
    CHECK(db.open());
    QClipboard *cb = resetClipboard();
    ClipboardMonitor monitor(&db);
    monitor.start();
    pumpEvents();

    cb->setText(QStringLiteral("#2a9d8f"));
    pumpEvents();
    cb->setText(QStringLiteral("{\"a\":1}"));
    pumpEvents();

    const QVector<Item> items = db.list();
    CHECK(items.size() == 2);
    CHECK(items.first().format == QLatin1String("json"));
    CHECK(items.last().format == QLatin1String("color:#2a9d8f"));
}

void testImageCapture()
{
    QTemporaryDir dir;
    Database db(dir.path());
    CHECK(db.open());
    QClipboard *cb = resetClipboard();
    ClipboardMonitor monitor(&db);
    monitor.start();
    pumpEvents();

    QImage img(200, 100, QImage::Format_RGB32);
    img.fill(QColor(Qt::red));
    cb->setImage(img);
    pumpEvents();

    const QVector<Item> items = db.list();
    CHECK(items.size() == 1);
    CHECK(items.first().kind == ItemKind::Image);
    CHECK(!items.first().imagePath.isEmpty());

    const QString dirPath = db.imagesDir();
    CHECK(QFile::exists(QDir(dirPath).filePath(items.first().imagePath)));
    CHECK(QFile::exists(QDir(dirPath).filePath(items.first().thumbnailPath)));
}

void testFilesCapture()
{
    QTemporaryDir dir;
    Database db(dir.path());
    CHECK(db.open());
    QClipboard *cb = resetClipboard();
    ClipboardMonitor monitor(&db);
    monitor.start();
    pumpEvents();

    const QString f1 = dir.filePath(QStringLiteral("one.txt"));
    const QString f2 = dir.filePath(QStringLiteral("two.txt"));
    {
        QFile a(f1);
        if (a.open(QIODevice::WriteOnly))
            a.write("x");
        QFile b(f2);
        if (b.open(QIODevice::WriteOnly))
            b.write("y");
    }

    auto *mime = new QMimeData;
    mime->setUrls({ QUrl::fromLocalFile(f1), QUrl::fromLocalFile(f2) });
    cb->setMimeData(mime);
    pumpEvents();

    const QVector<Item> items = db.list();
    CHECK(items.size() == 1);
    CHECK(items.first().kind == ItemKind::Files);
    CHECK(items.first().files.size() == 2);
}

void testPause()
{
    QTemporaryDir dir;
    Database db(dir.path());
    CHECK(db.open());
    QClipboard *cb = resetClipboard();
    ClipboardMonitor monitor(&db);
    monitor.start();
    pumpEvents();

    monitor.setPaused(true);
    cb->setText(QStringLiteral("should-not-store"));
    pumpEvents();
    CHECK(db.count() == 0);
}

void testWhitespacePreserved()
{
    QTemporaryDir dir;
    Database db(dir.path());
    CHECK(db.open());
    QClipboard *cb = resetClipboard();
    ClipboardMonitor monitor(&db);
    monitor.start();
    const QStringList payloads = {
        QStringLiteral("    indented text  \n"), QStringLiteral(" \t\n"),
        QStringLiteral(" #f00 \n"), QStringLiteral(" {\"a\":1} \n"),
        QStringLiteral("indented text")
    };
    for (const QString &text : payloads) {
        cb->setText(text);
        pumpEvents();
        bool found = false;
        for (const Item &item : db.list())
            found = found || item.text == text;
        CHECK(found);
    }
    CHECK(db.count() == payloads.size());
}

int runMonitorTests()
{
    std::printf("== monitor ==\n");
    testTextCapture();
    testColorAndJsonCapture();
    testImageCapture();
    testFilesCapture();
    testPause();
    testWhitespacePreserved();
    return g_failures;
}