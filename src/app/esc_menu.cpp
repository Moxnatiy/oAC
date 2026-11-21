#include "esc_menu.h"

namespace oac::app {

EscMenu::EscMenu(ui::GUI* gui, const Inputs& in) : ui::Control("ESCMenu", gui), in_(in) {
    // ESCMenu::ESCMenu (0x1400fcb40).
    font = &menuFont_;
    width_ = 100.0f;
    setSize(100.0f, static_cast<float>(in.screenHeight)); // 0x42c80000
    drawBorder = false;  // the word at +0x110 (0x1400fcd8f)
    drawBackground = false;
    setVisible(false);
    acLogo_ = gui->textures().get("content/gui/logo_esc_menu.png");

    // SetupScreen(sim): not ported — an empty, hidden control in its place.
    auto* setupScreen = new ui::Control("SetupScreen", gui);
    setupScreen->drawBorder = false;
    setupScreen->drawBackground = false;
    setupScreen->setVisible(false);
    addControl(setupScreen);

    butDrive = addButton("drive", 125.0f); // 0x42fa0000
    butDriveFake = addButton("drive_VALIDATE", 125.0f);
    butDriveFake->textCoordX = 0.0f;
    butDriveFake->textCoordY = 10.0f;
    butDriveFake->ownFont.size = 12.0f; // Font::scale = 12 (0x41400000; 0x1400fcf3e)

    butSetup = addButton("setup", 225.0f); // 0x43610000
    butSetup->tag = setupScreen;
    if (in.fixedSetup) {
        butSetup->usingMultipleTextures = false;
        butSetup->rollOnColor = butSetup->unselectedColor;
        butSetup->backTexture = gui->textures().get("content/gui/inGameMenu/setup_OFF.png");
    }

    // lambda ac75fad7 (0x1400fd7e0): without FIXED_SETUP,
    // SetupScreen::switchVisibility (not read: the screen is a placeholder)
    // and the button selected; with it, the system message "Blocked" /
    // "Cannot modify setup for this session" (SystemMessage not ported).
    butSetup->addClickHandler([this](const ui::OnControlClicked& e) {
        if (!in_.fixedSetup) selectButton(static_cast<ui::ActiveButton*>(e.control));
    });

    butTime = addButton("time", 325.0f);                    // 0x43a28000
    butComparativeTelemetry = addButton("telemetry", 425.0f); // 0x43d48000
    // ComparativeTelemetry(sim) (not read): a hidden placeholder at
    // (rect.right + 10, 0), W − rect.right − 20 wide, drawing nothing.
    comparativeTelemetry = new ui::Control("ComparativeTelemetry", gui);
    comparativeTelemetry->drawBorder = false;
    comparativeTelemetry->drawBackground = false;
    addControl(comparativeTelemetry);
    comparativeTelemetry->setVisible(false);
    comparativeTelemetry->setPosition(rect_.right + 10.0f, 0.0f);
    comparativeTelemetry->setSize(static_cast<float>(in.screenWidth) - rect_.right - 20.0f, static_cast<float>(in.screenHeight));
    butComparativeTelemetry->tag = comparativeTelemetry;
    // lambda 28ffb82c (0x1400fd730): the form toggled, then selectButton's
    // body inlined.
    butComparativeTelemetry->addClickHandler([this](const ui::OnControlClicked& e) {
        comparativeTelemetry->setVisible(!comparativeTelemetry->isVisible());
        selectButton(static_cast<ui::ActiveButton*>(e.control));
    });

    butRaceControl = addButton("racecontrol", 525.0f); // 0x44034000
    // RaceControlScreen(sim) at (100, 0), W − 100 × H, hidden, no border or
    // background, as the ctor sets it.
    raceControl = new RaceControlScreen(gui, gui->textures(), in.raceControl);
    addControl(raceControl);
    butRaceControl->tag = raceControl;
    raceControl->setVisible(false);
    raceControl->setPosition(100.0f, 0.0f);
    raceControl->setSize(static_cast<float>(in.screenWidth - 100), static_cast<float>(in.screenHeight));
    raceControl->drawBorder = false;
    raceControl->drawBackground = false;
    // lambda ca532103 (0x1400fd910): the screen toggled, the button selected.
    butRaceControl->addClickHandler([this](const ui::OnControlClicked& e) {
        raceControl->setVisible(!raceControl->isVisible());
        selectButton(static_cast<ui::ActiveButton*>(e.control));
    });
    if (in.online) butRaceControl->click();

    // fades.ini [ESC_MENU_FADE] MS · 0.001f (0x3a83126f), read in the ctor.
    fadeTime = in.escMenuFadeMS * 0.00100000005f;
    // EscMenuTimeTable(sim) (not read): a hidden placeholder at (100, 0), W −
    // 100 × H, no border or background, as the ctor sets it.
    timeTable = new ui::Control("EscMenuTimeTable", gui);
    addControl(timeTable);
    timeTable->setVisible(false);
    timeTable->setPosition(100.0f, 0.0f);
    timeTable->setSize(static_cast<float>(in.screenWidth - 100), static_cast<float>(in.screenHeight));
    timeTable->drawBorder = false;
    timeTable->drawBackground = false;
    butTime->tag = timeTable;
    // lambda cac113e2 (0x1400fd9c0): the table's sessionID = the race
    // control's shown session (the leaderboard's: not ported), the table
    // toggled, then selectButton's body inlined.
    butTime->addClickHandler([this](const ui::OnControlClicked& e) {
        timeTable->setVisible(!timeTable->isVisible());
        selectButton(static_cast<ui::ActiveButton*>(e.control));
    });

    butExit = addButton("exit", 625.0f); // 0x441c4000
    // lambda c19fbd26 (0x1400fdc70): selectButton, then the game's shutdown
    // (Game::shutdown, vtable +0x8: isClosing).
    butExit->addClickHandler([this](const ui::OnControlClicked& e) {
        selectButton(static_cast<ui::ActiveButton*>(e.control));
        if (in_.shutdown) in_.shutdown();
    });
    // The drive button's click (lambda 5d9b635e, 0x1400fdc30): when it is
    // active (+0x1c6), Sim::startGame.
    butDrive->addClickHandler([this](const ui::OnControlClicked&) {
        if (butDrive->isActive && in_.startGame) in_.startGame();
    });
}

ui::ActiveButton* EscMenu::addButton(const std::string& name, float y) {
    // addButton (0x1400fddf0).
    auto* b = new ui::ActiveButton(name, gui_);
    addControl(b);
    b->setText("");
    b->setPosition(1.0f, y);
    b->setSize(97.0f, 97.0f); // 0x42c20000
    b->drawBorder = false;
    b->drawBackground = false;
    b->setMultipleTexture("content/gui/inGameMenu/" + name);
    return b;
}

void EscMenu::selectButton(ui::ActiveButton* b) {
    if (lastSelected != nullptr) {
        auto* screen = static_cast<ui::Control*>(lastSelected->tag);
        if (screen != nullptr && screen->isVisible()) screen->setVisible(false);
        lastSelected->selected = false;
        if (lastSelected == b) {
            lastSelected = nullptr;
            return;
        }
    }
    b->selected = true;
    lastSelected = b;
}

void EscMenu::setRaceControlScreen() {
    if (lastSelected == butRaceControl) return;
    selectButton(butRaceControl);
    raceControl->setVisible(true);
}

void EscMenu::onVisibleChanged(bool visible) {
    // onVisibleChanged (0x1400fe2c0): the children's, the drive button
    // reset when shown, evOnESCMenuTriggered (no handlers ported), then
    // offline the race-control click when nothing is selected. The camera
    // test (not eOnBoardFree) holds: the start camera is eStart.
    for (ui::Control* c : controls_) c->onVisibleChanged(visible);
    if (visible) butDrive->status = ui::ActiveButtonState::Unselected;
    if (!in_.online && visible && lastSelected == nullptr) butRaceControl->click();
}

void EscMenu::render(float dt, ui::DrawList& out) {
    // render (0x1400fe420). Car 0's controls lock and the game screen's
    // app interaction: no counterpart yet.
    switch (setupState) {
    case CarSetupState::UnKnown:
        butDriveFake->setVisible(true);
        butDriveFake->setText("SETUP\nVALIDATING\n\nPLEASE WAIT");
        butDrive->setVisible(false);
        break;
    case CarSetupState::Legal:
        butDriveFake->setVisible(false);
        butDrive->setVisible(true);
        break;
    case CarSetupState::Illegal:
        butDriveFake->setVisible(true);
        butDriveFake->setText("SETUP\nINVALID\n\nCLICK TO\nCHECK AGAIN");
        butDrive->setVisible(false);
        break;
    }
    const float H = static_cast<float>(in_.screenHeight);
    // The column: (left, top, width, H) in (0, 0, 0, 0.7) (0x3f333333).
    ui::DrawCmd q;
    q.color = {0.0f, 0.0f, 0.0f, 0.699999988f};
    q.x0 = rect_.left, q.y0 = rect_.top, q.x1 = rect_.left + width_, q.y1 = rect_.top + H;
    out.push_back(q);
    // The edge: (right, 0)–(right, H) in (0.25, 0.25, 0.25, 0.5).
    ui::DrawCmd l;
    l.kind = ui::DrawCmd::Kind::Line;
    l.color = {0.25f, 0.25f, 0.25f, 0.5f};
    l.x0 = rect_.right, l.y0 = 0.0f, l.x1 = rect_.right, l.y1 = H;
    out.push_back(l);
    if (!in_.online) {
        // The logo at (left, 0), 98 × 98 (0x42c40000), white.
        ui::DrawCmd logo;
        logo.color = {1.0f, 1.0f, 1.0f, 1.0f};
        logo.x0 = rect_.left, logo.y0 = 0.0f, logo.x1 = rect_.left + 98.0f, logo.y1 = 98.0f;
        logo.texture = acLogo_.id;
        out.push_back(logo);
    }
    // The exit button at the bottom: (its left, H − its width).
    butExit->setPosition(butExit->rect().left, H - (butExit->rect().right - butExit->rect().left));
    ui::Control::render(dt, out);
}

} // namespace oac::app
