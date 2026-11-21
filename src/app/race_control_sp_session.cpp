#include "race_control_sp_session.h"

#include "race_control_colors.h"
#include "ui/translate.h"

namespace oac::app {

RaceControlSPSession::RaceControlSPSession(ui::GUI* gui, const RaceControlState* state)
    : ui::Control("RACE_CONTROL_SESSION", gui), state(state) {
    // RaceControlSPSession::RaceControlSPSession (0x1400b7e90): 620 × 200
    // (0x441b0000, 0x43480000) — RaceControlScreen resizes it — the title
    // font, the control's own font (white).
    setSize(620.0f, 200.0f);
    font = &controlFont;

    // A button: its name, the icon prefix, the translated text; 40 × 40
    // (0x42200000) at y 30 (0x41f00000), the text under the icon
    // (textCoord = (0, right − left)).
    auto addButton = [&](const char* name, const char* icon, const char* text, float x) {
        auto* b = new ui::ActiveButton(name, gui);
        b->setMultipleTexture(icon);
        b->setText(ui::acTranslate(text));
        b->setPosition(x, 30.0f);
        b->setSize(40.0f, 40.0f);
        b->textCoordX = 0.0f;
        b->textCoordY = b->rect().right - b->rect().left;
        addControl(b);
        return b;
    };
    // The names are the original's (the vote buttons' names, reused). The
    // clicks: lambda 2800876d (0x1400b87e0) RaceManager::
    // restartCurrentSession, 209ecef5 (0x1400b87c0) skipCurrentSession,
    // 1b9330ea (0x1400b87a0) the game's shutdown — each added before
    // addControl.
    butRestart = addButton("BUT_VOTE_NEXT_SESSION", "content/gui/raceControl/restart_icon", "Restart Session", 45.0f); // 0x42340000
    butSkip = addButton("BUT_VOTE_RESTART_SESSION", "content/gui/raceControl/skip_icon", "Skip Session", 130.0f);     // 0x43020000
    butExit = addButton("BUT_VOTE_YES", "content/gui/raceControl/vote_no", "Exit", 215.0f);                           // 0x43570000
    butRestart->addClickHandler([this](const ui::OnControlClicked&) {
        if (this->state->restartCurrentSession) this->state->restartCurrentSession();
    });
    butSkip->addClickHandler([this](const ui::OnControlClicked&) {
        if (this->state->skipCurrentSession) this->state->skipCurrentSession();
    });
    butExit->addClickHandler([this](const ui::OnControlClicked&) {
        if (this->state->shutdown) this->state->shutdown();
    });
}

void RaceControlSPSession::render(float dt, ui::DrawList& out) {
    // render (0x1400b8870): Control::render (the background, the buttons),
    // then the title bar, 20 high, and its text at (10, 1).
    ui::Control::render(dt, out);
    ui::Rect r{0.0f, 1.0f, 0.0f, 1.0f};
    getWorldRect(r);
    const float x = r.left + rect_.left;
    const float y = r.top + rect_.top;
    out.push_back(ui::quadCmd(x, y, rect_.right - rect_.left, 20.0f, colTitleBar));
    out.push_back(ui::blitString(titleFont, x + 10.0f, y + 1.0f, ui::acTranslate("SESSION CONTROL"), 1.0f, ui::Align::Left,
                                 ui::Color{1.0f, 1.0f, 1.0f, 1.0f}));
}

} // namespace oac::app
