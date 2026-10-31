// ksgui::Control (setPosition 0x1402450a0, setSize 0x140245120,
// getWorldRect 0x1402446c0), GUI::getSkinColor (0x140253e60) and ESCMenu
// (ctor 0x1400fcb40, onVisibleChanged 0x1400fe2c0, render 0x1400fe420) on a
// synthetic skin: positions, the selection, the draw list's column.

#include "check.h"
#include "esc_menu.h"

#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;
using namespace oac;

namespace {

struct FakeTextures : ui::TextureStore {
    int next = 0;
    bool exists(const std::string& path) override { return path.find("inGameMenu") != std::string::npos; }
    ui::Texture get(const std::string& path) override { return {next++, 97, 97, path}; }
};

} // namespace

int main() {
    const fs::path root = fs::temp_directory_path() / "oac_test_esc_menu";
    fs::create_directories(root / "content/gui");
    std::ofstream(root / "content/gui/skin.ini") << "[CONTROL]\nBACK=128,128,128,128\nBORDER=155,155,155,255\nFORE=255,255,255,255\n";
    FakeTextures tex;
    ui::GUI gui(root, tex);
    const ui::Color back = gui.getSkinColor("CONTROL", "BACK");
    CHECK(back.r == 128.0f * 0.00392156886f && back.a == 128.0f * 0.00392156886f);
    CHECK(gui.getSkinColor("NOPE", "X").r == 0.0f);

    // A child's world rect adds every ancestor's left/top.
    auto* parent = new ui::Control("p", &gui);
    auto* child = new ui::Control("c", &gui);
    parent->addControl(child);
    gui.addControl(parent);
    parent->setPosition(10.0f, 20.0f);
    parent->setSize(100.0f, 50.0f);
    child->setPosition(5.0f, 6.0f);
    child->setSize(7.0f, 8.0f);
    ui::Rect w = child->rect();
    child->getWorldRect(w);
    CHECK(w.left == 15.0f && w.top == 26.0f && w.right == 22.0f && w.bottom == 34.0f);
    CHECK(parent->rectBase.left == 10.0f && parent->rectBase.right == 110.0f);

    app::RaceControlState rc;
    app::EscMenu::Inputs in;
    in.screenWidth = 1512;
    in.screenHeight = 982;
    in.raceControl = &rc;
    auto* menu = new app::EscMenu(&gui, in);
    gui.addControl(menu);
    CHECK(!menu->isVisible() && menu->lastSelected == nullptr);
    // Shown offline with nothing selected: the race-control click.
    menu->setVisible(true);
    CHECK(menu->lastSelected == menu->butRaceControl && menu->butRaceControl->selected && menu->raceControl->isVisible());
    CHECK(menu->raceControl->rect().left == 100.0f && menu->raceControl->rect().right == 1512.0f);
    // Clicking it again: hidden and unselected.
    menu->butRaceControl->click();
    CHECK(menu->lastSelected == nullptr && !menu->raceControl->isVisible());
    menu->setRaceControlScreen();
    CHECK(menu->lastSelected == menu->butRaceControl && menu->raceControl->isVisible());

    ui::DrawList out;
    menu->render(0.016f, out);
    // [0] the column in (0, 0, 0, 0.7), [1] the edge line at x = 100, [2] the logo.
    CHECK(out.size() > 3);
    CHECK(out[0].x1 == 100.0f && out[0].y1 == 982.0f && out[0].color.a == 0.699999988f);
    CHECK(out[1].kind == ui::DrawCmd::Kind::Line && out[1].x0 == 100.0f && out[1].y1 == 982.0f);
    CHECK(out[2].x1 == 98.0f && out[2].y1 == 98.0f);
    // The exit button at the bottom, the others at 125 + 100·i, 97 wide.
    CHECK(menu->butExit->rect().top == 982.0f - 97.0f);
    CHECK(menu->butDrive->rect().left == 1.0f && menu->butDrive->rect().top == 125.0f && menu->butDrive->getWidth() == 97.0f);
    CHECK(menu->butRaceControl->rect().top == 525.0f);
    // The selected button draws its ON texture, the others their OFF one.
    int onTex = -1, driveTex = -1;
    for (const auto& d : out) {
        if (d.kind != ui::DrawCmd::Kind::Quad) continue;
        if (d.y0 == 525.0f) onTex = d.texture;
        if (d.y0 == 125.0f) driveTex = d.texture;
    }
    CHECK(onTex == menu->butRaceControl->textureOn.id && driveTex == menu->butDrive->textureOff.id);
    fs::remove_all(root);
    return CHECK_RESULT();
}
