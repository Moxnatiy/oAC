#pragma once

// The window's mouse as the original hands it to the GUI: WndProc
// (0x140030940) takes WM_MOUSEMOVE, WM_[LRM]BUTTONDOWN/UP with the client
// pixel; RenderWindow's onMouseDown (0x1401fdb10), onMouseMove
// (0x1401fdbc0) and onMouseUp (0x1401fdc30) fire its events, which
// GUI::attachToRenderWindowEvents (0x140252eb0) passes to the GUI.

#include "ui/control.h"

#include <optional>

namespace oac::app {

enum class WindowMouseKind { Move, Down, Up };

struct WindowMouse {
    WindowMouseKind kind = WindowMouseKind::Move;
    float x = 0.0f, y = 0.0f; // the window's coordinates (SDL's points)
    int sdlButton = 0;        // SDL_BUTTON_LEFT 1, MIDDLE 2, RIGHT 3
};

// The event the GUI gets, or nothing:
//  * the point: the window's coordinates times `scale` (window points to
//    the video settings' pixels — the original's client pixels), truncated
//    to ints as WM_* carries them;
//  * a press while the cursor is not showing is dropped (onMouseDown with
//    RenderWindow::disableEventsWithMouseHidden, true from the ctor:
//    GetCursorInfo's flags must be CURSOR_SHOWING);
//  * buttons: a press left → Left, right → Right, middle → Middle; a
//    release left → Left, right → Middle, middle → Right (WndProc's
//    WM_RBUTTONUP → 1, WM_MBUTTONUP → 2, sic); other buttons do not reach
//    the window procedure's cases;
//  * a move carries Unknown.
std::optional<ui::MouseEvent> toKglMouse(const WindowMouse& m, float scaleX, float scaleY, bool cursorShowing);

} // namespace oac::app
