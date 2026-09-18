#pragma once

#include <QString>
#include <Qt>

struct Hotkey
{
    Qt::KeyboardModifiers modifiers = Qt::NoModifier;
    int key = 0;

    bool isValid() const { return key != 0; }
    QString toString() const;
};

class HotkeyParser
{
public:
    static bool parse(const QString &spec, Hotkey *out);
    static Hotkey defaultHotkey();
};