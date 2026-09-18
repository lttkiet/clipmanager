#include "AppPaths.h"

#include <QStandardPaths>

QString AppPaths::dataDir()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
}

QString AppPaths::resource(const QString &path)
{
    const QChar sep = QLatin1Char('/');
    return path.startsWith(sep) ? path : sep + path;
}