#pragma once

// RaceControlScreen (acs.pdb, 0x1b8 bytes): the ESC menu's race control
// page — a tab per session along the top, SESSION INFORMATION, SESSION
// CONTROL (offline) and the leaderboard. docs/functions/acs.md, "The race
// control screen". Ported: the offline layout, the tabs, the two panels.
// Not ported: the leaderboard (ACStandardLeaderboard), the online panels
// (RaceControlSessionServer, RaceControlVoting, ACChat).

#include "race_control_session_info.h"
#include "race_control_sp_session.h"

namespace oac::app {

class RaceControlScreen : public ui::Control {
public:
    // RaceControlScreen::RaceControlScreen (0x1400b2370).
    RaceControlScreen(ui::GUI* gui, ui::TextureStore& textures, const RaceControlState* state);
    // render (0x1400b29c0).
    void render(float dt, ui::DrawList& out) override;

    // The text of session i's tab, as render builds it.
    std::string tabText(int i) const;

    ui::Font titleFont{ui::FontType::Monospaced, 25.0f, true, true}; // 0x188: Font(eFontMonospaced, 25 (0x41c80000), italic, bold)
    RaceControlSessionInfo* sessionInfo = nullptr;                    // 0x1a8
    RaceControlSPSession* spSession = nullptr; // not a field of the original (it keeps no pointer to it)
    // 0x178 chat, 0x198 voting, 0x1a0 leaderboard, 0x1b0 serverInfo — not ported.

private:
    const RaceControlState* state_; // 0x180 sim
};

} // namespace oac::app
