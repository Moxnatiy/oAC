#pragma once

// checkRaceINI (acs.exe 0x1400c09b0) and checkIfCarExists (0x1400c02c0): the
// session race.ini names must exist before the window opens — the track's
// kn5 and every LOD kn5 of every car. The error texts are the original's.

#include "config/ini.h"

#include <cstdint>
#include <filesystem>
#include <set>
#include <string>

namespace oac::app {

// `content/cars/<car>/data/lods.ini` (from data.acd when the car has one)
// and each [LOD_n] FILE; false with the original's error text.
bool checkIfCarExists(const std::filesystem::path& root, const std::string& car,
                      const std::set<std::int32_t>& dlcKeys, std::string& error);

// The track, [RACE] MODEL, then [CAR_1].. while the section exists and i <
// [RACE] CARS; a car "-" is the race's own and is skipped.
bool checkRaceIni(const std::filesystem::path& root, const config::Ini& race,
                  const std::set<std::int32_t>& dlcKeys, std::string& error);

} // namespace oac::app
