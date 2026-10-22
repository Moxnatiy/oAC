#pragma once

// The benchmark view: a replay's car 0 at one frame, seen from the original's
// cockpit camera (docs/research/04-benchmark.md).

#include "gfx/camera.h"
#include "replay/acr.h"

#include <filesystem>
#include <optional>
#include <set>
#include <string>

namespace oac::app {

struct BenchmarkView {
    replay::Replay replay;
    gfx::Camera camera;
};

// Reads the replay, car 0's car.ini (data.acd) for DRIVEREYES,
// ON_BOARD_PITCH_ANGLE and GRAPHICS_OFFSET, the user's camera_onboard.ini
// for FOV and IS_WORLD_ALIGNED, and builds the camera at `frame`.
std::optional<BenchmarkView> loadBenchmarkView(const std::filesystem::path& root, const std::filesystem::path& acr,
                                               int frame, const std::filesystem::path& onboardIni,
                                               const std::set<std::int32_t>& dlcKeys, std::string* error);

} // namespace oac::app
