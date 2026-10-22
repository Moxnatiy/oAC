#pragma once

// The benchmark view: a replay played back and seen from the original's
// cockpit camera of car 0 (docs/research/04-benchmark.md).

#include "gfx/camera.h"
#include "replay/acr.h"

#include <filesystem>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace oac::app {

// What a car model needs for drawing, read once: lods.ini, car.ini.
struct BenchmarkModel {
    std::string name;
    struct Lod {
        std::string kn5; // content/cars/<model>/<lods.ini LOD_n FILE>
        float in = 0.0f, out = 0.0f;
    };
    std::vector<Lod> lods;         // lods.ini LOD_0, LOD_1, … as CarLodManager's ctor reads them
    float hrSwitch = 0.0f;         // lods.ini [COCKPIT_HR] DISTANCE_SWITCH
    core::vec3f graphicsOffset;    // car.ini [BASIC] GRAPHICS_OFFSET
    float graphicsPitchRad = 0.0f; // car.ini [BASIC] GRAPHICS_PITCH_ROTATION · 0.017453292
    float steerLock = 0.0f;        // car.ini [CONTROLS] STEER_LOCK
    float graphicSteerLock = 0.0f; // CarAvatar::graphicSteerLockDegrees
};

struct BenchmarkView {
    replay::Replay replay;
    std::vector<BenchmarkModel> models;
    std::vector<std::size_t> carModel; // replay car → models index
    gfx::OnBoardInputs onboard;        // car 0's camera inputs (bodyMatrix set per pose)
};

// One car at one moment.
struct BenchmarkCarPose {
    core::mat44f body;   // CarAvatar::bodyMatrix
    int lod = -1;        // the lods.ini LOD shown, −1 none
    bool cockpitHR = true; // COCKPIT_HR / STEER_HR shown (else the LR pair)
    float steerDeg = 0.0f; // CarAvatar::getGraphicSteerDeg
};

struct BenchmarkPose {
    gfx::Camera camera;
    std::vector<BenchmarkCarPose> cars;
};

// Reads the replay, each model's car.ini and lods.ini (data.acd), the
// user's camera_onboard.ini (FOV, IS_WORLD_ALIGNED) and gameplay.ini
// ([STEER_ANIMATION] MAX_DEGREES).
std::optional<BenchmarkView> loadBenchmarkView(const std::filesystem::path& root, const std::filesystem::path& acr,
                                               const std::filesystem::path& onboardIni,
                                               const std::set<std::int32_t>& dlcKeys, std::string* error);

// The cars and the camera between frame k and k + 1 at blend t ∈ [0, 1)
// (ReplayRecorder::getPhysicsState, 0x14015d850).
BenchmarkPose benchmarkPose(const BenchmarkView& view, int frame, float blend);

// ReplayManager's play clock (updatePlayState, 0x14015b9a0) at timeMult 1:
// playCounter += dt · 1000 ms; while it is ≥ recordIntervalMS the frame
// advances by one (modulo the frame count) and the interval is taken off.
// The blend is playCounter / recordIntervalMS (updateReplayRecorders,
// 0x14015bc90). cutIn / cutOut and the pause they cause are not ported.
struct ReplayClock {
    double playCounter = 0.0;
    int currentFrame = 0;
    void advance(float dtSeconds, double recordIntervalMS, int recordedFrames);
    float blend(double recordIntervalMS) const {
        return static_cast<float>(playCounter) / static_cast<float>(recordIntervalMS);
    }
};

} // namespace oac::app
