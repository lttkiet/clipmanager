#pragma once

#include <Qt>

class KeySender
{
public:
    static bool sendKeyPress(Qt::KeyboardModifiers modifiers, int qtKey);
};