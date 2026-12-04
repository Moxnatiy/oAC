#include "ksgame/keyboard_manager.h"

namespace oac::ksgame {

void KeyboardManager::onKeyDownEvent(const OnKeyEvent& e) {
    if (focusListener) focusListener->onKeyDown(e);
    const std::size_t n = listeners.size();
    for (std::size_t i = 0; i < n; ++i) listeners[i]->onKeyDown(e);
}

void KeyboardManager::onKeyPressEvent(const OnKeyCharEvent& e) {
    if (focusListener) focusListener->onKeyChar(e.key);
    const std::size_t n = listeners.size();
    for (std::size_t i = 0; i < n; ++i) listeners[i]->onKeyChar(e.key);
}

} // namespace oac::ksgame
