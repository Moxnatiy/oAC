#include "race_ini_check.h"

#include "physics/session.h"

namespace oac::app {

bool checkIfCarExists(const std::filesystem::path& root, const std::string& car, std::string& error) {
    const auto carDir = root / "content" / "cars" / car;
    // INIReader on data/lods.ini: data.acd's entry when the archive exists
    // (INIReader ctor 0x1402340a0); an archive without the entry is not
    // ready (loadEncrypt 0x140237570: ready = code ≠ L"NOT FOUND").
    const auto lods = physics::carDataIni(carDir, "lods.ini");
    if (!lods) {
        error = car + " : Error cannot find lods.ini for car " + car;
        return false;
    }
    for (int n = 0; lods->hasSection("LOD_" + std::to_string(n)); ++n) {
        const std::string file = lods->getString("LOD_" + std::to_string(n), "FILE");
        if (!std::filesystem::exists(carDir / file)) {
            error = "content/cars/" + car + "/" + file + "   NOT FOUND!!";
            return false;
        }
    }
    return true;
}

bool checkRaceIni(const std::filesystem::path& root, const ks::INIReader& race, std::string& error) {
    const std::string track = race.getString("RACE", "TRACK");
    if (!std::filesystem::exists(root / "content" / "tracks" / track / (track + ".kn5"))) {
        error = track + " : TRACK NOT FOUND \n";
        return false;
    }
    bool ok = checkIfCarExists(root, race.getString("RACE", "MODEL"), error);
    const int cars = race.getInt("RACE", "CARS");
    for (int i = 1; ok && i < cars; ++i) {
        const std::string section = "CAR_" + std::to_string(i);
        if (!race.hasSection(section)) break;
        const std::string model = race.getString(section, "MODEL");
        if (model != "-") ok = checkIfCarExists(root, model, error);
    }
    return ok;
}

} // namespace oac::app
