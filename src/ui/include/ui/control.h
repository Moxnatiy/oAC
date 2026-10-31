#pragma once

// ksgui::Control (acs.pdb, 0x178 bytes): the base of every GUI element.
// The behaviour is in docs/functions/ksGUI.md. Every field of the layout is
// here; those the ported code does not use yet say so.

#include "ui/draw_list.h"

#include <functional>
#include <string>
#include <vector>

namespace oac::ui {

class GUI;

// ksgui::ksRect: left, right, top, bottom (offsets 0x0, 0x4, 0x8, 0xc).
struct Rect {
    float left = 0.0f, right = 0.0f, top = 0.0f, bottom = 0.0f;
};

// Texture (KunosSim): a loaded image's handle and its file name.
struct Texture {
    int id = -1; // the gfx side's handle; −1 = none (`kid` null)
    int width = 0, height = 0;
    std::string fileName;
};

struct Font {
    FontType type = FontType::Proportional;
    float size = 0.0f;
};

class Control {
public:
    // Control::Control(name, gui) (0x140244150).
    Control(std::string name, GUI* gui);
    virtual ~Control();
    Control(const Control&) = delete;
    Control& operator=(const Control&) = delete;

    // addControl (0x140244690): appended, its parent set. Takes ownership
    // (the original never frees its children either way; ours do).
    virtual void addControl(Control* c);
    virtual void render(float dt, DrawList& out);
    // getWorldRect (0x1402446c0): every ancestor's left/top added.
    virtual void getWorldRect(Rect& r) const;
    virtual void setSize(float w, float h);
    virtual void onVisibleChanged(bool visible);
    virtual void setText(const std::string& text) { text_ = text; }

    void setVisible(bool v);
    bool isVisible() const { return visible_; }
    void setPosition(float x, float y);
    float getWidth() const { return rect_.right - rect_.left; }
    float getHeight() const { return rect_.bottom - rect_.top; }
    const Rect& rect() const { return rect_; }
    const std::string& name() const { return name_; }
    const std::string& text() const { return text_; }
    Control* parent() const { return parent_; }
    const std::vector<Control*>& controls() const { return controls_; }

    // evClicked's handlers, fired by `click()` (input is not ported: the
    // menu fires its own clicks, as the original does).
    void addClickHandler(std::function<void(Control*)> h) { evClicked_.push_back(std::move(h)); }
    void click();

    // Public, as the original's fields are reached from outside (ESCMenu
    // writes them directly).
    Color backColor;          // 0x38
    Color borderColor;        // 0x48
    Color foreColor;          // 0x58
    Color highlightTextColor; // 0x68
    bool highlight = false;   // 0x78
    Color backTextureColor{1.0f, 1.0f, 1.0f, 1.0f}; // 0x7c
    const Font* font = nullptr;                     // 0x90, null = the GUI's
    Align fontAlign = Align::Center;                // 0xc0
    void* tag = nullptr;                            // 0xe0
    Texture backTexture;                            // 0xe8
    bool drawBorder = true;                         // 0x110
    bool drawBackground = true;                     // 0x111
    float repeatInterval = 0.0f;                    // 0x114 — not used yet
    float fontScale = 1.0f;                         // 0x118
    bool isHighlight = false;                       // 0x140
    bool isMouseDown = false;                       // 0x151 — not used yet
    float intervalCounter = 0.0f;                   // 0x154 — not used yet
    bool isRepeating = false;                       // 0x158 — not used yet
    float scaleMult = 1.0f;                         // 0x15c — not used yet
    Rect rectBase;                                  // 0x168

protected:
    GUI* gui_ = nullptr;                           // 0x148
    std::string name_;                             // 0x8
    Rect rect_;                                    // 0x28
    std::vector<Control*> controls_;               // 0xa0
    Control* parent_ = nullptr;                    // 0xb8
    std::vector<std::function<void(Control*)>> evClicked_; // 0xc8
    std::string text_;                             // 0x120
    bool visible_ = true;                          // 0x150
};

} // namespace oac::ui
