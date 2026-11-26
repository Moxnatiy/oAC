#include "car_hints.h"

#include "kscommon/ini_reader.h"
#include "physics/session.h"

namespace oac::app {
namespace {

// acTranslate (the localisation lookup) is not read; identity — the bottle's
// log.txt shows no locale file loaded (`ERROR: CANNOT OPEN LOCALIZATION FILE`).
std::string translate(std::string s) { return s; }

} // namespace

CarHints loadCarHints(const std::filesystem::path& root, const std::string& car, const std::filesystem::path& assistsIni) {
    CarHints out;
    const std::filesystem::path carDir = root / "content" / "cars" / car;

    if (const auto ini = physics::carDataIni(carDir,"car.ini")) out.carName = ini->getString("INFO", "SCREEN_NAME");

    if (const auto ini = physics::carDataIni(carDir,"tyres.ini")) {
        const int version = ini->getInt("HEADER", "VERSION");
        if (4 < version) out.hints.push_back(translate("Tyre Model Version ") + std::to_string(version));
    }

    if (const auto ini = physics::carDataIni(carDir,"drs.ini")) {
        // The first [WING_i], i < 20 (0x14).
        for (int i = 0; i < 20; ++i) {
            if (ini->hasSection("WING_" + std::to_string(i))) {
                out.hints.push_back(translate("Manually operated DRS. Use the assigned control to activate it"));
                break;
            }
        }
    }

    if (const auto ini = physics::carDataIni(carDir,"engine.ini")) {
        bool adjustableTurbo = false;
        for (int i = 0; ini->hasSection("TURBO_" + std::to_string(i)); ++i) {
            if (ini->getInt("TURBO_" + std::to_string(i), "COCKPIT_ADJUSTABLE") != 0) {
                adjustableTurbo = true;
                break;
            }
        }
        const bool pushToPass = ini->hasSection("PUSH_TO_PASS");
        if (adjustableTurbo) out.hints.push_back(translate("Cockpit adjustable Turbo(s). Use assigned controllers to operate it"));
        if (pushToPass) out.hints.push_back(translate("'Push 2 Pass' enabled in Practice and Race"));
    }

    if (const auto ini = physics::carDataIni(carDir,"brakes.ini")) {
        if (ini->getInt("DATA", "COCKPIT_ADJUSTABLE") != 0) {
            out.hints.push_back(translate("Cockpit operated Brake Balance. Use assigned controllers to operate it"));
        }
    }

    bool autoBlip = false;
    if (const auto assists = ks::INIReader::open(assistsIni.string())) autoBlip = assists->getInt("ASSISTS", "AUTO_BLIP") != 0;

    if (const auto ini = physics::carDataIni(carDir,"drivetrain.ini")) {
        // The branch order as read from the decompilation (docs/functions/acs.md).
        const bool cutOff = !autoBlip && ini->getInt("GEARBOX", "SUPPORTS_SHIFTER") == 0 &&
                            ini->getInt("GEARBOX", "AUTO_CUTOFF_TIME") != 0;
        if (cutOff) out.hints.push_back(translate("Automatic Engine Cut Off: No need to close the gas for upshifts"));
        if (ini->getInt("AUTOBLIP", "ELECTRONIC") != 0) {
            out.hints.push_back(translate("Electronic Kicker: No need to blip the gas for downshifts"));
        }
    }
    return out;
}

} // namespace oac::app
