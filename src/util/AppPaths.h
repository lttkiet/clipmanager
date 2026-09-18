#pragma once

#include <QString>

class AppPaths
{
public:
    static QString dataDir();
    static QString resource(const QString &path);
};