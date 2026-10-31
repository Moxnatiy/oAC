#include "car_hints.h"

#include "config/ini.h"
#include "vfs/car_data.h"

#include <optional>
#include <string_view>

namespace oac::app {
namespace {

// acTranslate (the localisation lookup) is not read; identity — the bottle's
// log.txt shows no locale file loaded (`ERROR: CANNOT OPEN LOCALIZATION FILE`).
std::string translate(std::string s) { return s; }

std::optional<config::Ini> readIni(const vfs::CarData& data, const std::string& name) {
    const auto bytes = data.read(name);
    if (!bytes) return std::nullopt; // INIReader not ready
    return config::Ini::parse(std::string_view(reinterpret_cast<const char*>(bytes->data()), bytes->size()), name);
}

int getInt(const config::Ini& ini, const std::string& section, const std::string& key) {
    return ini.getInt(section, key).value_or(0); // INIReader::getInt: empty → 0
}

} // namespace

CarHints loadCarHints(const std::filesystem::path& root, const std::string& car,
                      const std::filesystem::path& assistsIni, const std::set<std::int32_t>& dlcKeys) {
    CarHints out;
    const auto data = vfs::CarData::open(root / "content" / "cars" / car, dlcKeys);

    if (const auto ini = readIni(data, "car.ini")) out.carName = ini->getString("INFO", "SCREEN_NAME");

    if (const auto ini = readIni(data, "tyres.ini")) {
        const int version = getInt(*ini, "HEADER", "VERSION");
        if (4 < version) out.hints.push_back(translate("Tyre Model Version ") + std::to_string(version));
    }

    if (const auto ini = readIni(data, "drs.ini")) {
        // The first [WING_i], i < 20 (0x14).
        for (int i = 0; i < 20; ++i) {
            if (ini->hasSection("WING_" + std::to_string(i))) {
                out.hints.push_back(translate("Manually operated DRS. Use the assigned control to activate it"));
                break;
            }
        }
    }

    if (const auto ini = readIni(data, "engine.ini")) {
        bool adjustableTurbo = false;
        for (int i = 0; ini->hasSection("TURBO_" + std::to_string(i)); ++i) {
            if (getInt(*ini, "TURBO_" + std::to_string(i), "COCKPIT_ADJUSTABLE") != 0) {
                adjustableTurbo = true;
                break;
            }
        }
        const bool pushToPass = ini->hasSection("PUSH_TO_PASS");
        if (adjustableTurbo) out.hints.push_back(translate("Cockpit adjustable Turbo(s). Use assigned controllers to operate it"));
        if (pushToPass) out.hints.push_back(translate("'Push 2 Pass' enabled in Practice and Race"));
    }

    if (const auto ini = readIni(data, "brakes.ini")) {
        if (getInt(*ini, "DATA", "COCKPIT_ADJUSTABLE") != 0) {
            out.hints.push_back(translate("Cockpit operated Brake Balance. Use assigned controllers to operate it"));
        }
    }

    bool autoBlip = false;
    if (const auto assists = config::Ini::load(assistsIni.string())) autoBlip = getInt(*assists, "ASSISTS", "AUTO_BLIP") != 0;

    if (const auto ini = readIni(data, "drivetrain.ini")) {
        // The branch order as read from the decompilation (docs/functions/acs.md).
        const bool cutOff = !autoBlip && getInt(*ini, "GEARBOX", "SUPPORTS_SHIFTER") == 0 &&
                            getInt(*ini, "GEARBOX", "AUTO_CUTOFF_TIME") != 0;
        if (cutOff) out.hints.push_back(translate("Automatic Engine Cut Off: No need to close the gas for upshifts"));
        if (getInt(*ini, "AUTOBLIP", "ELECTRONIC") != 0) {
            out.hints.push_back(translate("Electronic Kicker: No need to blip the gas for downshifts"));
        }
    }
    return out;
}

} // namespace oac::app
