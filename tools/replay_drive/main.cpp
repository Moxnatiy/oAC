// replay_drive: a replay car's recorded inputs driven through our physics,
// against the recording — the first measure of the car in motion
// (docs/research/05-replay-drive.md).
//
//   replay_drive [--root <install>] <file.acr> [--car i] [--frames N] [--every k]
//
// What this measures, and its limits (rule 13):
//   * the recording is ReplayRecorder::recordFrame (0x1401609d0) every
//     recordIntervalMS (30 ms = 10 physics steps): gas and brake quantised to
//     a byte (255 · x), steer as a half (degrees: controls.steer · STEER_LOCK,
//     Car::getPhysicsState 0x140270d70), gear as physicsState.gear; no clutch,
//     no handbrake. The inputs are held for the 10 steps of each frame (a
//     choice of this tool, not the original's);
//   * the start is injected — no function of the original sets a car from a
//     replay frame (ReplayManager::stopReplayMode 0x14015b800 only resumes
//     the paused physics): body pose from the frame (replay::fromEuler),
//     linear velocity from the frame, angular velocity estimated from frames
//     0 and 1, hubs re-attached and given the body's point velocity, wheel
//     speeds and engine rpm from the frame, gear set with
//     Drivetrain::setCurrentGear(force); tyre temperatures and pressures,
//     fuel, setup and damage are our defaults, not the recorded car's;
//   * gear changes are applied as setCurrentGear(force) when the recorded
//     gear changes — the original's shift (cut-off, clutch, timing) is not
//     ported;
//   * only this car is simulated: no other cars, no collisions between them.
// So the comparison shows how long our car follows the recorded one, not a
// bit-exact match.

#include "config/ini.h"
#include "model/kn5.h"
#include "physics/car.h"
#include "physics/core.h"
#include "physics/engine.h"
#include "physics/track_surfaces.h"
#include "replay/acr.h"
#include "vfs/car_data.h"
#include "vfs/dlc.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using namespace oac;

namespace {

std::optional<config::Ini> carIni(const vfs::CarData& d, const char* name) {
    const auto b = d.read(name);
    if (!b) return std::nullopt;
    return config::Ini::parse(std::string(b->begin(), b->end()), name);
}

std::optional<model::Kn5File> kn5(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    const std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(in), {}};
    auto r = model::parseKn5(bytes);
    if (!r.file) {
        std::fprintf(stderr, "%s: %s\n", p.string().c_str(), r.error.c_str());
        return std::nullopt;
    }
    return std::move(r.file);
}

core::vec3f halves(const std::array<std::uint16_t, 3>& h) {
    return {replay::halfToFloat(h[0]), replay::halfToFloat(h[1]), replay::halfToFloat(h[2])};
}

core::mat44f pose(const replay::ReplayFrameV15& f) { return replay::fromEuler(halves(f.worldOrientation), f.worldTranslation); }

float len(const core::vec3f& v) { return std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z); }

// The angular velocity that turns R0 into R1 in dt (row vectors: R1 = R0 ·
// D, D = R0ᵀ R1 in world axes as Δ = R0ᵀ·R1 … taken here from the skew part
// of R1·R0ᵀ − I for small steps). An estimate for the injected start only.
core::vec3f angularVelocity(const core::mat44f& a, const core::mat44f& b, float dt) {
    // Rotation rows are the body axes in world space. W = Bᵀ-like delta:
    // d = (b · aᵀ) for row-vector matrices maps a's axes onto b's.
    const float r[3][3] = {{a.M11, a.M12, a.M13}, {a.M21, a.M22, a.M23}, {a.M31, a.M32, a.M33}};
    const float s[3][3] = {{b.M11, b.M12, b.M13}, {b.M21, b.M22, b.M23}, {b.M31, b.M32, b.M33}};
    // m = rᵀ · s (world-frame delta rotation for row vectors).
    float m[3][3];
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) m[i][j] = r[0][i] * s[0][j] + r[1][i] * s[1][j] + r[2][i] * s[2][j];
    // For p' = p · m, a small rotation by ω·dt has m ≈ I + [ω]ₓᵀ.
    return {(m[1][2] - m[2][1]) * 0.5f / dt, (m[2][0] - m[0][2]) * 0.5f / dt, (m[0][1] - m[1][0]) * 0.5f / dt};
}

} // namespace

int main(int argc, char** argv) {
    fs::path root = "Game Files";
    fs::path acr;
    int carIndex = 0, frames = 1000, every = 33;
    // --clutch x: the clutch input for the whole run (1 = engaged, the
    // default; 0 isolates the chassis and tyres from the drivetrain).
    float clutch = 1.0f;
    // --trace n: the body and the tyres for the first n physics steps.
    int traceSteps = 0;
    // --start k: inject the state of frame k instead of frame 0.
    int startFrame = 0;
    // --blankets: the session allowed tyre blankets (PhysicsEngine::
    // allowTyreBlankets) — an assumption about the recorded session, not read
    // from the replay.
    bool blankets = false;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--root" && i + 1 < argc) root = argv[++i];
        else if (a == "--clutch" && i + 1 < argc) clutch = std::strtof(argv[++i], nullptr);
        else if (a == "--trace" && i + 1 < argc) traceSteps = std::atoi(argv[++i]);
        else if (a == "--start" && i + 1 < argc) startFrame = std::atoi(argv[++i]);
        else if (a == "--blankets") blankets = true;
        else if (a == "--car" && i + 1 < argc) carIndex = std::atoi(argv[++i]);
        else if (a == "--frames" && i + 1 < argc) frames = std::atoi(argv[++i]);
        else if (a == "--every" && i + 1 < argc) every = std::atoi(argv[++i]);
        else acr = a;
    }
    if (acr.empty()) {
        std::fprintf(stderr, "usage: replay_drive [--root <install>] <file.acr> [--car i] [--frames N] [--every k]\n");
        return 2;
    }
    std::ifstream in(acr, std::ios::binary);
    const std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(in), {}};
    const auto parsed = replay::parseAcr(bytes);
    if (!parsed.replay) {
        std::fprintf(stderr, "%s\n", parsed.error.c_str());
        return 1;
    }
    const replay::Replay& rp = *parsed.replay;
    if (carIndex < 0 || static_cast<std::size_t>(carIndex) >= rp.cars.size()) return 2;
    const replay::Car& rc = rp.cars[static_cast<std::size_t>(carIndex)];
    const int stepsPerFrame = static_cast<int>(std::lround(rp.recordIntervalMS / 3.0));
    std::printf("replay: track %s, car %d %s, %zu frames, %d physics steps a frame\n", rp.track.c_str(), carIndex,
                rc.model.c_str(), rc.frames.size(), stepsPerFrame);

    physics::PhysicsCore core;
    physics::PhysicsEngine engine(core);
    const fs::path trackDir = root / "content" / "tracks" / rp.track;
    const auto systemSurfaces = config::Ini::load((root / "system" / "data" / "surfaces.ini").string());
    const auto surfaces = config::Ini::load((trackDir / "data" / "surfaces.ini").string());
    const auto models = config::Ini::load((trackDir / "models.ini").string());
    if (!systemSurfaces || !surfaces || !models) return 1;
    physics::TrackSurfaces track(core, *systemSurfaces, *surfaces);
    for (int n = 0; models->hasSection("MODEL_" + std::to_string(n)); ++n) {
        auto file = kn5(trackDir / models->getString("MODEL_" + std::to_string(n), "FILE"));
        if (!file) return 1;
        track.addModel(*file);
    }
    std::printf("track: %zu physics meshes (%zu without a surface)\n", track.meshCount(), track.unmatched());

    const auto keys = vfs::installedDlcKeys(vfs::appManifestFor(root));
    const auto data = vfs::CarData::open(root / "content" / "cars" / rc.model, keys);
    const auto ci = carIni(data, "car.ini"), si = carIni(data, "suspensions.ini"), ti = carIni(data, "tyres.ini"),
               di = carIni(data, "drivetrain.ini"), bi = carIni(data, "brakes.ini"), ei = carIni(data, "engine.ini");
    const auto setupIni = carIni(data, "setup.ini");
    const auto aeroIni = carIni(data, "aero.ini");
    // electronics.ini: the car's TC as the file sets it (PRESENT / ACTIVE) —
    // which assists the recorded session ran is not in the replay (the
    // frame's status bits carry the lights and the DRS, not TC/ABS).
    const auto electronicsIni = carIni(data, "electronics.ini");
    if (!ci || !si || !ti || !di || !bi || !ei) {
        std::fprintf(stderr, "car data missing\n");
        return 1;
    }
    const physics::CurveReader curves = [&data](const std::string& name) -> std::optional<config::Curve> {
        const auto b = data.read(name);
        if (!b) return std::nullopt;
        const std::string text(b->begin(), b->end());
        return data.fromArchive() ? config::Curve::parseDecrypted(text) : config::Curve::parseFile(text);
    };
    // Not in the replay: the session's temperatures. Those of the measured
    // rest runs (26 / 32) — not the benchmark session's (not measured).
    engine.ambientTemperature = 26.0f;
    engine.roadTemperature = 32.0f;
    engine.allowTyreBlankets = blankets;
    physics::Car c(core, engine, track,
                   {&*ci, &*si, &*ti, &*di, &*bi, setupIni ? &*setupIni : nullptr, &*ei, curves, aeroIni ? &*aeroIni : nullptr,
                    electronicsIni ? &*electronicsIni : nullptr});
    c.setupManager().carName = rc.model;
    engine.addCar(&c);
    const float steerLock = ci->getFloat("CONTROLS", "STEER_LOCK").value_or(0.0f);

    // The injected start (see the top of the file).
    if (startFrame < 0 || static_cast<std::size_t>(startFrame) + 1 >= rc.frames.size()) return 2;
    const replay::ReplayFrameV15& f0 = rc.frames[static_cast<std::size_t>(startFrame)];
    const core::mat44f p0 = pose(f0), p1 = pose(rc.frames[static_cast<std::size_t>(startFrame) + 1]);
    const float frameDt = static_cast<float>(rp.recordIntervalMS * 0.001);
    core::mat44f rot = p0;
    rot.M41 = rot.M42 = rot.M43 = 0.0f;
    // The fuel tank body is jointed to the body: it moves with it, keeping
    // its offset in the body's frame (as Car::forcePosition places it with
    // body.localToWorld(fuelTankPos)).
    const core::mat44f b0 = c.body().getWorldMatrix(), t0 = c.fuelTankBody().getWorldMatrix();
    const core::vec3f dt0{t0.M41 - b0.M41, t0.M42 - b0.M42, t0.M43 - b0.M43};
    const core::vec3f tankLocal{dt0.x * b0.M11 + dt0.y * b0.M12 + dt0.z * b0.M13, dt0.x * b0.M21 + dt0.y * b0.M22 + dt0.z * b0.M23,
                                dt0.x * b0.M31 + dt0.y * b0.M32 + dt0.z * b0.M33};
    c.body().setRotation(rot);
    c.body().setPosition(f0.worldTranslation);
    c.fuelTankBody().setRotation(rot);
    c.fuelTankBody().setPosition(c.body().localToWorld(tankLocal));
    const core::vec3f v0 = halves(f0.velocity);
    const core::vec3f w0 = angularVelocity(p0, p1, frameDt);
    c.body().setVelocity(v0);
    c.body().setAngularVelocity(w0);
    for (int i = 0; i < 4; ++i) {
        c.suspension(i).attach();
        const core::mat44f h = c.suspension(i).hub().getWorldMatrix();
        c.suspension(i).hub().setVelocity(c.body().getPointVelocity({h.M41, h.M42, h.M43}));
        // Tyre::reset leaves isLocked = true, which zeroes the speed on the
        // first step (Tyre::updateAngularSpeed): a rolling car is not locked.
        c.tyre(i).statusForDrivetrain().angularVelocity = replay::halfToFloat(f0.wheelAngularSpeed[static_cast<std::size_t>(i)]);
        c.tyre(i).statusForDrivetrain().isLocked = false;
    }
    // The driven wheels (RWD: 2 left, 3 right) take their speed from the
    // drivetrain's output shafts; the drive shaft between them.
    {
        auto& dtn = c.drivetrain();
        dtn.outShaftL.velocity = replay::halfToFloat(f0.wheelAngularSpeed[2]);
        dtn.outShaftR.velocity = replay::halfToFloat(f0.wheelAngularSpeed[3]);
        dtn.drive.velocity = (dtn.outShaftL.velocity + dtn.outShaftR.velocity) * 0.5;
    }
    int gear = f0.gear;
    c.drivetrain().setCurrentGear(gear, true, f0.gas / 255.0f);
    // rpm → rad/s: the inverse of Drivetrain's · 0.15915507 · 60.
    c.drivetrain().engine.velocity = replay::halfToFloat(f0.engineRPM) / (0.15915507 * 60.0);
    c.drivetrain().rootVelocity = c.drivetrain().engine.velocity;
    std::printf("start: pos %.3f %.3f %.3f, speed %.2f km/h, rpm %.0f, gear %d, ω %.3f %.3f %.3f\n", f0.worldTranslation.x,
                f0.worldTranslation.y, f0.worldTranslation.z, len(v0) * 3.6f, replay::halfToFloat(f0.engineRPM), gear, w0.x,
                w0.y, w0.z);

    std::printf("%6s %7s | %9s %9s | %8s %8s | %6s %6s | %4s %4s %4s %4s\n", "frame", "t s", "posErr m", "latErr m",
                "km/h rec", "km/h us", "rpm rec", "rpm us", "gas", "brk", "steer", "gear");
    double t = 0.0;
    float firstOver1m = -1.0f;
    const int last = std::min(startFrame + frames, static_cast<int>(rc.frames.size()) - 1);
    for (int k = startFrame; k < last; ++k) {
        const replay::ReplayFrameV15& f = rc.frames[static_cast<std::size_t>(k)];
        c.controls.gas = f.gas / 255.0f;
        c.controls.brake = f.brake / 255.0f;
        c.controls.clutch = clutch;
        c.controls.steer = steerLock != 0.0f ? replay::halfToFloat(f.steer) / steerLock : 0.0f;
        if (f.gear != gear) {
            gear = f.gear;
            c.drivetrain().setCurrentGear(gear, true, c.controls.gas);
        }
        for (int s = 0; s < stepsPerFrame; ++s) {
            t += 3.0;
            engine.step(0.003f, t, t);
            if (traceSteps > 0) {
                --traceSteps;
                const core::mat44f b = c.body().getWorldMatrix();
                const core::vec3f bv = c.body().getVelocity();
                std::printf("trace t %.3f body %.3f %.3f %.3f v %.2f %.2f %.2f |", t / 1000.0, b.M41, b.M42, b.M43, bv.x, bv.y, bv.z);
                for (int i = 0; i < 4; ++i) {
                    const auto& ts = c.tyre(i).status();
                    std::printf(" [%d] load %.0f d %.3f w %.1f", i, ts.load, ts.depth, ts.angularVelocity);
                }
                std::printf("\n");
            }
        }
        const replay::ReplayFrameV15& g = rc.frames[static_cast<std::size_t>(k + 1)];
        const core::mat44f m = c.body().getWorldMatrix();
        const core::vec3f d{m.M41 - g.worldTranslation.x, m.M42 - g.worldTranslation.y, m.M43 - g.worldTranslation.z};
        // The error across the recorded car's heading (its row 1, right).
        const core::mat44f pg = pose(g);
        const float lat = d.x * pg.M11 + d.y * pg.M12 + d.z * pg.M13;
        const float err = len(d);
        const float tRun = static_cast<float>(k + 1 - startFrame) * frameDt;
        if (firstOver1m < 0.0f && err > 1.0f) firstOver1m = tRun;
        if ((k + 1 - startFrame) % every == 0 || k + 1 == last) {
            std::printf("%6d %7.2f | %9.3f %9.3f | %8.2f %8.2f | %6.0f %6.0f | %4u %4u %5.1f %2d\n", k + 1, tRun, err,
                        lat, len(halves(g.velocity)) * 3.6f, c.getSpeed() * 3.6f, replay::halfToFloat(g.engineRPM),
                        c.drivetrain().getEngineRPM(), f.gas, f.brake, replay::halfToFloat(f.steer), gear);
        }
    }
    std::printf("position error first above 1 m at %.2f s\n", firstOver1m);
    return 0;
}
