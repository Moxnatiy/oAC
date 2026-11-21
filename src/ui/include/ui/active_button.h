#pragma once

// ksgui::ActiveButton (acs.pdb, 0x240 bytes): an icon button with ON/OFF
// textures and a selected state (docs/functions/ksGUI.md).

#include "ui/control.h"

namespace oac::ui {

// ksgui::eActiveButtonStates: eABUnselected 0, eABSelected 1, eABRollOver 2.
enum class ActiveButtonState { Unselected = 0, Selected = 1, RollOver = 2 };

class ActiveButton : public Control {
public:
    // ActiveButton::ActiveButton(name, gui) (0x14024b160).
    ActiveButton(std::string name, GUI* gui);

    void render(float dt, DrawList& out) override;
    // onMouseMove (0x14024b470): RollOver while the point is strictly inside
    // the world rect (and highlightOnCursorOver), else Unselected; the
    // children are not visited.
    void onMouseMove(const MouseEvent& e) override;
    // onVisibleChanged (0x14024b500): status back to Unselected (the
    // children are not visited).
    void onVisibleChanged(bool visible) override;
    // setText (0x14024baa0): the button's own text, not Control's.
    void setText(const std::string& text) override { activeButtonText = text; }
    // setMultipleTexture (0x14024b2f0): <prefix>_ON.png and _OFF.png.
    void setMultipleTexture(const std::string& prefix);

    float textCoordX = 0.0f, textCoordY = 0.0f;                 // 0x178
    Color unselectedColor{0.600000024f, 0.600000024f, 0.600000024f, 1.0f}; // 0x180 (0x3f19999a)
    Color selectedColor{0.741100013f, 0.0f, 0.0f, 1.0f};         // 0x190 (0x3f3db8bb)
    Color rollOnColor{1.0f, 1.0f, 1.0f, 1.0f};                   // 0x1a0
    Color inactiveColor{0.699999988f, 0.699999988f, 0.699999988f, 1.0f}; // 0x1b0 (0x3f333333)
    ActiveButtonState status = ActiveButtonState::Unselected;     // 0x1c0
    bool blanked = false;                                         // 0x1c4
    bool highlightOnCursorOver = true;                            // 0x1c5
    bool isActive = true;                                         // 0x1c6
    std::string activeButtonText;                                 // 0x1c8
    bool selected = false;                                        // 0x1e8
    bool usingMultipleTextures = false;                           // 0x1e9
    ActiveButtonState oldStatus = ActiveButtonState::Unselected;  // 0x1ec — not used yet
    Texture textureOn;                                            // 0x1f0
    Texture textureOff;                                           // 0x218
    // Its `font` (Control 0x90): Font(eFontProportional, 10) (0x41200000);
    // `size` is Font::scale (Font +0x0), which ESCMenu writes directly.
    Font ownFont{FontType::Proportional, 10.0f};
};

} // namespace oac::ui
