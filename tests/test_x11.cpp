#include "test_util.h"
#include <app/HotkeyManager.h>
#include <app/HotkeyParser.h>
#include <util/KeySender.h>
#include <QApplication>
#include <QEventLoop>
#include <QTimer>
#include <X11/Xlib.h>
#include <X11/keysym.h>

int g_failures = 0;

static void pumpEvents()
{
    QEventLoop loop;
    QTimer::singleShot(100, &loop, &QEventLoop::quit);
    loop.exec();
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    HotkeyManager manager;
    int activated = 0;
    QObject::connect(&manager, &HotkeyManager::activated, [&]() { ++activated; });
    CHECK(manager.registerHotkey(HotkeyParser::defaultHotkey()));
    CHECK(KeySender::sendKeyPress(Qt::ControlModifier | Qt::AltModifier, Qt::Key_V));
    pumpEvents();
    CHECK(activated == 1);

    Hotkey f6;
    CHECK(HotkeyParser::parse(QStringLiteral("F6"), &f6));
    CHECK(manager.registerHotkey(f6));
    CHECK(KeySender::sendKeyPress(Qt::NoModifier, Qt::Key_F6));
    pumpEvents();
    CHECK(activated == 2);
    // Reject invalid shortcuts without unregistering a working one.
    CHECK(!manager.registerHotkey(Hotkey{}));
    CHECK(manager.isRegistered());
    CHECK(KeySender::sendKeyPress(Qt::NoModifier, Qt::Key_F6));
    pumpEvents();
    CHECK(activated == 3);

    // A competing connection must get a registration failure, not success.
    HotkeyManager competing;
    CHECK(!competing.registerHotkey(f6));
    CHECK(!competing.isRegistered());
    manager.unregister();
    CHECK(competing.registerHotkey(f6));
    competing.unregister();

    // Observe an actual Ctrl+V arriving on an independent X11 connection.
    Display *receiver = XOpenDisplay(nullptr);
    CHECK(receiver);
    if (receiver) {
        const auto v = XKeysymToKeycode(receiver, XK_v);
        XGrabKey(receiver, v, ControlMask, DefaultRootWindow(receiver), True, GrabModeAsync, GrabModeAsync);
        XSync(receiver, False);
        CHECK(KeySender::sendKeyPress(Qt::ControlModifier, Qt::Key_V));
        pumpEvents();
        XSync(receiver, False);
        bool pasted = false;
        while (XPending(receiver)) {
            XEvent event;
            XNextEvent(receiver, &event);
            if (event.type == KeyPress && event.xkey.keycode == v && (event.xkey.state & ControlMask))
                pasted = true;
        }
        CHECK(pasted);
        XCloseDisplay(receiver);
    }
    return g_failures ? 1 : 0;
}
