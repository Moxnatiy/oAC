// The mouse through the GUI: WndProc / RenderWindow's rules (toKglMouse),
// Control::onMouseDown (0x140244890), hitTest (0x140244730), worldToLocal
// (0x1402452b0), ActiveButton::onMouseMove (0x14024b470), and the clicks of
// the ESC menu and of SESSION CONTROL on a synthetic skin.

#include "check.h"
#include "esc_menu.h"
#include "start_game.h"
#include "window_mouse.h"

#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;
using namespace oac;

namespace {

struct FakeTextures : ui::TextureStore {
    int next = 0;
    bool exists(const std::string&) override { return true; }
    ui::Texture get(const std::string& path) override { return {next++, 40, 40, path}; }
};

ui::MouseEvent at(int x, int y, ui::MouseButton b = ui::MouseButton::Left) { return {x, y, b}; }

} // namespace

int main() {
    // Window points × scale, truncated; a press with the cursor hidden is
    // dropped; the release's right/middle swap.
    auto e = app::toKglMouse({app::WindowMouseKind::Down, 10.7f, 20.2f, 1}, 2.0f, 2.0f, true);
    CHECK(e && e->x == 21 && e->y == 40 && e->button == ui::MouseButton::Left);
    CHECK(!app::toKglMouse({app::WindowMouseKind::Down, 1.0f, 1.0f, 1}, 1.0f, 1.0f, false));
    CHECK(app::toKglMouse({app::WindowMouseKind::Up, 1.0f, 1.0f, 1}, 1.0f, 1.0f, false));
    CHECK(app::toKglMouse({app::WindowMouseKind::Down, 0, 0, 3}, 1, 1, true)->button == ui::MouseButton::Right);
    CHECK(app::toKglMouse({app::WindowMouseKind::Up, 0, 0, 3}, 1, 1, true)->button == ui::MouseButton::Middle);
    CHECK(app::toKglMouse({app::WindowMouseKind::Up, 0, 0, 2}, 1, 1, true)->button == ui::MouseButton::Right);
    CHECK(!app::toKglMouse({app::WindowMouseKind::Down, 0, 0, 4}, 1, 1, true));
    CHECK(app::toKglMouse({app::WindowMouseKind::Move, 0, 0, 0}, 1, 1, false)->button == ui::MouseButton::Unknown);

    const fs::path root = fs::temp_directory_path() / "oac_test_gui_mouse";
    fs::create_directories(root / "content/gui");
    std::ofstream(root / "content/gui/skin.ini") << "[CONTROL]\nBACK=0,0,0,0\n";
    FakeTextures tex;
    ui::GUI gui(root, tex);

    // A child at (5, 6) in a parent at (10, 20): hit inclusive of the far
    // edge; every visible child gets the press, then the parent itself.
    auto* parent = new ui::Control("p", &gui);
    auto* child = new ui::Control("c", &gui);
    auto* hidden = new ui::Control("h", &gui);
    parent->addControl(child);
    parent->addControl(hidden);
    gui.addControl(parent);
    parent->setPosition(10.0f, 20.0f);
    parent->setSize(100.0f, 50.0f);
    child->setPosition(5.0f, 6.0f);
    child->setSize(7.0f, 8.0f);
    hidden->setSize(100.0f, 50.0f);
    hidden->setVisible(false);
    int childClicks = 0, parentClicks = 0, hiddenClicks = 0, lx = -1, ly = -1;
    child->addClickHandler([&](const ui::OnControlClicked& c) {
        ++childClicks;
        lx = c.x;
        ly = c.y;
    });
    parent->addClickHandler([&](const ui::OnControlClicked&) { ++parentClicks; });
    hidden->addClickHandler([&](const ui::OnControlClicked&) { ++hiddenClicks; });
    gui.onMouseDown(at(22, 34));
    CHECK(childClicks == 1 && lx == 7 && ly == 8 && parentClicks == 1 && hiddenClicks == 0);
    CHECK(child->isMouseDown && parent->isMouseDown);
    gui.onMouseDown(at(23, 34));
    CHECK(childClicks == 1 && parentClicks == 2);
    gui.onMouseUp(at(0, 0));
    CHECK(!child->isMouseDown && !parent->isMouseDown);

    // The ESC menu: roll-over strictly inside a button's world rect; the
    // exit button selects itself and shuts the game down; time toggles its
    // table.
    app::RaceControlState rc;
    int restarts = 0, skips = 0, shutdowns = 0;
    rc.restartCurrentSession = [&] { ++restarts; };
    rc.skipCurrentSession = [&] { ++skips; };
    rc.shutdown = [&] { ++shutdowns; };
    app::EscMenu::Inputs in;
    in.screenWidth = 1512;
    in.screenHeight = 982;
    in.raceControl = &rc;
    in.shutdown = rc.shutdown;
    auto* menu = new app::EscMenu(&gui, in);
    gui.addControl(menu);
    menu->setVisible(true);
    ui::DrawList out;
    menu->render(0.0f, out); // moves exit to H − 97
    gui.onMouseMove(at(50, 200));
    CHECK(menu->butDrive->status == ui::ActiveButtonState::RollOver && menu->butSetup->status == ui::ActiveButtonState::Unselected);
    gui.onMouseMove(at(1, 200)); // on the left edge: not strictly inside
    CHECK(menu->butDrive->status == ui::ActiveButtonState::Unselected);
    gui.onMouseDown(at(50, 370)); // time
    CHECK(menu->timeTable->isVisible() && menu->lastSelected == menu->butTime && !menu->raceControl->isVisible());
    gui.onMouseDown(at(50, 570)); // race control again
    CHECK(!menu->timeTable->isVisible() && menu->raceControl->isVisible());

    // SESSION CONTROL's buttons, at (100 + 20 + 45, 273 + 30) etc.
    gui.onMouseDown(at(185, 323));
    gui.onMouseDown(at(270, 323));
    gui.onMouseDown(at(355, 323));
    CHECK(restarts == 1 && skips == 1 && shutdowns == 1);

    gui.onMouseDown(at(50, 940)); // exit
    CHECK(shutdowns == 2 && menu->lastSelected == menu->butExit);

    // Drive → Sim::startGame: the menu's fade (fadeTime), at its dark point
    // the race started 10 s (± 1 s) ahead and the menu hidden.
    double clock = 0.0;
    core::CrtRandom rng;
    app::CameraFade fade;
    std::vector<app::Session> race(1);
    race[0].sessionType = app::SessionType::Race;
    app::RaceManager rm(race, [&] { return clock; }, [&] { return clock; }, &fade, &rng);
    rm.setCurrentSession(0);
    menu->fadeTime = 0.5f;
    menu->butDrive->addClickHandler(
        [&](const ui::OnControlClicked&) { app::startGame(menu->setupState, fade, rm, *menu, &rm); });
    gui.onMouseDown(at(50, 170)); // drive
    CHECK(fade.fadeMode.fadeTotalTime == 0.5f && fade.onFadeInFinishedListenersCount() == 1 && menu->isVisible());
    fade.fadeMode.fadeTime = 0.5f;
    ui::DrawList fadeOut;
    fade.onPostGui(0.1f, 100.0f, 100.0f, fadeOut);
    CHECK(!menu->isVisible() && menu->showLeaderboard && menu->driveMenuPressed);
    CHECK(rm.getTimeToSessionStart() >= 9000.0 && rm.getTimeToSessionStart() <= 11000.0);
    // An illegal setup: nothing.
    menu->setVisible(true);
    menu->setupState = app::CarSetupState::Illegal;
    app::startGame(menu->setupState, fade, rm, *menu, &rm);
    CHECK(fade.onFadeInFinishedListenersCount() == 0);
    fs::remove_all(root);
    return CHECK_RESULT();
}
