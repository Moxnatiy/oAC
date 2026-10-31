#include "race_ini_check.h"

#include "vfs/car_data.h"

#include <string_view>

namespace oac::app {

bool checkIfCarExists(const std::filesystem::path& root, const std::string& car,
                      const std::set<std::int32_t>& dlcKeys, std::string& error) {
    const auto carDir = root / "content" / "cars" / car;
    // INIReader on data/lods.ini: data.acd's entry when the archive exists
    // (INIReader ctor 0x1402340a0). Whether an archive without the entry
    // ("NOT FOUND", no sections) counts as ready is not read; here it does not.
    const auto data = vfs::CarData::open(carDir, dlcKeys);
    const auto bytes = data.read("lods.ini");
    if (!bytes) {
        error = car + " : Error cannot find lods.ini for car " + car;
        return false;
    }
    const auto lods = config::Ini::parse(std::string_view(reinterpret_cast<const char*>(bytes->data()), bytes->size()),
                                         "lods.ini");
    for (int n = 0; lods.hasSection("LOD_" + std::to_string(n)); ++n) {
        const std::string file = lods.getString("LOD_" + std::to_string(n), "FILE");
        if (!std::filesystem::exists(carDir / file)) {
            error = "content/cars/" + car + "/" + file + "   NOT FOUND!!";
            return false;
        }
    }
    return true;
}

bool checkRaceIni(const std::filesystem::path& root, const config::Ini& race,
                  const std::set<std::int32_t>& dlcKeys, std::string& error) {
    const std::string track = race.getString("RACE", "TRACK");
    if (!std::filesystem::exists(root / "content" / "tracks" / track / (track + ".kn5"))) {
        error = track + " : TRACK NOT FOUND \n";
        return false;
    }
    bool ok = checkIfCarExists(root, race.getString("RACE", "MODEL"), dlcKeys, error);
    const int cars = race.getInt("RACE", "CARS").value_or(0);
    for (int i = 1; ok && i < cars; ++i) {
        const std::string section = "CAR_" + std::to_string(i);
        if (!race.hasSection(section)) break;
        const std::string model = race.getString(section, "MODEL");
        if (model != "-") ok = checkIfCarExists(root, model, dlcKeys, error);
    }
    return ok;
}

} // namespace oac::app
