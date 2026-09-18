#include "AutoStart.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QSaveFile>
#include <QStandardPaths>

#if defined(Q_OS_WIN)
#include <QSettings>
#endif

namespace {
QString executablePath()
{
    return QDir::toNativeSeparators(QCoreApplication::applicationFilePath());
}
} // namespace

bool AutoStart::setEnabled(bool enabled)
{
#if defined(Q_OS_WIN)
    QSettings runKey(QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run"),
                     QSettings::NativeFormat);
    if (enabled)
        runKey.setValue(QStringLiteral("ClipManager"), QStringLiteral("\"%1\"").arg(executablePath()));
    else
        runKey.remove(QStringLiteral("ClipManager"));
    return runKey.status() == QSettings::NoError;

#elif defined(Q_OS_LINUX)
    const QString directory = QStandardPaths::writableLocation(QStandardPaths::ConfigLocation)
                              + QStringLiteral("/autostart");
    const QString desktopFile = directory + QStringLiteral("/clipmanager.desktop");
    if (!enabled)
        return !QFile::exists(desktopFile) || QFile::remove(desktopFile);

    if (!QDir().mkpath(directory))
        return false;

    QSaveFile file(desktopFile);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
        return false;
    const QByteArray contents = QStringLiteral(
        "[Desktop Entry]\n"
        "Type=Application\n"
        "Name=ClipManager\n"
        "Exec=\"%1\"\n"
        "Terminal=false\n")
                                    .arg(executablePath())
                                    .toUtf8();
    return file.write(contents) == contents.size() && file.commit();

#else
    Q_UNUSED(enabled);
    return false;
#endif
}
