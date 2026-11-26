// checkRaceINI (0x1400c09b0), checkIfCarExists (0x1400c02c0) and
// CarHintLoader (0x140068860) on a synthetic install: the error texts, the
// LOD files, the hint rules.

#include "car_hints.h"
#include "check.h"
#include "race_ini_check.h"

#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;
using namespace oac;

namespace {

void write(const fs::path& p, const std::string& text) {
    fs::create_directories(p.parent_path());
    std::ofstream(p, std::ios::binary) << text;
}

} // namespace

int main() {
    const fs::path root = fs::temp_directory_path() / "oac_test_race_ini_check";
    fs::remove_all(root);
    write(root / "content/tracks/t/t.kn5", "x");
    write(root / "content/cars/c/data/lods.ini", "[LOD_0]\nFILE=c.kn5\n[LOD_1]\nFILE=c_B.kn5\n");
    write(root / "content/cars/c/c.kn5", "x");

    std::string error;
    auto race = ks::INIReader::fromText("[RACE]\nTRACK=t\nMODEL=c\nCARS=2\n[CAR_1]\nMODEL=-\n");
    CHECK(!app::checkRaceIni(root, race, error));
    CHECK(error == "content/cars/c/c_B.kn5   NOT FOUND!!");
    write(root / "content/cars/c/c_B.kn5", "x");
    error.clear();
    CHECK(app::checkRaceIni(root, race, error) && error.empty());

    race = ks::INIReader::fromText("[RACE]\nTRACK=nope\nMODEL=c\n");
    CHECK(!app::checkRaceIni(root, race, error) && error == "nope : TRACK NOT FOUND \n");
    race = ks::INIReader::fromText("[RACE]\nTRACK=t\nMODEL=c\nCARS=2\n[CAR_1]\nMODEL=d\n");
    CHECK(!app::checkRaceIni(root, race, error) && error == "d : Error cannot find lods.ini for car d");

    // Hints: tyres VERSION > 4, DRS, a cockpit turbo and push-to-pass, brake
    // balance, the cut-off (no auto-blip assist, no shifter), the kicker.
    write(root / "content/cars/c/data/car.ini", "[INFO]\nSCREEN_NAME=Car C\n");
    write(root / "content/cars/c/data/tyres.ini", "[HEADER]\nVERSION=10\n");
    write(root / "content/cars/c/data/drs.ini", "[WING_3]\nX=1\n");
    write(root / "content/cars/c/data/engine.ini", "[TURBO_0]\nCOCKPIT_ADJUSTABLE=0\n[TURBO_1]\nCOCKPIT_ADJUSTABLE=1\n[PUSH_TO_PASS]\nX=1\n");
    write(root / "content/cars/c/data/brakes.ini", "[DATA]\nCOCKPIT_ADJUSTABLE=1\n");
    write(root / "content/cars/c/data/drivetrain.ini",
          "[GEARBOX]\nSUPPORTS_SHIFTER=0\nAUTO_CUTOFF_TIME=150\n[AUTOBLIP]\nELECTRONIC=1\n");
    write(root / "assists.ini", "[ASSISTS]\nAUTO_BLIP=0\n");
    const auto h = app::loadCarHints(root, "c", root / "assists.ini");
    CHECK(h.carName == "Car C");
    CHECK(h.hints.size() == 7);
    if (h.hints.size() == 7) {
        CHECK(h.hints[0] == "Tyre Model Version 10");
        CHECK(h.hints[1] == "Manually operated DRS. Use the assigned control to activate it");
        CHECK(h.hints[2] == "Cockpit adjustable Turbo(s). Use assigned controllers to operate it");
        CHECK(h.hints[3] == "'Push 2 Pass' enabled in Practice and Race");
        CHECK(h.hints[4] == "Cockpit operated Brake Balance. Use assigned controllers to operate it");
        CHECK(h.hints[5] == "Automatic Engine Cut Off: No need to close the gas for upshifts");
        CHECK(h.hints[6] == "Electronic Kicker: No need to blip the gas for downshifts");
    }
    // The auto-blip assist removes the cut-off line only. The file changed:
    // INIReader's cache cleared first, as the original's readers do.
    write(root / "assists.ini", "[ASSISTS]\nAUTO_BLIP=1\n");
    ks::INIReader::clearCache();
    CHECK(app::loadCarHints(root, "c", root / "assists.ini").hints.size() == 6);
    fs::remove_all(root);
    return CHECK_RESULT();
}
