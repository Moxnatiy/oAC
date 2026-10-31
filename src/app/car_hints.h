#pragma once

// CarHintLoader (acs.exe 0x140068860): the car's screen name and the hint
// lines the loading screen lists under it, from the car's data files and the
// user's cfg/assists.ini. Only the `config` "" case (the folder `data/`) is
// ported — SplashScreen::loadHints passes "" (0x1401a0b20); `data_<config>/`
// is not.

#include <cstdint>
#include <filesystem>
#include <set>
#include <string>
#include <vector>

namespace oac::app {

struct CarHints {
    std::string carName;            // car.ini [INFO] SCREEN_NAME ("" without the file)
    std::vector<std::string> hints; // in the original's order
};

// `assistsIni` is the documents folder's cfg/assists.ini.
CarHints loadCarHints(const std::filesystem::path& root, const std::string& car,
                      const std::filesystem::path& assistsIni, const std::set<std::int32_t>& dlcKeys);

} // namespace oac::app
