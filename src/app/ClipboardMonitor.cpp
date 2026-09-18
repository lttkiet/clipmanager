#include "ClipboardMonitor.h"
#include "../db/Database.h"
#include "../format/TextFormatDetector.h"

#include <QBuffer>
#include <QCryptographicHash>
#include <QClipboard>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QImage>
#include <QMimeData>
#include <QUrl>

ClipboardMonitor::ClipboardMonitor(Database *db, QObject *parent)
    : QObject(parent)
    , m_db(db)
    , m_clipboard(QGuiApplication::clipboard())
{
    connect(m_clipboard, &QClipboard::dataChanged, this, &ClipboardMonitor::onClipboardChanged);
}

void ClipboardMonitor::start()
{
    capture();
}

void ClipboardMonitor::setPaused(bool paused)
{
    m_paused = paused;
}

void ClipboardMonitor::onClipboardChanged()
{
    if (!m_paused)
        capture();
}

void ClipboardMonitor::capture()
{
    if (!m_db || !m_db->isOpen())
        return;

    const QMimeData *mime = m_clipboard ? m_clipboard->mimeData() : nullptr;
    if (!mime)
        return;

    QVariant imageVariant = mime->imageData();
    QImage img;
    if (imageVariant.isValid()) {
        img = imageVariant.value<QImage>();
    } else if (mime->hasImage()) {
        img = m_clipboard->image();
    }
    if (!img.isNull()) {
        Item item = captureImage(img);
        item.id = m_db->addOrBump(item);
        if (item.id > 0)
            emit itemChanged(item);
        return;
    }

    if (mime->hasUrls()) {
        QStringList paths;
        const QList<QUrl> urls = mime->urls();
        bool allLocal = true;
        for (const QUrl &url : urls) {
            if (!url.isLocalFile()) {
                allLocal = false;
                break;
            }
            paths << url.toLocalFile();
        }
        if (allLocal && !paths.isEmpty()) {
            Item item = captureFiles(paths);
            item.id = m_db->addOrBump(item);
            if (item.id > 0)
                emit itemChanged(item);
            return;
        }
    }

    QString text = mime->text();
    QString html = mime->html();
    if (text.isEmpty() && !html.isEmpty())
        text = TextFormatDetector::extractPlainFromHtml(html);

    const QString trimmed = text.trimmed();
    if (trimmed.isEmpty() && html.isEmpty())
        return;

    Item item = captureText(text, html);
    item.id = m_db->addOrBump(item);
    if (item.id > 0)
        emit itemChanged(item);
}

Item ClipboardMonitor::captureImage(const QImage &img) const
{
    Item item;
    item.kind = ItemKind::Image;
    item.createdAt = QDateTime::currentMSecsSinceEpoch();
    item.updatedAt = item.createdAt;

    QByteArray png;
    {
        QBuffer buffer(&png);
        buffer.open(QIODevice::WriteOnly);
        img.save(&buffer, "PNG");
    }
    item.contentHash = QString::fromLatin1(
        QCryptographicHash::hash(png, QCryptographicHash::Sha256).toHex());
    item.imagePath = QStringLiteral("%1.png").arg(item.contentHash);
    item.thumbnailPath = QStringLiteral("%1.thumb.png").arg(item.contentHash);

    storeImageFiles(item);

    item.text = QStringLiteral("Image %1x%2")
                    .arg(img.width())
                    .arg(img.height());
    return item;
}

void ClipboardMonitor::storeImageFiles(Item &item) const
{
    const QDir dir(m_db->imagesDir());
    dir.mkpath(QStringLiteral("."));

    const QString pngPath = dir.filePath(item.imagePath);
    const QString thumbPath = dir.filePath(item.thumbnailPath);

    if (QFile::exists(pngPath) && QFile::exists(thumbPath))
        return;

    const QVariant imageVariant = m_clipboard ? m_clipboard->mimeData()->imageData() : QVariant();
    QImage img;
    if (imageVariant.isValid())
        img = imageVariant.value<QImage>();
    if (img.isNull())
        img = m_clipboard ? m_clipboard->image() : QImage();
    if (img.isNull())
        return;

    for (int attempt = 0; attempt < 2; ++attempt) {
        if (img.save(pngPath, "PNG"))
            break;
    }

    QImage thumb = img.scaled(QSize(96, 96), Qt::KeepAspectRatio, Qt::SmoothTransformation);
    thumb.save(thumbPath, "PNG");
}

Item ClipboardMonitor::captureText(const QString &text, const QString &html)
{
    Item item;
    item.kind = ItemKind::Text;
    item.createdAt = QDateTime::currentMSecsSinceEpoch();
    item.updatedAt = item.createdAt;

    const QString plain = text.trimmed();
    const DetectedFormat detected = TextFormatDetector::detect(plain);

    item.text = plain;
    item.html = html.trimmed().isEmpty() ? QString() : html.trimmed();
    item.contentHash = textHash(detected.plainText, item.html);

    if (detected.type == DetectedFormat::Json) {
        item.format = QStringLiteral("json");
        item.text = plain;
    } else if (detected.type == DetectedFormat::Color) {
        item.format = detected.formatTag;
        item.text = detected.plainText;
    } else if (!item.html.isEmpty()) {
        item.format = QStringLiteral("html");
    } else {
        item.format = QStringLiteral("text");
    }

    return item;
}

Item ClipboardMonitor::captureFiles(const QStringList &paths)
{
    Item item;
    item.kind = ItemKind::Files;
    item.createdAt = QDateTime::currentMSecsSinceEpoch();
    item.updatedAt = item.createdAt;
    item.files = paths;
    item.text = paths.join(QLatin1Char('\n'));
    item.contentHash = QString::fromLatin1(
        QCryptographicHash::hash(paths.join(QLatin1Char('\n')).toUtf8(),
                                 QCryptographicHash::Sha256)
            .toHex());
    return item;
}

QString ClipboardMonitor::textHash(const QString &text, const QString &html)
{
    return QString::fromLatin1(
        QCryptographicHash::hash((text + QLatin1Char('\x01') + html).toUtf8(),
                                 QCryptographicHash::Sha256)
            .toHex());
}