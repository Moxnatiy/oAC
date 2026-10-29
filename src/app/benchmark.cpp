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

// A frame's pose (ReplayRecorder::getPhysicsState 0x14015d850):
// createFromEuler of worldOrientation / worldTranslation;
// createFromEulerSafe's clamp is not ported.
core::mat44f replayWorld(const replay::ReplayFrameV15& f) {
    const core::vec3f e{replay::halfToFloat(f.worldOrientation[0]), replay::halfToFloat(f.worldOrientation[1]),
                        replay::halfToFloat(f.worldOrientation[2])};
    return replay::fromEuler(e, f.worldTranslation);
}

} // namespace

std::optional<BenchmarkView> loadBenchmarkView(const std::filesystem::path& root, const std::filesystem::path& acr,
                                               const std::filesystem::path& onboardIni,
                                               const std::set<std::int32_t>& dlcKeys, std::string* error) {
    std::ifstream file(acr, std::ios::binary);
    const std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(file), {}};
    auto parsed = replay::parseAcr(bytes);
    if (!parsed.replay) {
        *error = acr.string() + ": " + parsed.error;
        return std::nullopt;
    }
    BenchmarkView v{std::move(*parsed.replay), {}, {}, {}};
    if (v.replay.cars.empty() || v.replay.cars[0].frames.empty()) {
        *error = "no car 0 frames";
        return std::nullopt;
    }

    // The user's gameplay.ini [STEER_ANIMATION] MAX_DEGREES (beside
    // camera_onboard.ini): graphicSteerLockDegrees = STEER_LOCK unless it is
    // non-zero and smaller (CarAvatar::initPhysics).
    float maxSteerDeg = 0.0f;
    if (!onboardIni.empty()) {
        if (const auto gp = config::Ini::load((onboardIni.parent_path() / "gameplay.ini").string())) {
            maxSteerDeg = gp->getFloat("STEER_ANIMATION", "MAX_DEGREES").value_or(0.0f);
        }
    }

    std::optional<config::Ini> car0;
    for (const replay::Car& c : v.replay.cars) {
        std::size_t index = 0;
        while (index < v.models.size() && v.models[index].name != c.model) ++index;
        if (index == v.models.size()) {
            const auto data = vfs::CarData::open(root / "content" / "cars" / c.model, dlcKeys);
            const auto car = readCarIni(data, "car.ini");
            const auto lods = readCarIni(data, "lods.ini");
            if (!car || !lods) {
                *error = "no car.ini / lods.ini for " + c.model;
                return std::nullopt;
            }
            BenchmarkModel m;
            m.name = c.model;
            for (int n = 0; lods->hasSection("LOD_" + std::to_string(n)); ++n) {
                const std::string s = "LOD_" + std::to_string(n);
                m.lods.push_back({"content/cars/" + c.model + "/" + lods->getString(s, "FILE"),
                                  lods->getFloat(s, "IN").value_or(0.0f), lods->getFloat(s, "OUT").value_or(0.0f)});
            }
            m.hrSwitch = lods->getFloat("COCKPIT_HR", "DISTANCE_SWITCH").value_or(0.0f);
            // CarAvatar::makeBodyMatrix (0x1400d8ec0) with [BASIC]
            // GRAPHICS_OFFSET and GRAPHICS_PITCH_ROTATION (degrees · 0.017453f,
            // CarAvatar::initCommon 0x1400d5c5e, the float at 0x1414196dc).
            m.graphicsOffset = car->getVector3("BASIC", "GRAPHICS_OFFSET").value_or(core::vec3f{});
            m.graphicsPitchRad = car->getFloat("BASIC", "GRAPHICS_PITCH_ROTATION").value_or(0.0f) * 0.017453f;
            m.steerLock = car->getFloat("CONTROLS", "STEER_LOCK").value_or(0.0f);
            m.graphicSteerLock = m.steerLock;
            if (maxSteerDeg != 0.0f && maxSteerDeg < m.graphicSteerLock) m.graphicSteerLock = maxSteerDeg;
            v.models.push_back(std::move(m));
            if (!car0) car0 = car;
        }
        v.carModel.push_back(index);
    }

    // Sim::getFocusedCarIndex: car 0 is assumed focused — which car the
    // benchmark focuses is not read (the original's screenshot names
    // mercedes_sls_gt3, car 0's model).
    gfx::OnBoardInputs& in = v.onboard;
    in.driverEyesPosition = car0->getVector3("GRAPHICS", "DRIVEREYES").value_or(core::vec3f{});
    // ON_BOARD_PITCH_ANGLE in degrees · 0.017453292 (0x3c8ef998). The
    // user's cfg/cars/<car>/view.ini can override it and DRIVEREYES — absent
    // in the measured bottle.
    in.pitchRad = car0->getFloat("GRAPHICS", "ON_BOARD_PITCH_ANGLE").value_or(0.0f) * 0.017453292f;
    if (!onboardIni.empty()) {
        if (const auto ob = config::Ini::load(onboardIni.string())) {
            const float fov = ob->getFloat("MODE", "FOV").value_or(0.0f);
            in.fov = fov == 0.0f ? 54.0f : fov;
            in.worldAligned = ob->getInt("MODE", "IS_WORLD_ALIGNED").value_or(0) != 0;
        }
    }
    std::printf("benchmark: %zu cars of %zu models, %zu frames of car 0, fov %.1f, pitch %.4f rad\n",
                v.replay.cars.size(), v.models.size(), v.replay.cars[0].frames.size(), in.fov, in.pitchRad);
    return v;
}

BenchmarkPose benchmarkPose(const BenchmarkView& v, int frame, float blend) {
    BenchmarkPose pose;
    std::vector<core::mat44f> bodies;
    std::vector<float> steers;
    for (std::size_t i = 0; i < v.replay.cars.size(); ++i) {
        const auto& frames = v.replay.cars[i].frames;
        const std::size_t n = frames.size();
        const replay::ReplayFrameV15& a = frames[static_cast<std::size_t>(frame) % n];
        // The next frame: (frame + 1) % count (getPhysicsState, 0x14015d850).
        const replay::ReplayFrameV15& b = frames[(static_cast<std::size_t>(frame) + 1) % n];
        // worldMatrix = lerp(this frame's, the next one's, blend) (0x140108600);
        // the steer blended linearly the same way.
        const core::mat44f world = gfx::lerpMatrix(replayWorld(a), replayWorld(b), blend);
        const BenchmarkModel& m = v.models[v.carModel[i]];
        bodies.push_back(gfx::makeBodyMatrix(world, m.graphicsOffset, m.graphicsPitchRad));
        const float sa = replay::halfToFloat(a.steer), sb = replay::halfToFloat(b.steer);
        steers.push_back((sb - sa) * blend + sa);
    }

    gfx::OnBoardInputs in = v.onboard;
    in.bodyMatrix = bodies[0];
    pose.camera = gfx::onBoardCamera(in);

    // CarLodManager::updateLodVisibility (0x1400e5810): d' = |camera −
    // bodyMatrix translation| · fov · 0.016666668 (0x3c888889) /
    // lodDistDivisor (1.0, 0x141516e80); the LOD with IN ≤ d' < OUT is
    // shown; d' > [COCKPIT_HR] DISTANCE_SWITCH shows COCKPIT_LR / STEER_LR
    // instead of the HR nodes.
    for (std::size_t i = 0; i < bodies.size(); ++i) {
        const core::mat44f& b = bodies[i];
        const BenchmarkModel& m = v.models[v.carModel[i]];
        const float dx = pose.camera.matrix.M41 - b.M41, dy = pose.camera.matrix.M42 - b.M42,
                    dz = pose.camera.matrix.M43 - b.M43;
        const float sq = dy * dy + dx * dx + dz * dz;
        const float dist = sq != 0.0f ? std::sqrt(sq) : 0.0f;
        const float d = (dist * pose.camera.fov * 0.016666668f) / 1.0f;
        BenchmarkCarPose cp;
        cp.body = b;
        for (std::size_t n = 0; n < m.lods.size(); ++n) {
            if (m.lods[n].in <= d && d < m.lods[n].out) {
                cp.lod = static_cast<int>(n);
                break;
            }
        }
        cp.cockpitHR = !(m.hrSwitch <= d && d != m.hrSwitch);
        // CarAvatar::getGraphicSteerDeg (0x1400d34b0) = steer / steerLock ·
        // graphicSteerLockDegrees; steer is the replay's (ReplayFrame +0xe8).
        cp.steerDeg = m.steerLock != 0.0f ? steers[i] / m.steerLock * m.graphicSteerLock : steers[i];
        pose.cars.push_back(cp);
    }
    return pose;
}

void ReplayClock::advance(float dtSeconds, double recordIntervalMS, int recordedFrames) {
    // |timeMult| · dt · 1000.0 (0x408f400000000000) + playCounter.
    playCounter = static_cast<double>(dtSeconds) * 1000.0 + playCounter;
    while (recordIntervalMS <= playCounter) {
        currentFrame = (currentFrame + 1) % recordedFrames;
        playCounter = playCounter - recordIntervalMS;
    }
}

} // namespace oac::app
