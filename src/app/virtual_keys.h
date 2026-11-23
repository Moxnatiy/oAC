#pragma once

// The Windows virtual-key codes the original's controls.ini names (its
// GetAsyncKeyState arguments) on SDL's scancodes. Ours: the platform's
// mapping, WinUser.h's VK_* values against a US layout's keys — not from
// the binary. GetAsyncKeyState is non-zero while the key is down and
// after a press since the last call; SDL gives the state now, so a press
// shorter than a frame is not seen.

#include <SDL3/SDL_scancode.h>

namespace oac::app {

// SDL_SCANCODE_UNKNOWN for a code with no key here (the mouse buttons 1, 2
// included).
SDL_Scancode scancodeFromVirtualKey(int vk);

} // namespace oac::app
