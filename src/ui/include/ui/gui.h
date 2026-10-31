#pragma once

// ksgui::GUI (acs.pdb, 0x190 bytes): the skin, the default font, the
// top-level controls and their render (docs/functions/ksGUI.md). The
// taskbar, the forms, the pointer and the input are not ported yet.

#include "config/ini.h"
#include "ui/control.h"

#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace oac::ui {

// ResourceStore::getTexture's side: a path relative to the install → a
// loaded texture.
class TextureStore {
public:
    virtual ~TextureStore() = default;
    virtual bool exists(const std::string& path) = 0;
    virtual Texture get(const std::string& path) = 0;
};

class GUI {
public:
    // GUI::GUI (0x140251ac0): content/gui/skin.ini from the install root.
    GUI(const std::filesystem::path& root, TextureStore& textures);
    ~GUI();

    // getSkinColor (0x140253e60): the skin's four numbers · (1/255).
    Color getSkinColor(const std::string& section, const std::string& key) const;

    // GUI::addControl: a top-level control (owned).
    void addControl(Control* c);
    // render (0x140254c10): every visible control in order.
    void render(float dt, DrawList& out);

    const Font& font() const { return font_; }
    TextureStore& textures() { return textures_; }
    bool isActive = true; // 0x8

private:
    TextureStore& textures_;
    std::optional<config::Ini> skin_;               // skinReader 0x28
    Font font_{FontType::Proportional, 16.0f};      // 0x18: Font(eFontProportional, 16) (0x41800000)
    std::vector<Control*> controls_;                // 0xa0
};

} // namespace oac::ui
