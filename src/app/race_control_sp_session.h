#pragma once

// RaceControlSPSession (acs.pdb, 0x1a8 bytes): the SESSION CONTROL panel of
// the offline race control screen — restart, skip, exit.
// docs/functions/acs.md, "The race control screen".

#include "race_control_state.h"
#include "ui/active_button.h"
#include "ui/gui.h"

namespace oac::app {

class RaceControlSPSession : public ui::Control {
public:
    // RaceControlSPSession::RaceControlSPSession (0x1400b7e90).
    RaceControlSPSession(ui::GUI* gui, const RaceControlState* state);
    // render (0x1400b8870).
    void render(float dt, ui::DrawList& out) override;

    ui::Font titleFont{ui::FontType::Monospaced, 14.0f, true, true}; // 0x178: Font(eFontMonospaced, 14, italic, bold)
    ui::Font controlFont{ui::FontType::Proportional, 20.0f};          // Control::font (0x90): Font(eFontProportional, 20 (0x41a00000))
    ui::ActiveButton* butRestart = nullptr; // 0x188
    ui::ActiveButton* butSkip = nullptr;    // 0x190
    ui::ActiveButton* butExit = nullptr;    // 0x198
    const RaceControlState* state;          // 0x1a0 sim — not used yet (the clicks)
};

} // namespace oac::app
