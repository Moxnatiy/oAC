#include "window_mouse.h"

#include <cmath>

namespace oac::app {

std::optional<ui::MouseEvent> toKglMouse(const WindowMouse& m, float scaleX, float scaleY, bool cursorShowing) {
    ui::MouseEvent e;
    e.x = static_cast<int>(std::floor(m.x * scaleX));
    e.y = static_cast<int>(std::floor(m.y * scaleY));
    switch (m.kind) {
    case WindowMouseKind::Move:
        e.button = ui::MouseButton::Unknown;
        return e;
    case WindowMouseKind::Down:
        if (!cursorShowing) return std::nullopt;
        if (m.sdlButton == 1) e.button = ui::MouseButton::Left;
        else if (m.sdlButton == 3) e.button = ui::MouseButton::Right;
        else if (m.sdlButton == 2) e.button = ui::MouseButton::Middle;
        else return std::nullopt;
        return e;
    case WindowMouseKind::Up:
        if (m.sdlButton == 1) e.button = ui::MouseButton::Left;
        else if (m.sdlButton == 3) e.button = ui::MouseButton::Middle;
        else if (m.sdlButton == 2) e.button = ui::MouseButton::Right;
        else return std::nullopt;
        return e;
    }
    return std::nullopt;
}

} // namespace oac::app
