#include "Item.h"

QString Item::kindToString() const
{
    switch (kind) {
    case ItemKind::Text: return QStringLiteral("text");
    case ItemKind::Image: return QStringLiteral("image");
    case ItemKind::Files: return QStringLiteral("files");
    }
    return QStringLiteral("text");
}

ItemKind Item::kindFromString(const QString &s)
{
    if (s == QLatin1String("image"))
        return ItemKind::Image;
    if (s == QLatin1String("files"))
        return ItemKind::Files;
    return ItemKind::Text;
}