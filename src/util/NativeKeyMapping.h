#pragma once

#include <Qt>

namespace NativeKeyMapping {

unsigned long qtKeyToKeysym(int qtKey);

unsigned short qtKeyToVk(int qtKey);

unsigned int modifierToX11Mask(Qt::KeyboardModifier mod);
unsigned int modifiersToX11Mask(Qt::KeyboardModifiers mods);

unsigned short modifierToWinVk(Qt::KeyboardModifier mod);

} // namespace NativeKeyMapping