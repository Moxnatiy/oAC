#include "ui/control.h"

#include "ui/gui.h"

namespace oac::ui {

Control::Control(std::string name, GUI* gui) : gui_(gui), name_(std::move(name)) {
    // The skin's [CONTROL] colours (0x140244150); `font` taken from the GUI
    // and then reset, so render falls back to the GUI's.
    backColor = gui->getSkinColor("CONTROL", "BACK");
    borderColor = gui->getSkinColor("CONTROL", "BORDER");
    foreColor = gui->getSkinColor("CONTROL", "FORE");
}

Control::~Control() {
    for (Control* c : controls_) delete c;
}

void Control::addControl(Control* c) {
    controls_.push_back(c);
    c->parent_ = this;
}

void Control::setVisible(bool v) {
    // setVisible (0x1402451a0): only a change calls onVisibleChanged.
    if (visible_ == v) return;
    visible_ = v;
    onVisibleChanged(v);
}

void Control::onVisibleChanged(bool visible) {
    // onVisibleChanged (0x140035ff0): every child's, visible or not.
    for (Control* c : controls_) c->onVisibleChanged(visible);
}

void Control::click(int x, int y) {
    const OnControlClicked ev{this, x, y};
    for (const auto& h : evClicked_) h(ev);
}

bool Control::hitTest(int x, int y) const {
    // hitTest (0x140244730): local coordinates inside [0, width] × [0,
    // height], the ints compared as floats.
    return x > -1 && static_cast<float>(x) <= rect_.right - rect_.left && y > -1 &&
           static_cast<float>(y) <= rect_.bottom - rect_.top;
}

void Control::worldToLocal(float x, float y, float& lx, float& ly) const {
    // worldToLocal (0x1402452b0): minus this rect's left/top, then the
    // parent's worldToLocal of that.
    lx = x - rect_.left;
    ly = y - rect_.top;
    if (parent_ != nullptr) parent_->worldToLocal(lx, ly, lx, ly);
}

bool Control::onMouseDown(const MouseEvent& e) {
    // onMouseDown (0x140244890): every visible child gets it first (all of
    // them: a child that takes it does not stop the others); then, when the
    // point falls inside this control, evClicked fires with the local point
    // (truncated to int) and isMouseDown is set.
    if (!visible_) return false;
    for (Control* c : controls_) {
        if (c->visible_) c->onMouseDown(e);
    }
    float lx = 0.0f, ly = 0.0f;
    worldToLocal(static_cast<float>(e.x), static_cast<float>(e.y), lx, ly);
    if (!hitTest(static_cast<int>(lx), static_cast<int>(ly))) return false;
    click(static_cast<int>(lx), static_cast<int>(ly));
    isMouseDown = true;
    return true;
}

void Control::onMouseMove(const MouseEvent& e) {
    // onMouseMove (0x1402449b0): with `highlight`, isHighlight = the point
    // inside; then every visible child.
    if (!visible_) return;
    if (highlight) {
        float lx = 0.0f, ly = 0.0f;
        worldToLocal(static_cast<float>(e.x), static_cast<float>(e.y), lx, ly);
        isHighlight = hitTest(static_cast<int>(lx), static_cast<int>(ly));
    }
    for (Control* c : controls_) {
        if (c->visible_) c->onMouseMove(e);
    }
}

void Control::onMouseUp(const MouseEvent& e) {
    // onMouseUp (0x140244a90): isMouseDown cleared, every child (visible or
    // not) gets it.
    isMouseDown = false;
    for (Control* c : controls_) c->onMouseUp(e);
}

void Control::setPosition(float x, float y) {
    // setPosition (0x1402450a0): the size kept; rectBase taken while its
    // left and top are both 0.
    const float right = rect_.right - rect_.left + x;
    const float bottom = rect_.bottom - rect_.top + y;
    rect_.top = y;
    rect_.right = right;
    rect_.bottom = bottom;
    rect_.left = x;
    if (rectBase.left == 0.0f && rectBase.top == 0.0f) {
        rectBase.left = x;
        rectBase.top = y;
        rectBase.right = right;
        rectBase.bottom = bottom;
    }
}

void Control::setSize(float w, float h) {
    // setSize (0x140245120).
    const float left = rect_.left, top = rect_.top;
    const float right = left + w, bottom = top + h;
    rect_.right = right;
    rect_.bottom = bottom;
    if ((rectBase.right == 0.0f && rectBase.bottom == 0.0f) ||
        (rectBase.right == rectBase.left && rectBase.top == rectBase.bottom)) {
        rectBase.right = right;
        rectBase.bottom = bottom;
        rectBase.left = left;
        rectBase.top = top;
    }
}

void Control::getWorldRect(Rect& r) const {
    // getWorldRect (0x1402446c0): bottom, top, left, right in that order.
    if (parent_ == nullptr) return;
    r.bottom += parent_->rect_.top;
    r.top += parent_->rect_.top;
    r.left += parent_->rect_.left;
    r.right += parent_->rect_.left;
    parent_->getWorldRect(r);
}

void Control::render(float dt, DrawList& out) {
    // render (0x140244b80). stepRepeatInterval (the held-click repeat) is
    // not ported.
    (void)dt;
    const Font& f = font != nullptr ? *font : gui_->font();
    Rect w = rect_;
    getWorldRect(w);
    if (drawBackground) {
        DrawCmd q;
        q.color = backColor;
        q.x0 = w.left, q.y0 = w.top, q.x1 = w.right, q.y1 = w.bottom;
        out.push_back(q);
    }
    if (backTexture.id >= 0) {
        DrawCmd q;
        q.color = backTextureColor;
        q.x0 = w.left, q.y0 = w.top, q.x1 = w.right, q.y1 = w.bottom;
        q.texture = backTexture.id;
        out.push_back(q);
    }
    if (drawBorder) {
        // One eLinesStrip: (l,t) (l,b) (r,b) (r,t) (l,t).
        DrawCmd l;
        l.kind = DrawCmd::Kind::LineStrip;
        l.color = borderColor;
        l.strip = {w.left, w.top, w.left, w.bottom, w.right, w.bottom, w.right, w.top, w.left, w.top};
        out.push_back(std::move(l));
    }
    if (!text_.empty()) {
        // x: left, right, or the middle (0x3f000000).
        const float x = fontAlign == Align::Left ? w.left : fontAlign == Align::Right ? w.right : (w.right - w.left) * 0.5f + w.left;
        out.push_back(blitString(f, x, w.top, text_, fontScale, fontAlign, (highlight && isHighlight) ? highlightTextColor : foreColor));
    }
    for (Control* c : controls_) {
        if (c->visible_) c->render(dt, out);
    }
}

} // namespace oac::ui
