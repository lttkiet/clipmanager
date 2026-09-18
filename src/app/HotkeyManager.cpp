#include "HotkeyManager.h"
#include "../util/NativeKeyMapping.h"

#include <QApplication>
#include <QDebug>
#include <QWidget>

#if defined(Q_OS_WIN)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#elif defined(CLIPMANAGER_X11)
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <xcb/xcb.h>
#endif

namespace {
constexpr int kHotkeyId = 0x434D;
} // namespace

HotkeyManager::HotkeyManager(QObject *parent)
    : QObject(parent)
{
    qApp->installNativeEventFilter(this);
}

HotkeyManager::~HotkeyManager()
{
    qApp->removeNativeEventFilter(this);
    unregister();
#if defined(Q_OS_WIN)
    delete m_hotkeyWindow;
#endif
}

bool HotkeyManager::registerHotkey(const Hotkey &hk)
{
    unregister();
    m_hotkey = hk;
    if (!hk.isValid() || hk.modifiers == Qt::NoModifier)
        return false;

#if defined(Q_OS_WIN)
    if (!m_hotkeyWindow) {
        m_hotkeyWindow = new QWidget;
        m_hotkeyWindow->setObjectName(QStringLiteral("hkey-window"));
        m_hotkeyWindow->winId();
    }
    const HWND hwnd = reinterpret_cast<HWND>(m_hotkeyWindow->winId());

    unsigned int mods = 0;
    if (hk.modifiers.testFlag(Qt::ControlModifier))
        mods |= MOD_CONTROL;
    if (hk.modifiers.testFlag(Qt::AltModifier))
        mods |= MOD_ALT;
    if (hk.modifiers.testFlag(Qt::ShiftModifier))
        mods |= MOD_SHIFT;
    if (hk.modifiers.testFlag(Qt::MetaModifier))
        mods |= MOD_WIN;

    const WORD vk = static_cast<WORD>(NativeKeyMapping::qtKeyToVk(hk.key));
    if (vk == 0)
        return false;

    m_registered = RegisterHotKey(hwnd, kHotkeyId, mods, vk) != FALSE;
    if (!m_registered) {
        qWarning("HotkeyManager: RegisterHotKey failed (error 0x%lx)",
                 static_cast<unsigned long>(GetLastError()));
        m_hotkey = Hotkey{};
    }
    return m_registered;

#elif defined(CLIPMANAGER_X11)
    Display *dpy = XOpenDisplay(nullptr);
    if (!dpy) {
        qWarning("HotkeyManager: no X11 display (%s) - hotkey disabled",
                 XDisplayName(nullptr));
        return false;
    }
    m_dpy = dpy;

    const unsigned long sym = NativeKeyMapping::qtKeyToKeysym(hk.key);
    m_keycode = sym ? XKeysymToKeycode(dpy, static_cast<KeySym>(sym)) : 0;
    m_baseMask = NativeKeyMapping::modifiersToX11Mask(hk.modifiers);
    if (!m_keycode || m_baseMask == 0) {
        unregisterX11();
        return false;
    }

    const Window root = DefaultRootWindow(dpy);

    // XGrabKey reports collisions asynchronously; swallow the error.
    XSetErrorHandler(+[](Display *, XErrorEvent *) -> int { return 0; });

    constexpr unsigned int locks[3] = { LockMask, Mod2Mask, Mod5Mask };
    for (unsigned int subset = 0; subset < 8; ++subset) {
        unsigned int lockBits = 0;
        if (subset & 1) lockBits |= locks[0];
        if (subset & 2) lockBits |= locks[1];
        if (subset & 4) lockBits |= locks[2];
        XGrabKey(dpy, m_keycode, m_baseMask | lockBits, root, True, GrabModeAsync, GrabModeAsync);
    }
    XSync(dpy, False);
    XSetErrorHandler(nullptr);

    m_registered = true;
    return true;

#else
    return false;
#endif
}

void HotkeyManager::unregister()
{
#if defined(Q_OS_WIN)
    if (m_hotkeyWindow) {
        UnregisterHotKey(reinterpret_cast<HWND>(m_hotkeyWindow->winId()), kHotkeyId);
    }
#elif defined(CLIPMANAGER_X11)
    unregisterX11();
#endif
    m_registered = false;
    m_hotkey = Hotkey{};
}

#if defined(CLIPMANAGER_X11)
void HotkeyManager::unregisterX11()
{
    if (m_dpy) {
        if (m_keycode && m_baseMask) {
            const Window root = DefaultRootWindow(m_dpy);
            constexpr unsigned int locks[3] = { LockMask, Mod2Mask, Mod5Mask };
            for (unsigned int subset = 0; subset < 8; ++subset) {
                unsigned int lockBits = 0;
                if (subset & 1) lockBits |= locks[0];
                if (subset & 2) lockBits |= locks[1];
                if (subset & 4) lockBits |= locks[2];
                XUngrabKey(m_dpy, m_keycode, m_baseMask | lockBits, root);
            }
            XSync(m_dpy, False);
        }
        XCloseDisplay(m_dpy);
        m_dpy = nullptr;
    }
    m_keycode = 0;
    m_baseMask = 0;
}
#endif

bool HotkeyManager::nativeEventFilter(const QByteArray &eventType, void *message, qintptr *result)
{
    Q_UNUSED(eventType);
    Q_UNUSED(result);

#if defined(Q_OS_WIN)
    if (!m_registered)
        return false;
    const MSG *msg = static_cast<const MSG *>(message);
    if (msg->message == WM_HOTKEY && msg->wParam == kHotkeyId) {
        emit activated();
        return true;
    }
#elif defined(CLIPMANAGER_X11)
    if (!m_registered || !m_dpy)
        return false;
    auto *ev = static_cast<xcb_generic_event_t *>(message);
    const int rtype = ev->response_type & ~0x80;
    if (rtype != XCB_KEY_PRESS)
        return false;
    auto *kp = reinterpret_cast<xcb_key_press_event_t *>(ev);
    if (kp->detail != m_keycode)
        return false;
    const unsigned int lockMask = LockMask | Mod2Mask | Mod5Mask;
    const unsigned int state = kp->state;
    if ((state & m_baseMask) != m_baseMask)
        return false;
    if ((state & ~(m_baseMask | lockMask)) != 0)
        return false;
    emit activated();
    return true;
#endif

    return false;
}
