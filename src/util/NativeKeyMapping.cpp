#include "NativeKeyMapping.h"

#include <cstdio>

#if defined(Q_OS_WIN)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#elif defined(CLIPMANAGER_X11)
#include <X11/keysym.h>
#include <X11/Xlib.h>
#endif

namespace NativeKeyMapping {

unsigned short qtKeyToVk(int key)
{
#if defined(Q_OS_WIN)
    if (key >= Qt::Key_F1 && key <= Qt::Key_F24) {
        return static_cast<unsigned short>(VK_F1 + (key - Qt::Key_F1));
    }
    switch (key) {
    case Qt::Key_Insert: return VK_INSERT;
    case Qt::Key_Delete: return VK_DELETE;
    case Qt::Key_Home: return VK_HOME;
    case Qt::Key_End: return VK_END;
    case Qt::Key_PageUp: return VK_PRIOR;
    case Qt::Key_PageDown: return VK_NEXT;
    case Qt::Key_Left: return VK_LEFT;
    case Qt::Key_Right: return VK_RIGHT;
    case Qt::Key_Up: return VK_UP;
    case Qt::Key_Down: return VK_DOWN;
    case Qt::Key_Return: return VK_RETURN;
    case Qt::Key_Enter: return VK_RETURN;
    case Qt::Key_Tab: return VK_TAB;
    case Qt::Key_Backspace: return VK_BACK;
    case Qt::Key_Escape: return VK_ESCAPE;
    case Qt::Key_Space: return VK_SPACE;
    case Qt::Key_Pause: return VK_PAUSE;
    case Qt::Key_CapsLock: return VK_CAPITAL;
    default: break;
    }
    if (key >= Qt::Key_0 && key <= Qt::Key_9)
        return static_cast<unsigned short>(VK_0 + (key - Qt::Key_0));
    if (key >= Qt::Key_A && key <= Qt::Key_Z)
        return static_cast<unsigned short>(VK_A + (key - Qt::Key_A));
    return 0;
#else
    Q_UNUSED(key);
    return 0;
#endif
}

unsigned short modifierToWinVk(Qt::KeyboardModifier mod)
{
#if defined(Q_OS_WIN)
    switch (mod) {
    case Qt::ControlModifier: return VK_CONTROL;
    case Qt::AltModifier: return VK_MENU;
    case Qt::ShiftModifier: return VK_SHIFT;
    case Qt::MetaModifier: return VK_LWIN;
    default: return 0;
    }
#else
    Q_UNUSED(mod);
    return 0;
#endif
}

unsigned long qtKeyToKeysym(int key)
{
#if defined(CLIPMANAGER_X11)
    if (key >= Qt::Key_F1 && key <= Qt::Key_F35) {
        char name[16];
        std::snprintf(name, sizeof name, "F%d", key - Qt::Key_F1 + 1);
        return XStringToKeysym(name);
    }
    switch (key) {
    case Qt::Key_Insert: return XK_Insert;
    case Qt::Key_Delete: return XK_Delete;
    case Qt::Key_Home: return XK_Home;
    case Qt::Key_End: return XK_End;
    case Qt::Key_PageUp: return XK_Page_Up;
    case Qt::Key_PageDown: return XK_Page_Down;
    case Qt::Key_Left: return XK_Left;
    case Qt::Key_Right: return XK_Right;
    case Qt::Key_Up: return XK_Up;
    case Qt::Key_Down: return XK_Down;
    case Qt::Key_Return: return XK_Return;
    case Qt::Key_Enter: return XK_KP_Enter;
    case Qt::Key_Tab: return XK_Tab;
    case Qt::Key_Backtab: return XK_ISO_Left_Tab;
    case Qt::Key_Backspace: return XK_BackSpace;
    case Qt::Key_Escape: return XK_Escape;
    case Qt::Key_Space: return XK_space;
    case Qt::Key_Pause: return XK_Pause;
    case Qt::Key_CapsLock: return XK_Caps_Lock;
    case Qt::Key_Minus: return XK_minus;
    case Qt::Key_Equal: return XK_equal;
    case Qt::Key_BracketLeft: return XK_bracketleft;
    case Qt::Key_BracketRight: return XK_bracketright;
    case Qt::Key_Semicolon: return XK_semicolon;
    case Qt::Key_Apostrophe: return XK_apostrophe;
    case Qt::Key_Comma: return XK_comma;
    case Qt::Key_Period: return XK_period;
    case Qt::Key_Slash: return XK_slash;
    case Qt::Key_Backslash: return XK_backslash;
    default: break;
    }
    if (key >= Qt::Key_0 && key <= Qt::Key_9)
        return static_cast<unsigned long>(KeySym('0') + (key - Qt::Key_0));
    if (key >= Qt::Key_A && key <= Qt::Key_Z)
        return static_cast<unsigned long>(KeySym('A') + (key - Qt::Key_A));
    return 0;
#else
    Q_UNUSED(key);
    return 0;
#endif
}

unsigned int modifierToX11Mask(Qt::KeyboardModifier mod)
{
#if defined(CLIPMANAGER_X11)
    switch (mod) {
    case Qt::ControlModifier: return ControlMask;
    case Qt::AltModifier: return Mod1Mask;
    case Qt::ShiftModifier: return ShiftMask;
    case Qt::MetaModifier: return Mod4Mask;
    default: return 0;
    }
#else
    Q_UNUSED(mod);
    return 0;
#endif
}

unsigned int modifiersToX11Mask(Qt::KeyboardModifiers mods)
{
    unsigned int mask = 0;
    for (Qt::KeyboardModifier m : { Qt::ControlModifier, Qt::AltModifier, Qt::ShiftModifier, Qt::MetaModifier }) {
        if (mods.testFlag(m))
            mask |= modifierToX11Mask(m);
    }
    return mask;
}

} // namespace NativeKeyMapping