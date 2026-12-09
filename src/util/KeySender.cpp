#include "KeySender.h"
#include "NativeKeyMapping.h"

#if defined(Q_OS_WIN)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#elif defined(CLIPMANAGER_X11) && !defined(CLIPMANAGER_NO_PASTE_SIM)
#include <X11/Xlib.h>
#include <X11/extensions/XTest.h>
#include <X11/keysym.h>
#endif

bool KeySender::sendKeyPress(Qt::KeyboardModifiers modifiers, int qtKey)
{
#if defined(Q_OS_WIN)
    const WORD mainVk = NativeKeyMapping::qtKeyToVk(qtKey);
    if (!mainVk)
        return false;

    WORD mods[4];
    int modCount = 0;
    for (Qt::KeyboardModifier m : { Qt::ControlModifier, Qt::AltModifier, Qt::ShiftModifier, Qt::MetaModifier }) {
        if (modifiers.testFlag(m)) {
            const WORD vk = NativeKeyMapping::modifierToWinVk(m);
            if (vk)
                mods[modCount++] = vk;
        }
    }

    for (int i = 0; i < modCount; ++i)
        keybd_event(mods[i], 0, 0, 0);
    keybd_event(mainVk, 0, 0, 0);
    keybd_event(mainVk, 0, KEYEVENTF_KEYUP, 0);
    for (int i = modCount - 1; i >= 0; --i)
        keybd_event(mods[i], 0, KEYEVENTF_KEYUP, 0);
    return true;

#elif defined(CLIPMANAGER_X11) && !defined(CLIPMANAGER_NO_PASTE_SIM)
    Display *dpy = XOpenDisplay(nullptr);
    if (!dpy)
        return false;
    int eventBase, errorBase, majorVersion, minorVersion;
    if (!XTestQueryExtension(dpy, &eventBase, &errorBase, &majorVersion, &minorVersion)) {
        XCloseDisplay(dpy);
        return false;
    }

    const unsigned long sym = NativeKeyMapping::qtKeyToKeysym(qtKey);
    const KeyCode mainCode = sym ? XKeysymToKeycode(dpy, static_cast<KeySym>(sym)) : 0;
    if (!mainCode) {
        XCloseDisplay(dpy);
        return false;
    }

    KeyCode held[4];
    int heldCount = 0;
    for (Qt::KeyboardModifier m : { Qt::ControlModifier, Qt::AltModifier, Qt::ShiftModifier, Qt::MetaModifier }) {
        if (!modifiers.testFlag(m))
            continue;
        unsigned long msym = 0;
        switch (m) {
        case Qt::ControlModifier: msym = XK_Control_L; break;
        case Qt::AltModifier: msym = XK_Alt_L; break;
        case Qt::ShiftModifier: msym = XK_Shift_L; break;
        case Qt::MetaModifier: msym = XK_Super_L; break;
        default: break;
        }
        const KeyCode c = XKeysymToKeycode(dpy, static_cast<KeySym>(msym));
        if (c)
            held[heldCount++] = c;
    }

    for (int i = 0; i < heldCount; ++i)
        XTestFakeKeyEvent(dpy, held[i], True, CurrentTime);
    XTestFakeKeyEvent(dpy, mainCode, True, CurrentTime);
    XTestFakeKeyEvent(dpy, mainCode, False, CurrentTime);
    for (int i = heldCount - 1; i >= 0; --i)
        XTestFakeKeyEvent(dpy, held[i], False, CurrentTime);

    XFlush(dpy);
    XCloseDisplay(dpy);
    return true;
#else
    Q_UNUSED(modifiers);
    Q_UNUSED(qtKey);
    return false;
#endif
}