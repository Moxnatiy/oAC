#pragma once

// The benchmark view: a replay's car 0 at one frame, seen from the original's
// cockpit camera (docs/research/04-benchmark.md).

#include "gfx/camera.h"
#include "replay/acr.h"

#include <filesystem>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace oac::app {

// One car as CarLodManager::updateLodVisibility (0x1400e5810) would show it.
struct BenchmarkCar {
    std::string kn5;            // content/cars/<model>/<lods.ini LOD_n FILE>
    core::mat44f bodyMatrix;    // CarAvatar::bodyMatrix; the LOD kn5 hangs under bodyTransform
    std::set<std::string> hidden; // COCKPIT_LR/STEER_LR or COCKPIT_HR/STEER_HR
    float lodDistance = 0.0f;   // d' of the formula
    // CarAvatar::update (0x1400db830): STEER_HR's matrix = Rz(steerDeg ·
    // 0.017453292) · orgSteerMatrix.
    std::map<std::string, core::mat44f> preRotate;
};

struct BenchmarkView {
    replay::Replay replay;
    gfx::Camera camera;
    std::vector<BenchmarkCar> cars;
};

// Reads the replay, car 0's car.ini (data.acd) for DRIVEREYES,
// ON_BOARD_PITCH_ANGLE and GRAPHICS_OFFSET, the user's camera_onboard.ini
// for FOV and IS_WORLD_ALIGNED, and builds the camera at `frame`.
std::optional<BenchmarkView> loadBenchmarkView(const std::filesystem::path& root, const std::filesystem::path& acr,
                                               int frame, const std::filesystem::path& onboardIni,
                                               const std::set<std::int32_t>& dlcKeys, std::string* error);

} // namespace oac::app
