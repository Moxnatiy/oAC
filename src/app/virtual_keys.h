#pragma once

// The Windows virtual-key codes the original's controls.ini names (its
// GetAsyncKeyState arguments) on SDL's scancodes. Ours: the platform's
// mapping, WinUser.h's VK_* values against a US layout's keys — not from
// the binary. GetAsyncKeyState is non-zero while the key is down and
// after a press since the last call; SDL gives the state now, so a press
// shorter than a frame is not seen.

#include <SDL3/SDL_scancode.h>

#include <array>
#include <atomic>
#include <functional>

namespace oac::app {

// SDL_SCANCODE_UNKNOWN for a code with no key here (the mouse buttons 1, 2
// included).
SDL_Scancode scancodeFromVirtualKey(int vk);
// The inverse: the lowest code 1..255 whose key is `sc` (WM_KEYDOWN's
// wParam for that key); 0 for a key with no code here.
int virtualKeyFromScancode(SDL_Scancode sc);

// GetAsyncKeyState for the physics thread: the main thread writes each
// virtual key's state once per frame (from SDL or a key script), the
// physics thread reads it. What the OS gives the original at any moment,
// here at frame granularity.
class AsyncKeyState {
public:
    // Every code 0..255 through `isDown` (the main thread's source).
    void update(const std::function<bool(int)>& isDown) {
        for (int vk = 0; vk < 256; ++vk) keys_[static_cast<std::size_t>(vk)].store(isDown(vk), std::memory_order_relaxed);
    }
    bool isDown(int vk) const {
        return 0 <= vk && vk < 256 && keys_[static_cast<std::size_t>(vk)].load(std::memory_order_relaxed);
    }

private:
    std::array<std::atomic<bool>, 256> keys_{};
};

} // namespace oac::app
