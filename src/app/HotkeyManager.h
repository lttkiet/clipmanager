#pragma once

#include "HotkeyParser.h"
#include <QAbstractNativeEventFilter>
#include <QObject>

#if defined(Q_OS_WIN)
class QWidget;
struct HWND__;
using HWND = HWND__ *;
#elif defined(CLIPMANAGER_X11)
typedef struct _XDisplay Display;
class QSocketNotifier;
#endif

class HotkeyManager : public QObject, public QAbstractNativeEventFilter
{
    Q_OBJECT
public:
    explicit HotkeyManager(QObject *parent = nullptr);
    ~HotkeyManager() override;

    bool registerHotkey(const Hotkey &hk);
    void unregister();
    bool isRegistered() const { return m_registered; }
    Hotkey active() const { return m_hotkey; }

signals:
    void activated();

protected:
    bool nativeEventFilter(const QByteArray &eventType, void *message, qintptr *result) override;

private:
    Hotkey m_hotkey;
    bool m_registered = false;

#if defined(Q_OS_WIN)
    QWidget *m_hotkeyWindow = nullptr;
#elif defined(CLIPMANAGER_X11)
    struct _XDisplay *m_dpy = nullptr;
    QSocketNotifier *m_notifier = nullptr;
    void processX11Events();
    unsigned char m_keycode = 0;
    unsigned int m_baseMask = 0;
    void unregisterX11();
#endif
};