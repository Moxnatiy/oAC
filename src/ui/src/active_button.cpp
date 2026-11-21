#include "ui/active_button.h"

#include "ui/gui.h"

#include <cstdio>

namespace oac::ui {

ActiveButton::ActiveButton(std::string name, GUI* gui) : Control(std::move(name), gui) {
    // The ctor (0x14024b160): its own font, the text the name then "", the
    // word at +0x110 (drawBorder, drawBackground) 0.
    font = &ownFont;
    activeButtonText.clear();
    drawBorder = false;
    drawBackground = false;
}

void ActiveButton::setMultipleTexture(const std::string& prefix) {
    const std::string on = prefix + "_ON.png";
    const std::string off = prefix + "_OFF.png";
    const bool haveOn = gui_->textures().exists(on);
    const bool haveOff = gui_->textures().exists(off);
    if (haveOn && haveOff) {
        usingMultipleTextures = true;
        textureOff = gui_->textures().get(off);
        textureOn = gui_->textures().get(on);
        return;
    }
    usingMultipleTextures = false;
    if (!haveOn) std::printf("ActiveButton :: COULD NOT FIND :: %s\n", on.c_str());
    if (!haveOff) std::printf("ActiveButton :: COULD NOT FIND :: %s\n", off.c_str());
    textureOff = gui_->textures().get("content/gui/icons/default_icon_OFF.png");
    textureOn = gui_->textures().get("content/gui/icons/default_icon_ON.png");
}

void ActiveButton::onMouseMove(const MouseEvent& e) {
    // onMouseMove (0x14024b470): the world rect; left < x < right and top <
    // y < bottom, the ints compared as floats.
    Rect w = rect_;
    getWorldRect(w);
    const float x = static_cast<float>(e.x), y = static_cast<float>(e.y);
    status = (highlightOnCursorOver && w.left < x && y < w.bottom && x < w.right && w.top < y) ? ActiveButtonState::RollOver
                                                                                               : ActiveButtonState::Unselected;
}

void ActiveButton::onVisibleChanged(bool) {
    status = ActiveButtonState::Unselected;
}

void ActiveButton::render(float dt, DrawList& out) {
    // render (0x14024b510).
    Control::render(dt, out);
    Rect w = rect_;
    getWorldRect(w);
    DrawCmd q;
    q.x0 = w.left, q.y0 = w.top, q.x1 = w.right, q.y1 = w.bottom;
    // The renderer's colour carries over from before when no case sets it;
    // here that is white (the previous colour is not tracked).
    Color c{1.0f, 1.0f, 1.0f, 1.0f};
    if (!usingMultipleTextures) {
        if (!isActive) c = inactiveColor;
        else if (selected) c = selectedColor;
        else if (status == ActiveButtonState::Unselected) c = unselectedColor;
        else if (status == ActiveButtonState::RollOver) c = rollOnColor;
    }
    const Texture* t = nullptr;
    if (usingMultipleTextures) {
        if (!isActive) {
            c = inactiveColor;
            t = &textureOff;
        } else {
            c = {1.0f, 1.0f, 1.0f, 1.0f};
            t = (selected || status == ActiveButtonState::RollOver) ? &textureOn : &textureOff;
        }
    } else if (backTexture.id >= 0) {
        t = &backTexture;
    }
    q.color = c;
    q.texture = t != nullptr ? t->id : -1;
    out.push_back(q);

    if (!activeButtonText.empty()) {
        const Font& f = font != nullptr ? *font : gui_->font();
        out.push_back(blitString(f, (w.right - w.left) * 0.5f + w.left + textCoordX, w.top + textCoordY, activeButtonText, fontScale,
                                 fontAlign, blanked ? Color{0.5f, 0.5f, 0.5f, 0.5f} : Color{1.0f, 1.0f, 1.0f, 1.0f}));
    }
}

} // namespace oac::ui
