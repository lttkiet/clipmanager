#pragma once

#include <QString>
#include <QStringList>

enum class ItemKind {
    Text,
    Image,
    Files,
};

struct Item {
    qint64 id = -1;
    ItemKind kind = ItemKind::Text;
    QString format;
    QString text;
    QString html;
    QString imagePath;
    QString thumbnailPath;
    QStringList files;
    qint64 createdAt = 0;
    qint64 updatedAt = 0;
    bool pinned = false;
    QString contentHash;

    QString kindToString() const;
    static ItemKind kindFromString(const QString &s);
};