#pragma once

// A car's skin as RaceManager::initOffline (0x14013a6c0) settles it before
// Sim::addCar (docs/functions/acs.md, "The car's skin"): race.ini's
// [CAR_n] SKIN when content/cars/<model>/skins/<skin> is a folder
// (RaceManager::isSkinAvailable, 0x14013ebc0) and the name is not empty;
// otherwise "Skin %S not available, selecting random skin" and one of
// RaceManager::getModelSkins (0x140138c20), chosen by a per-model counter
// seeded with ksRand().

#include "core/random.h"

#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace oac::app {

// RaceManager::isSkinAvailable: Path::folderExists (0x140230860,
// GetFileAttributesW's FILE_ATTRIBUTE_DIRECTORY) of
// content/cars/<model>/skins/<skin>.
bool isSkinAvailable(const std::filesystem::path& root, const std::string& model, const std::string& skin);

// RaceManager::getModelSkins: Path::getFolders (0x140231260) of
// content/cars/<model>/skins/*.* — every entry with the directory
// attribute but "." and "..", in _wfindfirst/_wfindnext's order. That
// order (NTFS's, or Wine's in the bottle) is not measured: ours is sorted
// by name.
std::vector<std::string> getModelSkins(const std::filesystem::path& root, const std::string& model);

// initOffline's choice. `counters` is the loop's map<model, int> (one per
// initOffline). A model seen for the first time starts its counter at
// (int)((float)skins.size() · ksRand()); the skin is skins[counter], then
// the counter steps on, back to 0 at the end. No skins: `skin` is kept.
std::string chooseSkin(const std::filesystem::path& root, const std::string& model, const std::string& skin,
                       std::map<std::string, int>& counters, core::CrtRandom& rng);

} // namespace oac::app
