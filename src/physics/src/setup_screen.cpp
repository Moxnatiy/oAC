#include "physics/setup_screen.h"

#include "physics/tyre.h"

#include <cmath>
#include <cstdio>

namespace oac::physics {

SpinnerState makeSpinner(const SetupItemDef& def) {
    // SetupTab::addItem (0x140183850).
    SpinnerState s;
    int initial = 0;
    switch (def.showClicksMode) {
    case ShowClicks::Clicks:
        s.minValue = static_cast<int>(def.minValue / def.step);
        s.maxValue = static_cast<int>(def.maxValue / def.step);
        s.step = 1;
        // 0.5 as a double (0x3fe0000000000000).
        initial = static_cast<int>(static_cast<double>(def.connection->newValue) / def.step + 0.5);
        break;
    case ShowClicks::Abs:
        s.minValue = 0;
        s.maxValue = static_cast<int>((def.maxValue - def.minValue) / def.step);
        s.step = 1;
        // In float, + 0.5f (0x3f000000).
        initial = static_cast<int>((def.connection->newValue - static_cast<float>(def.minValue)) / static_cast<float>(def.step) + 0.5f);
        break;
    case ShowClicks::None:
        s.minValue = static_cast<int>(def.minValue);
        s.maxValue = static_cast<int>(def.maxValue);
        s.step = def.step < 1.0 ? 1 : static_cast<int>(def.step);
        // A truncation: this is what turns a camber of -6.9998827 tenths of a
        // degree into -6.
        initial = static_cast<int>(def.connection->newValue);
        break;
    }
    // ksgui::Spinner::setValue (0x14024de60).
    s.value = s.maxValue < initial ? s.maxValue : (initial < s.minValue ? s.minValue : initial);
    return s;
}

void writeBack(const SetupItemDef& def, int value) {
    // The physics-thread lambda (0x140183620).
    const float v = static_cast<float>(value);
    switch (def.showClicksMode) {
    case ShowClicks::Clicks:
        def.connection->newValue = static_cast<float>(def.step) * v;
        break;
    case ShowClicks::Abs:
        def.connection->newValue = static_cast<float>(def.step) * v + static_cast<float>(def.minValue);
        break;
    case ShowClicks::None:
        def.connection->newValue = v;
        break;
    }
}

void applySetupScreenAtSessionStart(SetupManager& setup, const config::Ini& setupIni, const config::Ini& tyresIni,
                                    Tyre* const tyres[4]) {
    // SetupScreen::loadINI (0x14017d950): every SetupManager item with a
    // section in setup.ini is attached and gets a spinner.
    std::vector<SetupItemDef> defs;
    const bool displayMethod = setupIni.hasSection("DISPLAY_METHOD");
    for (auto& item : setup.items()) {
        if (!setupIni.hasSection(item.name)) continue;
        item.attached = true; // item +0x58
        SetupItemDef def;
        def.connection = &item;
        const float lm = std::fabs(item.labelMultiplier);
        def.minValue = static_cast<double>(setupIni.getFloat(item.name, "MIN").value_or(0.0f) / lm);
        def.maxValue = static_cast<double>(setupIni.getFloat(item.name, "MAX").value_or(0.0f) / lm);
        def.step = static_cast<double>(setupIni.getInt(item.name, "STEP").value_or(0));
        // SHOW_CLICKS is read from the item's section, and only when the file
        // has a [DISPLAY_METHOD] section (0x14017e41d .. 0x14017e485).
        def.showClicksMode = displayMethod ? static_cast<ShowClicks>(setupIni.getInt(item.name, "SHOW_CLICKS").value_or(0))
                                           : ShowClicks::None;
        def.defaultValue = makeSpinner(def).value;
        defs.push_back(def);
    }

    // What this port cannot apply yet: a section with no SetupManager item
    // here. In the original some are items of components not ported, others
    // belong to other tabs (FUEL — SetupFuelManager; the electronics).
    for (const auto& name : setupIni.sections()) {
        if (name == "DISPLAY_METHOD" || setup.find(name)) continue;
        std::printf("WARNING: setup.ini [%s] is not applied (no ported setup item)\n", name.c_str());
    }

    // resetTabsValueToDefault (0x14017f950). SetupTyresManager's reset
    // (0x14016fa20) sets the compound spinner first: its handler
    // (0x140184bb0) sets the compound on the four wheels.
    int compound = 0;
    if (tyresIni.hasSection("COMPOUND_DEFAULT")) compound = tyresIni.getInt("COMPOUND_DEFAULT", "INDEX").value_or(0);
    // CarAvatar::setTyreCompound (0x1400dabd0) finds the compound by name; the
    // spinner lists the names in compound order, so the index carries over.
    for (int i = 0; i < 4; ++i) tyres[i]->setCompound(compound);
    // SetupTab::resetToDefaultValues (0x140184420): setValue(defaultValue) on
    // every spinner, now with its handler.
    for (const auto& def : defs) writeBack(def, def.defaultValue);
}

} // namespace oac::physics
