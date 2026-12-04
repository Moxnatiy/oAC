#include "virtual_keys.h"

namespace oac::app {

SDL_Scancode scancodeFromVirtualKey(int vk) {
    // Letters 'A'..'Z' and digits '0'..'9' are their ASCII codes.
    if (vk >= 'A' && vk <= 'Z') return static_cast<SDL_Scancode>(SDL_SCANCODE_A + (vk - 'A'));
    if (vk >= '1' && vk <= '9') return static_cast<SDL_Scancode>(SDL_SCANCODE_1 + (vk - '1'));
    if (vk == '0') return SDL_SCANCODE_0;
    // VK_F1 0x70 .. VK_F12 0x7b.
    if (vk >= 0x70 && vk <= 0x7b) return static_cast<SDL_Scancode>(SDL_SCANCODE_F1 + (vk - 0x70));
    // VK_NUMPAD0 0x60 .. VK_NUMPAD9 0x69.
    if (vk >= 0x61 && vk <= 0x69) return static_cast<SDL_Scancode>(SDL_SCANCODE_KP_1 + (vk - 0x61));
    switch (vk) {
    case 0x08: return SDL_SCANCODE_BACKSPACE; // VK_BACK
    case 0x09: return SDL_SCANCODE_TAB;       // VK_TAB
    case 0x0d: return SDL_SCANCODE_RETURN;    // VK_RETURN
    case 0x10: return SDL_SCANCODE_LSHIFT;    // VK_SHIFT
    case 0x11: return SDL_SCANCODE_LCTRL;     // VK_CONTROL
    case 0x12: return SDL_SCANCODE_LALT;      // VK_MENU
    case 0x1b: return SDL_SCANCODE_ESCAPE;    // VK_ESCAPE
    case 0x20: return SDL_SCANCODE_SPACE;     // VK_SPACE
    case 0x21: return SDL_SCANCODE_PAGEUP;    // VK_PRIOR
    case 0x22: return SDL_SCANCODE_PAGEDOWN;  // VK_NEXT
    case 0x23: return SDL_SCANCODE_END;       // VK_END
    case 0x24: return SDL_SCANCODE_HOME;      // VK_HOME
    case 0x25: return SDL_SCANCODE_LEFT;      // VK_LEFT
    case 0x26: return SDL_SCANCODE_UP;        // VK_UP
    case 0x27: return SDL_SCANCODE_RIGHT;     // VK_RIGHT
    case 0x28: return SDL_SCANCODE_DOWN;      // VK_DOWN
    case 0x2d: return SDL_SCANCODE_INSERT;    // VK_INSERT
    case 0x2e: return SDL_SCANCODE_DELETE;    // VK_DELETE
    case 0x60: return SDL_SCANCODE_KP_0;      // VK_NUMPAD0
    case 0x6a: return SDL_SCANCODE_KP_MULTIPLY;
    case 0x6b: return SDL_SCANCODE_KP_PLUS;
    case 0x6d: return SDL_SCANCODE_KP_MINUS;
    case 0x6e: return SDL_SCANCODE_KP_PERIOD;
    case 0x6f: return SDL_SCANCODE_KP_DIVIDE;
    case 0xa0: return SDL_SCANCODE_LSHIFT;    // VK_LSHIFT
    case 0xa1: return SDL_SCANCODE_RSHIFT;    // VK_RSHIFT
    case 0xa2: return SDL_SCANCODE_LCTRL;     // VK_LCONTROL
    case 0xa3: return SDL_SCANCODE_RCTRL;     // VK_RCONTROL
    case 0xa4: return SDL_SCANCODE_LALT;      // VK_LMENU
    case 0xa5: return SDL_SCANCODE_RALT;      // VK_RMENU
    case 0xba: return SDL_SCANCODE_SEMICOLON; // VK_OEM_1
    case 0xbb: return SDL_SCANCODE_EQUALS;    // VK_OEM_PLUS
    case 0xbc: return SDL_SCANCODE_COMMA;     // VK_OEM_COMMA
    case 0xbd: return SDL_SCANCODE_MINUS;     // VK_OEM_MINUS
    case 0xbe: return SDL_SCANCODE_PERIOD;    // VK_OEM_PERIOD
    case 0xbf: return SDL_SCANCODE_SLASH;     // VK_OEM_2
    case 0xc0: return SDL_SCANCODE_GRAVE;     // VK_OEM_3
    case 0xdb: return SDL_SCANCODE_LEFTBRACKET;  // VK_OEM_4
    case 0xdc: return SDL_SCANCODE_BACKSLASH;    // VK_OEM_5
    case 0xdd: return SDL_SCANCODE_RIGHTBRACKET; // VK_OEM_6
    case 0xde: return SDL_SCANCODE_APOSTROPHE;   // VK_OEM_7
    default: return SDL_SCANCODE_UNKNOWN;
    }
}

} // namespace oac::app

namespace oac::app {

int virtualKeyFromScancode(SDL_Scancode sc) {
    if (sc == SDL_SCANCODE_UNKNOWN) return 0;
    for (int vk = 1; vk < 256; ++vk) {
        if (scancodeFromVirtualKey(vk) == sc) return vk;
    }
    return 0;
}

} // namespace oac::app
