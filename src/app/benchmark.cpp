#include "benchmark.h"

#include "config/ini.h"
#include "vfs/car_data.h"

#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <vector>

namespace oac::app {

namespace {

std::optional<config::Ini> readCarIni(const vfs::CarData& data, const char* name) {
    const auto b = data.read(name);
    if (!b) return std::nullopt;
    return config::Ini::parse(std::string(b->begin(), b->end()), name);
}

// The replay's pose (ReplayRecorder::getPhysicsState 0x14015d850):
// createFromEuler of the frame's worldOrientation / worldTranslation; the
// blend between frames and createFromEulerSafe's clamp are not ported.
core::mat44f replayWorld(const replay::ReplayFrameV15& f) {
    const core::vec3f e{replay::halfToFloat(f.worldOrientation[0]), replay::halfToFloat(f.worldOrientation[1]),
                        replay::halfToFloat(f.worldOrientation[2])};
    return replay::fromEuler(e, f.worldTranslation);
}

} // namespace

std::optional<BenchmarkView> loadBenchmarkView(const std::filesystem::path& root, const std::filesystem::path& acr,
                                               int frame, const std::filesystem::path& onboardIni,
                                               const std::set<std::int32_t>& dlcKeys, std::string* error) {
    std::ifstream file(acr, std::ios::binary);
    const std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(file), {}};
    auto parsed = replay::parseAcr(bytes);
    if (!parsed.replay) {
        *error = acr.string() + ": " + parsed.error;
        return std::nullopt;
    }
    BenchmarkView v{std::move(*parsed.replay), {}, {}};
    if (v.replay.cars.empty() || frame < 0 || static_cast<std::size_t>(frame) >= v.replay.cars[0].frames.size()) {
        *error = "no such car 0 frame";
        return std::nullopt;
    }

    // Every car's car.ini and lods.ini, and its body matrix at the frame.
    struct CarSetup {
        std::optional<config::Ini> car, lods;
        core::mat44f body;
    };
    std::vector<CarSetup> setups;
    for (const replay::Car& c : v.replay.cars) {
        const auto data = vfs::CarData::open(root / "content" / "cars" / c.model, dlcKeys);
        CarSetup s{readCarIni(data, "car.ini"), readCarIni(data, "lods.ini"), {}};
        if (!s.car || !s.lods) {
            *error = "no car.ini / lods.ini for " + c.model;
            return std::nullopt;
        }
        if (static_cast<std::size_t>(frame) >= c.frames.size()) {
            *error = c.model + ": no such frame";
            return std::nullopt;
        }
        // CarAvatar::makeBodyMatrix (0x1400d8ec0) with [BASIC] GRAPHICS_OFFSET
        // and GRAPHICS_PITCH_ROTATION (degrees · 0.017453292, initCommon).
        s.body = gfx::makeBodyMatrix(replayWorld(c.frames[static_cast<std::size_t>(frame)]),
                                     s.car->getVector3("BASIC", "GRAPHICS_OFFSET").value_or(core::vec3f{}),
                                     s.car->getFloat("BASIC", "GRAPHICS_PITCH_ROTATION").value_or(0.0f) * 0.017453292f);
        setups.push_back(std::move(s));
    }

    // Sim::getFocusedCarIndex: car 0 is assumed focused — which car the
    // benchmark focuses is not read (the original's screenshot names
    // mercedes_sls_gt3, car 0's model).
    const config::Ini& car0 = *setups[0].car;
    gfx::OnBoardInputs in;
    in.bodyMatrix = setups[0].body;
    in.driverEyesPosition = car0.getVector3("GRAPHICS", "DRIVEREYES").value_or(core::vec3f{});
    // ON_BOARD_PITCH_ANGLE in degrees · 0.017453292 (0x3c8ef998). The
    // user's cfg/cars/<car>/view.ini can override it and DRIVEREYES — absent
    // in the measured bottle.
    in.pitchRad = car0.getFloat("GRAPHICS", "ON_BOARD_PITCH_ANGLE").value_or(0.0f) * 0.017453292f;
    if (!onboardIni.empty()) {
        if (const auto ob = config::Ini::load(onboardIni.string())) {
            const float fov = ob->getFloat("MODE", "FOV").value_or(0.0f);
            in.fov = fov == 0.0f ? 54.0f : fov;
            in.worldAligned = ob->getInt("MODE", "IS_WORLD_ALIGNED").value_or(0) != 0;
        }
    }
    v.camera = gfx::onBoardCamera(in);
    std::printf("benchmark: car 0 %s frame %d, eyes at %.3f %.3f %.3f, fov %.1f, pitch %.4f rad\n",
                v.replay.cars[0].model.c_str(), frame, v.camera.matrix.M41, v.camera.matrix.M42, v.camera.matrix.M43, in.fov,
                in.pitchRad);

    // CarLodManager::updateLodVisibility (0x1400e5810): d' = |camera −
    // bodyMatrix translation| · fov · 0.016666668 (0x3c888889) /
    // lodDistDivisor (1.0, 0x141516e80; · 10 for the track camera, eTrack);
    // the LOD with IN ≤ d' < OUT is shown. d' > [COCKPIT_HR]
    // DISTANCE_SWITCH (CarLodManager ctor) shows COCKPIT_LR / STEER_LR
    // instead of the HR nodes. lods.ini read as the ctor reads it: LOD_0,
    // LOD_1, … FILE / IN / OUT.
    for (std::size_t i = 0; i < setups.size(); ++i) {
        const core::mat44f& b = setups[i].body;
        const float dx = v.camera.matrix.M41 - b.M41, dy = v.camera.matrix.M42 - b.M42, dz = v.camera.matrix.M43 - b.M43;
        const float sq = dy * dy + dx * dx + dz * dz;
        const float dist = sq != 0.0f ? std::sqrt(sq) : 0.0f;
        const float d = (dist * v.camera.fov * 0.016666668f) / 1.0f;
        const config::Ini& lods = *setups[i].lods;
        const float hrSwitch = lods.getFloat("COCKPIT_HR", "DISTANCE_SWITCH").value_or(0.0f);
        for (int n = 0; lods.hasSection("LOD_" + std::to_string(n)); ++n) {
            const std::string s = "LOD_" + std::to_string(n);
            const float lo = lods.getFloat(s, "IN").value_or(0.0f), hi = lods.getFloat(s, "OUT").value_or(0.0f);
            if (d < lo || hi <= d) continue;
            BenchmarkCar bc;
            bc.kn5 = "content/cars/" + v.replay.cars[i].model + "/" + lods.getString(s, "FILE");
            bc.bodyMatrix = b;
            bc.lodDistance = d;
            if (hrSwitch <= d && d != hrSwitch) bc.hidden = {"COCKPIT_HR", "STEER_HR"};
            else bc.hidden = {"COCKPIT_LR", "STEER_LR"};
            // The steering wheel: CarAvatar::getGraphicSteerDeg (0x1400d34b0)
            // = steer / steerLock · graphicSteerLockDegrees, where
            // graphicSteerLockDegrees = steerLock (car.ini [CONTROLS]
            // STEER_LOCK) unless the user's gameplay.ini [STEER_ANIMATION]
            // MAX_DEGREES is non-zero and smaller (CarAvatar::initPhysics);
            // steer is the replay frame's half (ReplayFrame +0xe8).
            const float steer = replay::halfToFloat(v.replay.cars[i].frames[static_cast<std::size_t>(frame)].steer);
            const float lock = setups[i].car->getFloat("CONTROLS", "STEER_LOCK").value_or(0.0f);
            float graphicLock = lock;
            if (!onboardIni.empty()) {
                if (const auto gp = config::Ini::load((onboardIni.parent_path() / "gameplay.ini").string())) {
                    const float maxDeg = gp->getFloat("STEER_ANIMATION", "MAX_DEGREES").value_or(0.0f);
                    if (maxDeg != 0.0f && maxDeg < graphicLock) graphicLock = maxDeg;
                }
            }
            const float steerDeg = lock != 0.0f ? steer / lock * graphicLock : steer;
            bc.preRotate["STEER_HR"] = gfx::createFromAxisAngle({0, 0, 1}, steerDeg * 0.017453292f);
            if (i == 0) std::printf("benchmark: car 0 steer %.3f deg\n", steerDeg);
            std::printf("benchmark: car %2zu %-20s d' %8.2f -> %s\n", i, v.replay.cars[i].model.c_str(), d, bc.kn5.c_str());
            v.cars.push_back(std::move(bc));
        }
    }
    return v;
}

} // namespace oac::app
