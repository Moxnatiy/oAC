#pragma once

// ESCMenu (acs.exe; acs.pdb 0x260 bytes): the column of icons on the left
// with its screens — what the original shows after loading
// (docs/functions/acs.md, "The ESC menu after loading"). Ported: the column
// (background, line, logo, the buttons and their selection), the race
// control button's click, the race control screen (offline). The other
// screens (SetupScreen, ComparativeTelemetry, EscMenuTimeTable) are empty
// placeholder controls; the online texts are not ported.

#include "race_control_screen.h"
#include "ui/active_button.h"
#include "ui/gui.h"

namespace oac::app {

// CarPhysicsState::setupState (values as acs.pdb names them).
enum class CarSetupState { UnKnown, Legal, Illegal };

class EscMenu : public ui::Control {
public:
    struct Inputs {
        int screenWidth = 0, screenHeight = 0; // videoSettings width, height
        bool fixedSetup = false;               // race.ini [RACE] FIXED_SETUP
        bool online = false;                   // sim->client
        float escMenuFadeMS = 0.0f;            // system/cfg/fades.ini [ESC_MENU_FADE] MS
        const RaceControlState* raceControl = nullptr; // what the race control screen reads (not null)
        std::function<void()> shutdown;                // Game::shutdown (the exit button)
        std::function<void()> startGame;               // Sim::startGame (the drive button)
    };
    EscMenu(ui::GUI* gui, const Inputs& in);

    void render(float dt, ui::DrawList& out) override;
    void onVisibleChanged(bool visible) override;

    // selectButton (0x1400ff220).
    void selectButton(ui::ActiveButton* b);
    // setRaceControlScreen (0x1400ff2b0).
    void setRaceControlScreen();

    // Car 0's setup state, read by render; who sets it is not read — the
    // capture of the original after loading shows the Drive icon (Legal).
    CarSetupState setupState = CarSetupState::Legal;

    ui::ActiveButton* butDrive = nullptr;
    ui::ActiveButton* butDriveFake = nullptr;
    ui::ActiveButton* butSetup = nullptr;
    ui::ActiveButton* butTime = nullptr;
    ui::ActiveButton* butComparativeTelemetry = nullptr;
    ui::ActiveButton* butRaceControl = nullptr;
    ui::ActiveButton* butExit = nullptr;
    ui::ActiveButton* lastSelected = nullptr;
    RaceControlScreen* raceControl = nullptr;
    ui::Control* comparativeTelemetry = nullptr; // a placeholder (ComparativeTelemetry not read)
    ui::Control* timeTable = nullptr;            // a placeholder (EscMenuTimeTable not read)
    float fadeTime = 0.0f; // 0x1b4: ESC_MENU_FADE · 0.001 — Sim::startGame's fade time
    bool showLeaderboard = false;  // 0x1b0: set by startGame's lambda; its reader (the menu's leaderboard) not ported
    bool driveMenuPressed = false; // 0x1b1: the first drive; then the previous session's user camera (not ported)

private:
    ui::ActiveButton* addButton(const std::string& name, float y);

    Inputs in_;
    float width_ = 100.0f;     // 0x1c8
    ui::Texture acLogo_;       // 0x1d0
    ui::Font menuFont_{ui::FontType::Monospaced, 20.0f}; // Font(eFontMonospaced, 20) (0x41a00000)
};

} // namespace oac::app
