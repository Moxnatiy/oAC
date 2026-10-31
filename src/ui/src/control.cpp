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

void Control::onVisibleChanged(bool) {}

void Control::click() {
    for (const auto& h : evClicked_) h(this);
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
        // The line strip (l,t) (l,b) (r,b) (r,t) (l,t).
        const float xs[5] = {w.left, w.left, w.right, w.right, w.left};
        const float ys[5] = {w.top, w.bottom, w.bottom, w.top, w.top};
        for (int i = 0; i < 4; ++i) {
            DrawCmd l;
            l.kind = DrawCmd::Kind::Line;
            l.color = borderColor;
            l.x0 = xs[i], l.y0 = ys[i], l.x1 = xs[i + 1], l.y1 = ys[i + 1];
            out.push_back(l);
        }
    }
    if (!text_.empty()) {
        DrawCmd t;
        t.kind = DrawCmd::Kind::Text;
        t.color = (highlight && isHighlight) ? highlightTextColor : foreColor;
        t.text = text_;
        t.font = f.type;
        t.size = f.size * fontScale;
        t.align = fontAlign;
        // x: left, right, or the middle (0x3f000000).
        t.x0 = fontAlign == Align::Left ? w.left : fontAlign == Align::Right ? w.right : (w.right - w.left) * 0.5f + w.left;
        t.y0 = w.top;
        out.push_back(t);
    }
    for (Control* c : controls_) {
        if (c->visible_) c->render(dt, out);
    }
}

} // namespace oac::ui
