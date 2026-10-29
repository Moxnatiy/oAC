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

#include "../ode_oracle/oracle_case.h"
#include "../ode_oracle/sctm_snapshot.h"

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

// AIDriver::stepSuperhuman's traction cut (0x1402a2a60), for an RWD car,
// with the humanizer's tractionMistake taken as 0 (AI_LEVEL 100) and the
// car not on the pit spline. m = the larger ndSlip of the driven pair
// (RaceEngineer::getRight/LeftDrivenTyre: 3, 2). The limit is 1.0f, or
// oversteerTCMult when the front pair's largest ndSlip is below the rear
// pair's. While raceStartFlag (set by stepGasBrakeStart 0x1402a1637): the
// limit is 4.0f (0x40800000), below 20 km/h (20 − kmh) · 10 + 4, the factor
// 0.5f instead of 0.2f (0x3e4ccccd), and the flag clears above 50 km/h
// (0x42480000). With m above the limit and kmh > 5 (0x40a00000): gas =
// clamp(factor · gasRequest, 0, 1). kmh = Car::getSpeed · 3.6f (0x40666666).
// AIDriver::stepSuperhuman's own ABS (0x1402a2a60, first part): every tyre's
// absOverride = 1, then 0 when its ndSlip > 1 and it is driven or carries
// more than 0.05f (0x3d4ccccd) of the four loads — with useAbs or no
// brake mistake pending (the humanizer is taken as off: always).
void aiAbs(physics::Car& c) {
    float total = 0.0f;
    for (int i = 0; i < 4; ++i) total = c.tyre(i).status().load + total;
    for (int i = 0; i < 4; ++i) {
        const auto& s = c.tyre(i).status();
        c.tyre(i).absOverrideRef() = 1.0f;
        if (1.0f < s.ndSlip && (c.tyre(i).driven() || 0.05f < s.load / total)) c.tyre(i).absOverrideRef() = 0.0f;
    }
}

float aiTractionCut(physics::Car& c, float gasRequest, float oversteerTCMult, bool& raceStartFlag) {
    const float nd0 = c.tyre(0).status().ndSlip, nd1 = c.tyre(1).status().ndSlip;
    const float nd2 = c.tyre(2).status().ndSlip, nd3 = c.tyre(3).status().ndSlip;
    const float front = nd0 < nd1 ? nd1 : nd0;
    const float rear = nd2 < nd3 ? nd3 : nd2;
    const float driven = nd2 < nd3 ? nd3 : nd2;
    float limit = 1.0f;
    if (front < rear) limit = oversteerTCMult;
    const float kmh = c.getSpeed() * 3.6f;
    float factor = 0.2f;
    if (raceStartFlag) {
        limit = 4.0f;
        if (kmh < 20.0f) limit = (20.0f - kmh) * 10.0f + 4.0f;
        factor = 0.5f;
        if (50.0f < c.getSpeed() * 3.6f) raceStartFlag = false;
    }
    float gas = gasRequest;
    if (limit < driven && 5.0f < kmh) gas = factor * gasRequest;
    return gas > 1.0f ? 1.0f : (gas < 0.0f ? 0.0f : gas);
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
    // --sctm-case <prefix> --sctm-frame k --sctm-tyre i: the first
    // SCTM::solve of tyre i during frame k as an op-7 case (<prefix>.case)
    // and our output (<prefix>.ours), for tools/ode_oracle.
    std::string sctmPrefix;
    int sctmFrame = -1, sctmTyre = 2;
    // --compound n: the tyre compound (log.txt prints it for AI cars: "AI
    // car: 1 setting compound: 1"); default 0.
    int compound = 0;
    // --tyres: per printed frame, the rear tyres' recorded slipRatio, ndSlip,
    // load (ReplayFrame halves) beside ours.
    bool tyreColumns = false;
    // --blankets: the session allowed tyre blankets (PhysicsEngine::
    // allowTyreBlankets) — an assumption about the recorded session, not read
    // from the replay.
    bool blankets = false;
    // --ai: the recorded car was driven by the AI. AIDriver::AIDriver
    // (0x140298c60, 0x140299f76..0x140299ffc) changes its car: useAbs =
    // abs.isPresent && abs.isActive, then abs.isActive = false,
    // tractionControl.isActive = false, autoShift.isActive = false,
    // autoClutch.useAutoOnStart = useAutoOnChange = true,
    // Drivetrain::forceAutoCutoffTime(0), autoBlip.isActive = true,
    // brakeSystem.brakePowerMultiplier = 1. All but forceAutoCutoffTime and
    // the brake multiplier are set here.
    //
    // And every physics step AIDriver::acquireControls ends in
    // stepSuperhuman (0x1402a2a60), which cuts the gas on wheelspin — the
    // recording samples controls.gas once per 30 ms frame, so a cut shows
    // as a frame's gas of 51 = (char)(255 · 0.2 · 1). With --ai the tool
    // repeats the cut every step (see aiTractionCut below);
    // --ai-oversteer f is the AIDriver's oversteerTCMult, which log.txt
    // prints ("AI OVERSTEER FACTOR: %f", AIDriver::AIDriver 0x14029a393).
    bool ai = false;
    float aiOversteer = 1.0f;
    // --forced-gears: each recorded gear forced at once (setCurrentGear force)
    // instead of the paddle requests.
    bool forcedGears = false;
    bool lerpSteer = false;
    // --assists c,b,s (each 0 or 1): the player's AUTO_CLUTCH, AUTO_BLIP,
    // AUTO_SHIFTER as DrivingAssistManager's ctor (0x1400fbd90) applies
    // cfg/assists.ini to car 0: CarAvatar::setAutoClutchEnabled (0x1400d9ce0:
    // useAutoOnStart, and useAutoOnChange = true when on; KEYBOARD and X360
    // input force it on), setAutoBlip (0x1400d9c50 → autoBlip.isActive; off
    // with isShifterSupported also zeroes autoCutOffTime), setAutoShifter
    // (0x1400d9d50 → autoShift.isActive). The recording's assists are not
    // known: off unless given. Ignored with --ai.
    bool assistClutch = false, assistBlip = false, assistShifter = false;
    // --clock-start ms: physicsTime at the first step. AutoBlip compares the
    // absolute clock with blipStartTime (0 from init), so a clock from 0
    // blips in the first blipPerformTime ms. Default: the start frame's time
    // in the recording (start · recordIntervalMS) — the original's clock is
    // at least that.
    double clockStart = -1.0;
    // --setup NAME=value (repeatable): a setup item set and attached, as the
    // setup screen would — e.g. WING_1=1, which log.txt shows the AI
    // choosing ("Setup change … WING_1 from 2 to 1").
    std::vector<std::pair<std::string, float>> setupValues;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--root" && i + 1 < argc) root = argv[++i];
        else if (a == "--clutch" && i + 1 < argc) clutch = std::strtof(argv[++i], nullptr);
        else if (a == "--trace" && i + 1 < argc) traceSteps = std::atoi(argv[++i]);
        else if (a == "--start" && i + 1 < argc) startFrame = std::atoi(argv[++i]);
        else if (a == "--sctm-case" && i + 1 < argc) sctmPrefix = argv[++i];
        else if (a == "--sctm-frame" && i + 1 < argc) sctmFrame = std::atoi(argv[++i]);
        else if (a == "--sctm-tyre" && i + 1 < argc) sctmTyre = std::atoi(argv[++i]);
        else if (a == "--compound" && i + 1 < argc) compound = std::atoi(argv[++i]);
        else if (a == "--tyres") tyreColumns = true;
        else if (a == "--blankets") blankets = true;
        else if (a == "--ai") ai = true;
        else if (a == "--forced-gears") forcedGears = true;
        else if (a == "--lerp-steer") lerpSteer = true;
        else if (a == "--assists" && i + 1 < argc) {
            const std::string v = argv[++i];
            assistClutch = v.size() > 0 && v[0] == '1';
            assistBlip = v.size() > 2 && v[2] == '1';
            assistShifter = v.size() > 4 && v[4] == '1';
        }
        else if (a == "--clock-start" && i + 1 < argc) clockStart = std::atof(argv[++i]);
        else if (a == "--ai-oversteer" && i + 1 < argc) aiOversteer = std::strtof(argv[++i], nullptr);
        else if (a == "--setup" && i + 1 < argc) {
            const std::string kv = argv[++i];
            const auto eq = kv.find('=');
            if (eq != std::string::npos) setupValues.emplace_back(kv.substr(0, eq), std::strtof(kv.c_str() + eq + 1, nullptr));
        }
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
                    electronicsIni ? &*electronicsIni : nullptr, nullptr, nullptr, nullptr, rc.model});
    c.setupManager().carName = rc.model;
    // The recorded fuel: the frame's byte is (char)(255 · fuel / maxFuel)
    // (recordFrame), so fuel ≈ byte / 255 · [FUEL] MAX_FUEL — to 1/255 of
    // the tank (0.47 l for 120 l): an approximation of the recorded mass.
    {
        const float maxFuel = ci->getFloat("FUEL", "MAX_FUEL").value_or(0.0f);
        const std::uint8_t fb = rc.frames[static_cast<std::size_t>(std::max(startFrame, 0))].fuel;
        if (maxFuel > 0.0f) c.setRequestedFuel(fb / 255.0f * maxFuel, true);
    }
    for (int i = 0; i < 4; ++i) c.tyre(i).setCompound(compound);
    if (ai) {
        c.tractionControl().isActive = false;
        c.abs().isActive = false;
        c.autoShift().isActive = false;
        c.autoClutch().useAutoOnStart = true;
        c.autoClutch().useAutoOnChange = true;
        c.autoBlip().isActive = true;
        // AIDriver::acquireControls (0x14029baa0): stabilityControl.useBeta
        // on; its gain is set per step below.
        c.stabilityControl().useBeta = true;
    } else {
        c.autoClutch().useAutoOnStart = assistClutch;
        if (assistClutch) c.autoClutch().useAutoOnChange = true;
        c.autoBlip().isActive = assistBlip;
        if (!assistBlip && c.drivetrain().isShifterSupported) c.drivetrain().autoCutOffTime = 0.0;
        c.autoShift().isActive = assistShifter;
    }
    // The injected start is a car on the move: the autoclutch's signal is
    // injected engaged (1), else it would slip the clutch from 0 over the
    // first 1 / clutchSpeed s.
    c.autoClutch().clutchValueSignal = 1.0f;
    for (const auto& [name, value] : setupValues) {
        physics::SetupItem* item = c.setupManager().find(name);
        if (!item) {
            std::fprintf(stderr, "no setup item %s\n", name.c_str());
            return 1;
        }
        item->newValue = value;
        item->attached = true;
    }
    // Applied now (SetupManager::step), before the injected state — the
    // recorded car had its setup from the start.
    if (!setupValues.empty()) c.setupManager().step();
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
        // Tyre::reset leaves isLocked = true and oldAngularVelocity = 0; either
        // zeroes the speed on the first step (Tyre::updateAngularSpeed locks a
        // wheel whose sign changed): a rolling car is not locked.
        c.tyre(i).injectAngularVelocity(replay::halfToFloat(f0.wheelAngularSpeed[static_cast<std::size_t>(i)]));
    }
    // The driven wheels (RWD: 2 left, 3 right) take their speed from the
    // drivetrain's output shafts; the drive shaft between them.
    {
        auto& dtn = c.drivetrain();
        dtn.outShaftL.velocity = replay::halfToFloat(f0.wheelAngularSpeed[2]);
        dtn.outShaftR.velocity = replay::halfToFloat(f0.wheelAngularSpeed[3]);
        dtn.drive.velocity = (dtn.outShaftL.velocity + dtn.outShaftR.velocity) * 0.5;
    }
    // The AI's raceStartFlag: set on the grid by stepGasBrakeStart, cleared
    // above 50 km/h — taken as set when the injected start is slower than
    // that (an AI race's car passes 50 km/h once, after the start).
    bool raceStartFlag = ai && len(halves(f0.velocity)) * 3.6f <= 50.0f;
    int gear = f0.gear;
    c.drivetrain().setCurrentGear(gear, true, f0.gas / 255.0f);
    // The injected gear is not a shift: Drivetrain::step2WD re-aligns the
    // shaft speeds (reallignSpeeds) when lastRatio differs from the ratio, so
    // the start would lose the injected speeds. lastRatio = finalRatio ·
    // the gear's ratio (step2WD's ratio).
    c.drivetrain().lastRatio = static_cast<double>(c.drivetrain().finalRatio) * c.drivetrain().getCurrentGear().ratio;
    // rpm → rad/s: the inverse of Drivetrain's · 0.15915507152579872 · 60
    // (0x1404f67e8).
    c.drivetrain().engine.velocity = replay::halfToFloat(f0.engineRPM) / (0.15915507152579872 * 60.0);
    c.drivetrain().rootVelocity = c.drivetrain().engine.velocity;
    std::printf("start: pos %.3f %.3f %.3f, speed %.2f km/h, rpm %.0f, gear %d, ω %.3f %.3f %.3f\n", f0.worldTranslation.x,
                f0.worldTranslation.y, f0.worldTranslation.z, len(v0) * 3.6f, replay::halfToFloat(f0.engineRPM), gear, w0.x,
                w0.y, w0.z);

    std::printf("%6s %7s | %9s %9s | %8s %8s | %6s %6s | %11s %11s | %4s %4s %4s %4s\n", "frame", "t s", "posErr m",
                "latErr m", "km/h rec", "km/h us", "rpm rec", "rpm us", "wF rec/us", "wR rec/us", "gas", "brk", "steer",
                "gear");
    double t = clockStart >= 0.0 ? clockStart : std::max(startFrame, 0) * rp.recordIntervalMS;
    std::printf("clock start %.0f ms\n", t);
    float firstOver1m = -1.0f;
    const int last = std::min(startFrame + frames, static_cast<int>(rc.frames.size()) - 1);
    int currentFrame = -1;
    bool sctmDone = false;
    if (!sctmPrefix.empty()) {
        physics::SCTM::solveHook = [&](const physics::SCTM& s, const physics::SCTM::Input& in, const physics::SCTM::Output* out) {
            if (sctmDone || currentFrame != sctmFrame || in.tyreIndex != sctmTyre) return;
            if (!out) {
                oracle::writeBlob(sctmPrefix + ".case", oracle::sctmCase(s, in));
                std::printf("--sctm-case: frame %d tyre %d: load %.1f slipRatio %.4f slipAngle %.4f speed %.3f -> %s.case\n",
                            sctmFrame, sctmTyre, in.load, in.slipRatio, in.slipAngleRAD, in.speed, sctmPrefix.c_str());
            } else {
                oracle::writeBlob(sctmPrefix + ".ours", oracle::sctmOurs(*out));
                sctmDone = true;
            }
        };
    }
    for (int k = startFrame; k < last; ++k) {
        currentFrame = k;
        const replay::ReplayFrameV15& f = rc.frames[static_cast<std::size_t>(k)];
        c.controls.gas = f.gas / 255.0f;
        c.controls.brake = f.brake / 255.0f;
        c.controls.clutch = clutch;
        c.controls.steer = steerLock != 0.0f ? replay::halfToFloat(f.steer) / steerLock : 0.0f;
        c.controls.gearUp = c.controls.gearDn = false;
        if (f.gear != gear) {
            if (forcedGears) {
                c.drivetrain().setCurrentGear(f.gear, true, c.controls.gas);
            } else {
                // The paddles behind the recorded gear: a change shows as N (1)
                // for the change time, then the new gear; the target is the
                // next recorded gear other than N. A paddle press per change,
                // through GearChanger and Drivetrain::gearUp / gearDown.
                int target = f.gear;
                for (int j = k; target == 1 && j < static_cast<int>(rc.frames.size()); ++j) target = rc.frames[static_cast<std::size_t>(j)].gear;
                const int from = gear == 1 ? c.drivetrain().currentGear : gear;
                if (gear == 1 && f.gear != 1 && c.drivetrain().currentGear == 1 && !c.drivetrain().isChangingGear()) {
                    // Out of a standing N (the grid): the request ran while the
                    // recording still showed N — the gear is engaged now.
                    c.drivetrain().setCurrentGear(f.gear, true, c.controls.gas);
                } else if (!(f.gear != 1 && gear == 1 && c.drivetrain().isChangingGear())) {
                    if (target > from) c.controls.gearUp = true;
                    else if (target < from) c.controls.gearDn = true;
                }
            }
            gear = f.gear;
        }
        // The AI's request behind the recorded gas: a frame caught on a cut
        // records factor · request, so 51 (0.2 · 255) and, while the start
        // flag holds, 127 (0.5 · 255) are taken as a full request — an
        // inference of the tool, not read from the replay.
        float gasRequest = f.gas / 255.0f;
        if (ai && (f.gas == 51 || (raceStartFlag && f.gas == 127))) gasRequest = 1.0f;
        // AIDriver::stepGasBrake (0x1402a11fa..0x1402a1287): with a gas
        // request (or the rpm at 0.99 of rpmDamageThreshold, which forces gas
        // 0.5), no brake and the driver not engaged with another car, every
        // tyre's aiMult = 1.001f; else ultraGrip (1.0f, the ctor's
        // 0x140298dc6). isEngaged is taken as false (one car, no contact),
        // and the frame's recorded gas and brake stand for the requests.
        if (ai) {
            const bool overRev = c.drivetrain().getEngineRPM() >= c.drivetrain().acEngine.rpmDamageThreshold * 0.99f;
            const float mult = ((0.0f < gasRequest || overRev) && f.brake == 0) ? 1.001f : 1.0f;
            for (int i = 0; i < 4; ++i) c.tyre(i).aiMult() = mult;
        }
        for (int s = 0; s < stepsPerFrame; ++s) {
            t += 3.0;
            if (lerpSteer && steerLock != 0.0f) {
                // --lerp-steer: the steer blended linearly to the next frame's
                // over the frame's steps (as the replay's playback blends it).
                const float a = replay::halfToFloat(f.steer), b = replay::halfToFloat(rc.frames[static_cast<std::size_t>(k + 1)].steer);
                c.controls.steer = ((b - a) * (static_cast<float>(s) / static_cast<float>(stepsPerFrame)) + a) / steerLock;
            }
            if (ai) {
                aiAbs(c);
                c.controls.gas = aiTractionCut(c, gasRequest, aiOversteer, raceStartFlag);
                // AIDriver::acquireControls: stabilityControl.gain = 0 while
                // physicsTime − lastCollisionTime <= 1000.0 (0x408f400000000000),
                // else 2.0. Collisions are not ported: lastCollisionTime 0.
                c.stabilityControl().gain = engine.physicsTime() - 0.0 <= 1000.0 ? 0.0f : 2.0f;
            }
            engine.step(0.003f, t, t);
            if (traceSteps > 0) {
                --traceSteps;
                const core::mat44f b = c.body().getWorldMatrix();
                const core::vec3f bv = c.body().getVelocity();
                std::printf("trace t %.3f body %.3f %.3f %.3f v %.2f %.2f %.2f eo %.2f tq %.1f |", t / 1000.0, b.M41, b.M42,
                            b.M43, bv.x, bv.y, bv.z, static_cast<double>(c.drivetrain().acEngine.electronicOverride),
                            c.drivetrain().acEngine.status.outTorque);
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
            // Wheel speeds: the mean of the front pair and of the rear pair.
            const float wFr = (replay::halfToFloat(g.wheelAngularSpeed[0]) + replay::halfToFloat(g.wheelAngularSpeed[1])) * 0.5f;
            const float wRr = (replay::halfToFloat(g.wheelAngularSpeed[2]) + replay::halfToFloat(g.wheelAngularSpeed[3])) * 0.5f;
            const float wFo = (c.tyre(0).status().angularVelocity + c.tyre(1).status().angularVelocity) * 0.5f;
            const float wRo = (c.tyre(2).status().angularVelocity + c.tyre(3).status().angularVelocity) * 0.5f;
            // The yaw error: the angle from the recorded heading (row 3 on the
            // ground plane) to ours, degrees, positive to the left.
            const float yawRec = std::atan2(pg.M31, pg.M33), yawUs = std::atan2(m.M31, m.M33);
            float dyaw = (yawUs - yawRec) * 57.29578f;
            if (dyaw > 180.0f) dyaw -= 360.0f;
            if (dyaw < -180.0f) dyaw += 360.0f;
            std::printf("%6d %7.2f | %9.3f %9.3f | %8.2f %8.2f | %6.0f %6.0f | %5.1f/%5.1f %5.1f/%5.1f | %4u %4u %5.1f %2d | yaw %6.2f\n",
                        k + 1, tRun, err, lat, len(halves(g.velocity)) * 3.6f, c.getSpeed() * 3.6f,
                        replay::halfToFloat(g.engineRPM), c.drivetrain().getEngineRPM(), wFr, wFo, wRr, wRo, f.gas, f.brake,
                        replay::halfToFloat(f.steer), gear, dyaw);
            if (tyreColumns) {
                for (int i = 2; i < 4; ++i) {
                    const auto& ts = c.tyre(i).status();
                    const auto idx = static_cast<std::size_t>(i);
                    const auto& th = c.tyre(i).thermalModel();
                    std::printf("        tyre %d: slipRatio %.3f/%.3f ndSlip %.3f/%.3f load %.0f/%.0f Fx us %.0f "
                                "(core %.1f C, thermalMultD %.3f, psi %.2f)\n",
                                i, replay::halfToFloat(g.slipRatio[idx]), ts.slipRatio, replay::halfToFloat(g.ndSlip[idx]),
                                ts.ndSlip, replay::halfToFloat(g.load[idx]), ts.load, ts.Fx, th.coreTemp, th.thermalMultD,
                                ts.pressureDynamic);
                }
            }
        }
    }
    std::printf("position error first above 1 m at %.2f s\n", firstOver1m);
    return 0;
}
