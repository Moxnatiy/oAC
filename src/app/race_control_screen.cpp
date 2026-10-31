#include "race_control_screen.h"

#include "race_control_colors.h"
#include "ui/translate.h"

namespace oac::app {

RaceControlScreen::RaceControlScreen(ui::GUI* gui, ui::TextureStore& textures, const RaceControlState* state)
    : ui::Control("RACE_CONTROL_SCREEN", gui), state_(state) {
    // RaceControlScreen::RaceControlScreen (0x1400b2370). SESSION
    // INFORMATION at (20, 55), 290 × 203 (0x41a00000, 0x425c0000,
    // 0x43910000, 0x434b0000), no border or background.
    sessionInfo = new RaceControlSessionInfo(gui, textures, state);
    sessionInfo->setPosition(20.0f, 55.0f);
    sessionInfo->setSize(290.0f, 203.0f);
    sessionInfo->drawBorder = false;
    sessionInfo->drawBackground = false;
    addControl(sessionInfo);
    if (!state->online) {
        // Offline: SESSION CONTROL 15 (0x41700000) below it, 290 × 100
        // (0x42c80000), backColor 0x1404b9910 = (0.12, 0.12, 0.12, 0.8),
        // no border (only the byte at +0x110: the background stays).
        spSession = new RaceControlSPSession(gui, state);
        spSession->setPosition(20.0f, sessionInfo->rect().bottom + 15.0f);
        spSession->setSize(290.0f, 100.0f);
        spSession->backColor = {0.119999997f, 0.119999997f, 0.119999997f, 0.800000012f};
        spSession->drawBorder = false;
        addControl(spSession);
        // ACStandardLeaderboard(sim, rows, false) at (325, 55), 780 wide,
        // rows · 30.5 + 20 high, rows = min(cars, (int)((H − 200) ·
        // 0.0327868834)), showModeButtons — not ported.
    }
    // Online: RaceControlSessionServer, RaceControlVoting, ACChat and a
    // ten-row leaderboard at (325, 55) — not ported.
}

std::string RaceControlScreen::tabText(int i) const {
    // render's loop body: the name in capitals through acTranslate; "x2"
    // for a race with inverted grid positions (online only: 0 offline);
    // " "; a lap race "<laps>L", anything else its duration ·
    // 60000 (0x476a6000) through timeToWString(·, true, false). The online
    // extras ("+" for an extra lap, the pit window) are not ported.
    const Session& s = state_->sessions[static_cast<std::size_t>(i)];
    std::string t = ui::acTranslate(toUpperC(s.name)) + " ";
    if (s.sessionType == SessionType::Race && !s.isTimedRace) return t + std::to_string(s.laps) + "L";
    return t + timeToWString(static_cast<int>(s.durationMinutes * 60000.0f), true, false);
}

void RaceControlScreen::render(float dt, ui::DrawList& out) {
    // render (0x1400b29c0): Control::render, then the tabs from (20, 8)
    // (0x41a00000, 0x41000000): each 290 × 32 (0x43910000, 0x42000000),
    // the current session's in colTitleBar, the others in colDarkBar, the
    // text centred at 145 (0x43110000) in the title font (white), the next
    // tab 308 (0x439a0000) to the right.
    ui::Control::render(dt, out);
    ui::Rect r{0.0f, 1.0f, 0.0f, 1.0f};
    getWorldRect(r);
    float x = r.left + rect_.left + 20.0f;
    const float y = r.top + rect_.top + 8.0f;
    const int count = static_cast<int>(state_->sessions.size());
    for (int i = 0; i < count; ++i) {
        out.push_back(ui::quadCmd(x, y, 290.0f, 32.0f, i == state_->currentSessionIndex ? colTitleBar : colDarkBar));
        out.push_back(ui::blitString(titleFont, x + 145.0f, y, tabText(i), 1.0f, ui::Align::Center, ui::Color{1.0f, 1.0f, 1.0f, 1.0f}));
        x += 308.0f;
    }
}

} // namespace oac::app
