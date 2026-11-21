#include "ui/gui.h"

namespace oac::ui {

GUI::GUI(const std::filesystem::path& root, TextureStore& textures) : textures_(textures) {
    skin_ = config::Ini::load((root / "content" / "gui" / "skin.ini").string());
}

GUI::~GUI() {
    for (Control* c : controls_) delete c;
}

Color GUI::getSkinColor(const std::string& section, const std::string& key) const {
    // getFloat4, then one MULPS by 0.003921568859 (0x1404f3780, 1/255 in
    // all four lanes). A missing file reads as all zero.
    std::array<float, 4> v{0.0f, 0.0f, 0.0f, 0.0f};
    if (skin_) {
        if (const auto f = skin_->getFloat4(section, key)) v = *f;
    }
    const float k = 0.00392156886f;
    return {v[0] * k, v[1] * k, v[2] * k, v[3] * k};
}

void GUI::addControl(Control* c) { controls_.push_back(c); }

void GUI::render(float dt, DrawList& out) {
    // render (0x140254c10): depth off, alpha blend, every visible control;
    // the taskbar (not ported) after them.
    if (!isActive) return;
    for (Control* c : controls_) {
        if (c->isVisible()) c->render(dt, out);
    }
}

void GUI::onMouseDown(const MouseEvent& e) {
    // capturedForm cleared, the taskbar's onMouseDown, then every control's
    // (each checks its own visibility).
    for (Control* c : controls_) c->onMouseDown(e);
}

void GUI::onMouseMove(const MouseEvent& e) {
    // Without a captured form: the taskbar's, every control's, then
    // mousePos = the point.
    for (Control* c : controls_) c->onMouseMove(e);
    mousePosX = static_cast<float>(e.x);
    mousePosY = static_cast<float>(e.y);
}

void GUI::onMouseUp(const MouseEvent& e) {
    // The captured form put back, the taskbar's, every control's.
    for (Control* c : controls_) c->onMouseUp(e);
}

} // namespace oac::ui
