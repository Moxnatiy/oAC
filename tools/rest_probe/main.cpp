// rest_probe: our engine's car standing in the pit, logged like the original.
//
//   rest_probe [--root <install>] [--car lotus_elise_sc] [--track magione]
//              [--seconds 120] [--out captures/ours_rest.oacshm] [--trace <file.tsv>] [--shift 0]
//
// --trace: per step and per tyre, what the page does not carry (slip ratio
// and angle, Fx, Fy, the road-frame velocities, the feedback torque) — ours
// only, for finding which internal quantity differs.
//
// Builds the track's physics surfaces from its kn5 files, the car from its
// data.acd, spawns the car at PIT 0 as the original does (goToSpawnPosition:
// the spawn set's ground point, forceRotation, forcePosition — twice, as its
// log.txt shows), applies the setup screen, and runs PhysicsEngine steps of
// 3 ms. Writes an OACSHM01 log whose physics pages carry what our engine
// computes today; packetId is the step number. Compare with the original's
// log: telemetry_diff / shm_log_info.

#include "config/ini.h"
#include "core/crt.h"
#include "core/transform.h"
#include "model/kn5.h"
#include "model/kn5_flatten.h"
#include "physics/car.h"
#include "physics/core.h"
#include "physics/driving_assists.h"
#include "physics/engine.h"
#include "physics/session_setup.h"
#include "physics/session.h"
#include "physics/track_surfaces.h"
#include "telemetry/pages.h"
#include "telemetry/recorded_controls.h"
#include "telemetry/shm_log_format.h"
#include "vfs/car_data.h"
#include "vfs/dlc.h"

#include "../ode_oracle/oracle_case.h"
#include "../ode_oracle/world_snapshot.h"
#include "../ode_oracle/component_snapshot.h"
#include "../ode_oracle/sctm_snapshot.h"
#include "../ode_oracle/car_case.h"
#include "../ode_oracle/suspension_case.h"
#include "../ode_oracle/tyre_case.h"
#include "../ode_oracle/collide_case.h"

#include <ode/openasetto.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <map>
#include <optional>
#include <fstream>
#include <iterator>
#include <string>

namespace fs = std::filesystem;
using namespace oac;

namespace {

std::string lcpCasePath;      // --lcp-case
std::string worldCasePrefix;  // --world-case
int worldStep = 0;            // --world-step
std::string componentCasePrefix, componentGroup = "suspensions"; // --component-case, --component-group
int componentStep = 0; // --component-step: which logged step (0 = the first)
std::string buildCasePrefix; // --build-case
int buildIndex = 0;          // --build-index: which suspension (0..3)
std::string massCasePath;    // --mass-case
bool bboxContacts = false;   // --bbox-contacts 1
std::string rayCasePath;     // --ray-case (uses --sctm-step / --sctm-tyre)
std::string collideCasePrefix; // --collide-case <prefix> <from> <to>
int collideFrom = 0, collideTo = -1;
int lcpFrom = -1, lcpTo = -1; // --lcp-steps <from> <to>: every LCP of those logged steps
int lcpStep = -1;             // the logged step the LCP hook is in (with --lcp-steps)
std::string sctmCasePrefix;  // --sctm-case
std::string tyreCasePrefix;  // --tyre-case
std::string tyreCaseFn = "addTyreForcesV10"; // --tyre-fn: which of Tyre::step's calls
std::string steerCasePrefix; // --steer-case
std::string carImagePath;    // --car-image <file>
std::string batchDir;        // --batch-cases <dir> <from> <to>
int batchFrom = 0, batchTo = -1;
int sctmStep = 0, sctmTyre = 2; // --sctm-step (logged step), --sctm-tyre (0..3)

// The ODE LCP hook: writes the first LCP it sees as an oracle case (op 2,
// dSolveLCP whole — tools/ode_oracle/oracle_case.h), then unhooks itself.
// Note: ODE 0.13.1's stepper passes nub = the number of fully unbounded
// *joints*, not rows (step.cpp stage 0: mix_start - unb_start), so with
// joints of more than one row the general Dantzig path runs even when every
// row is unbounded — acs.exe's stepper does the same.
// With --lcp-steps every LCP of those steps goes to <path>_<step>_<i>.case.
void captureLcp(int n, int nskip, int nub, const dReal* A, const dReal* b, const dReal* lo, const dReal* hi, const int* findex) {
    std::string path = lcpCasePath;
    if (lcpFrom < 0) dOpenAsettoSetLcpHook(nullptr);
    else {
        static int index = 0;
        if (lcpStep < lcpFrom || lcpStep > lcpTo) return;
        path = lcpCasePath + "_" + std::to_string(lcpStep) + "_" + std::to_string(index++) + ".case";
    }
    oracle::Blob c;
    c.op = oracle::kOpLcp;
    c.arrays = {oracle::Array::scalar(n), oracle::Array::scalar(nub), oracle::Array::f32(A, static_cast<std::size_t>(n) * nskip),
                oracle::Array::f32(b, static_cast<std::size_t>(n)), oracle::Array::f32(lo, static_cast<std::size_t>(n)),
                oracle::Array::f32(hi, static_cast<std::size_t>(n)),
                oracle::Array::i32(findex, findex ? static_cast<std::size_t>(n) : 0)};
    if (!oracle::writeBlob(path, c)) std::fprintf(stderr, "--lcp-case: cannot write %s\n", path.c_str());
    else std::printf("--lcp-case: LCP n %d nub %d -> %s\n", n, nub, path.c_str());
}

} // namespace

int main(int argc, char** argv) {
    fs::path root = "Game Files";
    std::string car = "lotus_elise_sc", track = "magione", out = "captures/ours_rest.oacshm", trace;
    // 120 s: at rest the car sleeps (Car::step stops the body every step),
    // which makes the last of the settling slow — compare from 90 s on.
    double seconds = 120.0;
    float shift = 0.0f; // a world x and z offset of the start, m (to test how the rest depends on placement)
    int ulpY = 0;       // --ulp-y n: the respawn's spawn height moved by n float steps (a sensitivity test)
    int ulpDir = 0, ulpDirY = 0, ulpDirZ = 0; // --ulp-dir/-y/-z n: the respawn's facing direction moved by n float steps (idem)
    long between = 0;   // physics steps between the two spawns
    double respawn = 0.0; // seconds before a respawn; the log starts at the respawn (0: no respawn)
    // --respawn-steps N: the steps before the respawn as a count (it wins over
    // --respawn's seconds). The original's count is its respawn packet + 300:
    // SharedMemoryWriter::updatePhysics (0x140186ef0) only counts its first
    // 300 calls, then writes packet 0. It decides the phase of every
    // component that steps on an accumulated time — ABS::step and
    // TractionControl's RATE_HZ ticks — which the respawn keeps.
    long respawnSteps = -1;
    // --race-ini <file>: the session's race.ini through applyRaceIni
    // (RaceManager::initOffline's [TEMPERATURE], PENALTIES, [WIND]) instead
    // of the measured runs' 26 / 32 set by hand.
    std::string raceIniPath;
    // --seed-main / --seed-physics n: the two CRT rand states (core/random.h)
    // — the original seeds them from the clock; fixed here so runs repeat.
    // --clock-start ms: physicsTime before the first step (the original's
    // ksGetTime() at PhysicsEngine's ctor; 0 here).
    std::uint32_t seedMain = 1, seedPhysics = 1;
    double clockStart = 0.0;
    // --race-start <startTimeMS> <physicsTime> <step>: the original's race
    // start (RaceManager::startRace → PhysicsEngine::sessionInfo.startTimeMS,
    // drive + 10 s ± rand) with its physicsTime at stepCounter <step>, as
    // ac_transponder_probe prints them; moved onto our clock (physicsTime =
    // clockStart + 3 ms a step, as PhysicsDriveThread::run advances it) and
    // set as the session's startTimeMS. Without it 0: the race clock runs
    // from the first step.
    // --locator-log <file>: after every step, the step counter and car 0's
    // SplineLocator (currentIndex, normalizedPos and offset as bits,
    // isOutsideLimits) — ac_transponder_probe's `loc` lines, for
    // tools/ac_transponder_probe/loc_cmp.py.
    std::string locatorLogPath;
    bool raceStartGiven = false;
    double raceStartMS = 0.0, raceStartPhysicsTime = 0.0;
    std::uint32_t raceStartStep = 0;
    // --assists-ini / --controls-ini <file>: what DrivingAssistManager reads
    // (cfg/assists.ini, cfg/controls.ini); by default the measured bottle's.
    const std::string bottleCfg = std::string(std::getenv("HOME") ? std::getenv("HOME") : "") +
                                  "/Library/Application Support/CrossOver/Bottles/assettocorsa/drive_c/users/crossover/"
                                  "Documents/Assetto Corsa/cfg/";
    std::string assistsIniPath = bottleCfg + "assists.ini", controlsIniPath = bottleCfg + "controls.ini";
    // --inputs <log> --inputs-offset N: a driven case (docs/research/
    // 06-driven-case.md) — before logged step s, the controls are the
    // original's page N + s (gas, brake, steer; telemetry/recorded_controls).
    std::string inputsPath;
    long inputsOffset = 0;
    float preBrake = 1.0f;
    // --inject-anchors <case> <j,j,…>: a diagnostic — right before the logged
    // steps, the anchors (dxJointDBall anchor1, anchor2: bytes 0x88..0xa8) of
    // these joints (creation order) taken from an op-3 world case, e.g. the
    // original's (tools/ac_world_dump).
    std::string injectCase, injectJoints;
    for (int i = 1; i + 1 < argc; i += 2) {
        const std::string a = argv[i];
        if (a == "--root") root = argv[i + 1];
        else if (a == "--race-ini") raceIniPath = argv[i + 1];
        else if (a == "--assists-ini") assistsIniPath = argv[i + 1];
        else if (a == "--inputs") inputsPath = argv[i + 1];
        else if (a == "--inputs-offset") inputsOffset = std::atol(argv[i + 1]);
        else if (a == "--pre-brake") preBrake = static_cast<float>(std::atof(argv[i + 1]));
        else if (a == "--inject-anchors" && i + 2 < argc) {
            injectCase = argv[i + 1];
            injectJoints = argv[i + 2];
            ++i;
        }
        else if (a == "--locator-log") locatorLogPath = argv[i + 1];
        else if (a == "--race-start" && i + 3 < argc) {
            raceStartGiven = true;
            raceStartMS = std::strtod(argv[i + 1], nullptr);
            raceStartPhysicsTime = std::strtod(argv[i + 2], nullptr);
            raceStartStep = static_cast<std::uint32_t>(std::strtoul(argv[i + 3], nullptr, 0));
            i += 2;
        }
        else if (a == "--controls-ini") controlsIniPath = argv[i + 1];
        else if (a == "--seed-main") seedMain = static_cast<std::uint32_t>(std::strtoul(argv[i + 1], nullptr, 0));
        else if (a == "--seed-physics") seedPhysics = static_cast<std::uint32_t>(std::strtoul(argv[i + 1], nullptr, 0));
        else if (a == "--clock-start") clockStart = std::atof(argv[i + 1]);
        else if (a == "--car") car = argv[i + 1];
        else if (a == "--track") track = argv[i + 1];
        else if (a == "--seconds") seconds = std::atof(argv[i + 1]);
        else if (a == "--out") out = argv[i + 1];
        else if (a == "--trace") trace = argv[i + 1];
        else if (a == "--shift") shift = static_cast<float>(std::atof(argv[i + 1]));
        else if (a == "--ulp-y") ulpY = std::atoi(argv[i + 1]);
        else if (a == "--ulp-dir") ulpDir = std::atoi(argv[i + 1]);
        else if (a == "--ulp-dir-y") ulpDirY = std::atoi(argv[i + 1]);
        else if (a == "--ulp-dir-z") ulpDirZ = std::atoi(argv[i + 1]);
        else if (a == "--between") between = std::atol(argv[i + 1]);
        else if (a == "--respawn") respawn = std::atof(argv[i + 1]);
        else if (a == "--respawn-steps") respawnSteps = std::atol(argv[i + 1]);
        else if (a == "--lcp-case") lcpCasePath = argv[i + 1];
        else if (a == "--world-case") worldCasePrefix = argv[i + 1];
        else if (a == "--world-step") worldStep = std::atoi(argv[i + 1]);
        else if (a == "--component-case") componentCasePrefix = argv[i + 1];
        else if (a == "--component-group") componentGroup = argv[i + 1];
        else if (a == "--component-step") componentStep = std::atoi(argv[i + 1]);
        else if (a == "--build-case") buildCasePrefix = argv[i + 1];
        else if (a == "--build-index") buildIndex = std::atoi(argv[i + 1]);
        else if (a == "--mass-case") massCasePath = argv[i + 1];
        else if (a == "--bbox-contacts") bboxContacts = std::atoi(argv[i + 1]) != 0;
        else if (a == "--sctm-case") sctmCasePrefix = argv[i + 1];
        else if (a == "--tyre-case") tyreCasePrefix = argv[i + 1];
        else if (a == "--tyre-fn") tyreCaseFn = argv[i + 1];
        else if (a == "--steer-case") steerCasePrefix = argv[i + 1];
        else if (a == "--car-image") carImagePath = argv[i + 1];
        else if (a == "--batch-cases" && i + 3 < argc) {
            batchDir = argv[i + 1];
            batchFrom = std::atoi(argv[i + 2]);
            batchTo = std::atoi(argv[i + 3]);
            i += 2;
        }
        else if (a == "--ray-case") rayCasePath = argv[i + 1];
        else if (a == "--collide-case" && i + 3 < argc) {
            collideCasePrefix = argv[i + 1];
            collideFrom = std::atoi(argv[i + 2]);
            collideTo = std::atoi(argv[i + 3]);
        }
        else if (a == "--lcp-steps" && i + 2 < argc) {
            lcpFrom = std::atoi(argv[i + 1]);
            lcpTo = std::atoi(argv[i + 2]);
        }
        else if (a == "--sctm-step") sctmStep = std::atoi(argv[i + 1]);
        else if (a == "--sctm-tyre") sctmTyre = std::atoi(argv[i + 1]);
    }

    physics::PhysicsCore core;
    physics::PhysicsEngine engine(core);

    // The track (physics/session.h): system/data/surfaces.ini and the
    // track's surfaces.ini, then every kn5 of models.ini.
    const fs::path trackDir = root / "content" / "tracks" / track;
    std::string loadError;
    const auto trackPhysics = physics::loadTrackPhysics(core, root, track, &loadError);
    if (!trackPhysics) {
        std::fprintf(stderr, "%s\n", loadError.c_str());
        return 1;
    }
    physics::TrackSurfaces& trackSurfaces = trackPhysics->surfaces;
    // The PIT spawn set (TrackAvatar::initRespawnPositionSet) and its entry 0.
    const std::vector<const model::Kn5File*> modelPtrs = trackPhysics->modelPointers();
    // TrackAvatar::initTimeLines, in TrackAvatar's ctor — before any car.
    physics::initTrackAI(engine, trackDir);
    physics::initTimeLines(engine.trackTiming, engine.trackAI.bestLapSpline, modelPtrs);
    const auto pits = physics::spawnPositionSet(trackSurfaces, modelPtrs, "PIT");
    if (pits.empty()) {
        std::fprintf(stderr, "no AC_PIT_0 in %s\n", trackDir.string().c_str());
        return 1;
    }
    const core::mat44f pit = pits[0];

    // The car's files (physics/session.h).
    const auto carFiles = physics::loadCarFiles(root, car, &loadError);
    if (!carFiles) {
        std::fprintf(stderr, "%s\n", loadError.c_str());
        return 1;
    }
    const auto& ci = carFiles->car;
    const auto& ti = carFiles->tyres;
    const auto& setupIni = carFiles->setup;
    // The session's air temperature: race.ini [TEMPERATURE] AMBIENT=26 of the
    // measured runs (log.txt prints it).
    engine.ambientTemperature = 26.0f;
    // The road temperature: the original's page publishes roadTemp = 32 for
    // the whole measured session (captures/orig_respawn8x.oacshm,
    // ksPhysics->roadTemperature).
    engine.roadTemperature = 32.0f;
    core::CrtRandom mainRandom, physicsRandom;
    mainRandom.srand(seedMain);
    physicsRandom.srand(seedPhysics);
    physics::WindSettings wind;
    if (!raceIniPath.empty()) {
        const auto race = config::Ini::load(raceIniPath);
        if (!race) {
            std::fprintf(stderr, "cannot read %s\n", raceIniPath.c_str());
            return 1;
        }
        engine.ambientTemperature = 26.0f; // the engine's own values before initOffline (0x140262430)
        engine.roadTemperature = 30.0f;
        wind = physics::applyRaceIni(*race, engine, mainRandom).wind;
        std::printf("race.ini: ambient %.1f, road %.1f\n", static_cast<double>(engine.ambientTemperature),
                    static_cast<double>(engine.roadTemperature));
    }
    // --build-case: one suspension's construction from attach on as an op-5
    // case (<prefix>.case) and ours (<prefix>.ours).
    if (!buildCasePrefix.empty()) {
        physics::Suspension::constructionHook = [&core](physics::Suspension& s, bool after) {
            if (s.index() != buildIndex) return;
            if (!after) {
                if (oracle::writeBlob(buildCasePrefix + ".case", oracle::suspensionBuildCase(core.world(), s)))
                    std::printf("--build-case: suspension %d -> %s.case\n", buildIndex, buildCasePrefix.c_str());
            } else {
                oracle::writeBlob(buildCasePrefix + ".ours", oracle::suspensionBuildOurs(s));
                physics::Suspension::constructionHook = nullptr;
            }
        };
    }
    physics::Car c(core, engine, trackSurfaces, carFiles->files(&mainRandom, car));
    // The transponder's events with the step they came on — the measure
    // against the original's graphics page (iLastTime, lastSectorTime).
    std::printf("time lines: %zu\n", engine.trackTiming.timeLines.size());
    c.transponder().evOnSectorSplit.push_back([&engine](const physics::OnSectorSplitEvent& e) {
        std::printf("SECTOR SPLIT step %u: sector %u time %u cuts %u\n", engine.stepCounter(), e.sectorIndex,
                    e.sectorTime, e.cuts);
    });
    c.transponder().evOnLapCompleted.push_back([&engine](const physics::OnLapCompletedEvent& e) {
        std::printf("LAP COMPLETED step %u: time %u count %u valid %d cuts %d splits", engine.stepCounter(), e.lapTime,
                    e.lapCount, e.isValid ? 1 : 0, e.cuts);
        for (auto s : e.splits) std::printf(" %u", s);
        std::printf("\n");
    });
    std::FILE* locatorLog = locatorLogPath.empty() ? nullptr : std::fopen(locatorLogPath.c_str(), "w");
    if (locatorLog) {
        engine.onStepCompleted.push_back([&engine, &c, locatorLog](double) {
            const auto& l = c.splineLocator();
            std::uint32_t npos, offset;
            std::memcpy(&npos, &l.normalizedPos, 4);
            std::memcpy(&offset, &l.offset, 4);
            std::fprintf(locatorLog, "loc %u %d %08x %08x %u\n", engine.stepCounter(), l.currentIndex, npos, offset,
                         l.isOutsideLimits ? 1u : 0u);
        });
    }
    std::printf("sectors:");
    for (float s : engine.trackTiming.sectorsNormalizedPositions) std::printf(" %.9g", static_cast<double>(s));
    std::printf("\n");
    // Every line passed (status[i].lastTime changing), events or not — the
    // same view as ac_transponder_probe's.
    engine.onStepCompleted.push_back([&engine, &c, last = std::vector<std::uint32_t>()](double) mutable {
        const auto& st = c.transponder().status;
        last.resize(st.size(), 0);
        for (std::size_t i = 0; i < st.size(); ++i) {
            if (st[i].lastTime != last[i] && st[i].lastTime != 0)
                std::printf("LINE PASSED step %u: line %zu time %u (t %u)\n", engine.stepCounter(), i, st[i].lastTime,
                            c.transponder().t);
            last[i] = st[i].lastTime;
        }
    });
    // initOffline's DynamicTempData, after the cars (main thread's rand).
    if (!raceIniPath.empty()) physics::makeDynamicTempData(engine, mainRandom);
    c.setupManager().carName = car;
    // DrivingAssistManager's ctor (0x1400fbd90) on car 0 and the engine.
    {
        const auto assistsIni = config::Ini::load(assistsIniPath);
        const auto controlsIni = config::Ini::load(controlsIniPath);
        if (!assistsIni || !controlsIni) {
            std::fprintf(stderr, "cannot read %s or %s\n", assistsIniPath.c_str(), controlsIniPath.c_str());
            return 1;
        }
        physics::DrivingAssists::read(&*assistsIni, &*controlsIni).apply(c, engine);
    }
    // CarAvatar::initPhysics: the collider mesh (physics/session.h).
    physics::loadColliderMesh(c, root, car, *ci);
    // The inputs, measured on the original at rest in the pits: brake = 1,
    // gas = clutch = steer = 0 on every step of both rest runs (the physics
    // page; docs/research/03-car-at-rest.md). The handbrake is not on the
    // page: 0, not measured.
    c.controls.brake = 1.0f;
    engine.addCar(&c);
    // goToSpawnPosition PIT — twice, as the original's log.txt prints it:
    // CarAvatar::forcePosition's lambda, forceRotation(−row 3) then
    // forcePosition(translation). --shift moves the spawn (a test of how the
    // rest depends on the placement).
    // Both requests are queued before the physics engine starts (log.txt), so
    // no step runs between them: --between defaults to 0. Any other count
    // gives the same pages step for step (docs/research/03-car-at-rest.md,
    // "Ninth pass"); the option stays to show it.
    // The first pre-step drains the queue in the order it was filled
    // (docs/functions/acs.md, "The session's entry"): Sim::addCar's
    // goToSpawnPosition("PIT"); the session's lambda (RaceManager::
    // setCurrentSession → PhysicsAvatar's handler → PhysicsEngine::
    // onNewSession: resetCollisions, 250 steps without collisions); then
    // CarAvatar::onNewSession's goToSpawnPosition(the session's SPAWN_SET).
    // With --race-ini the session is [SESSION_0] (TYPE, LAPS,
    // DURATION_MINUTES · 60, SPAWN_SET); without it a practice from the PIT
    // set, as measured before.
    physics::SessionInfo session;
    std::string spawnSet = "PIT";
    if (!raceIniPath.empty()) {
        if (const auto race = config::Ini::load(raceIniPath)) {
            session.type = race->getInt("SESSION_0", "TYPE").value_or(0);
            session.laps = race->getInt("SESSION_0", "LAPS").value_or(0);
            session.timeSecs = static_cast<double>(race->getFloat("SESSION_0", "DURATION_MINUTES").value_or(0.0f) * 60.0f);
            const std::string s = race->getString("SESSION_0", "SPAWN_SET");
            if (!s.empty()) spawnSet = s;
        }
    }
    if (raceStartGiven) {
        session.startTimeMS = raceStartMS - raceStartPhysicsTime + (clockStart + 3.0 * static_cast<double>(raceStartStep));
        std::printf("race start: startTimeMS %.17g on our clock\n", session.startTimeMS);
    }
    const auto sessionSet = physics::spawnPositionSet(trackSurfaces, modelPtrs, spawnSet);
    if (sessionSet.empty()) {
        std::fprintf(stderr, "no AC_%s_0 in the track\n", spawnSet.c_str());
        return 1;
    }
    const core::mat44f second = sessionSet[0];
    double t = clockStart;
    // The queue's first entry: initOffline's generateWind lambda (queued
    // before the cars), on the physics thread's rand.
    physics::generateWind(wind, engine, physicsRandom);
    physics::goToSpawnPosition(c, "PIT", pit, shift);
    for (long s = 0; s < between; ++s) {
        t += 3.0;
        engine.step(0.003f, t, t);
    }
    engine.onNewSession(session);
    physics::goToSpawnPosition(c, spawnSet, second, shift);
    // The setup screen as the session loads (the original's player car in
    // the pits): only when the car has a setup.ini.
    if (setupIni) c.applySetupScreen(*setupIni, *ti);
    // --respawn S: the original's respawn experiment (tools/ac_command.py pit,
    // UDP 0x4b → goToSpawnPosition("PIT")): S seconds of the session unlogged,
    // then car 0 back on its spot, and the log starts there.
    if (respawn > 0.0 || respawnSteps >= 0) {
        // --pre-brake b: controls.brake during these S seconds (1: the locked
        // controls of the measured rest runs; 0: unlocked, no key pressed).
        c.controls.brake = preBrake;
        const long pre = respawnSteps >= 0 ? respawnSteps : static_cast<long>(respawn * 1000.0 / 3.0);
        for (long s = 0; s < pre; ++s) {
            t += 3.0;
            engine.step(0.003f, t, t);
        }
        std::printf("goToSpawnPosition PIT\n");
        core::vec3f dir{-pit.M31, -pit.M32, -pit.M33};
        for (int u = 0; u < std::abs(ulpDir); ++u) dir.x = std::nextafter(dir.x, ulpDir > 0 ? 1e9f : -1e9f);
        for (int u = 0; u < std::abs(ulpDirY); ++u) dir.y = std::nextafter(dir.y, ulpDirY > 0 ? 1e9f : -1e9f);
        for (int u = 0; u < std::abs(ulpDirZ); ++u) dir.z = std::nextafter(dir.z, ulpDirZ > 0 ? 1e9f : -1e9f);
        c.forceRotation(dir);
        float y = pit.M42;
        for (int u = 0; u < std::abs(ulpY); ++u) y = std::nextafter(y, ulpY > 0 ? 1e9f : -1e9f);
        c.forcePosition({pit.M41 + shift, y, pit.M43 + shift}, true);
    }

    // --lcp-case: the first LCP of the logged steps (step 0: after the respawn
    // with --respawn) as a case for tools/ode_oracle — acs.exe's own solver on
    // our A and b.
    if (!lcpCasePath.empty()) dOpenAsettoSetLcpHook(captureLcp);
    // --bbox-contacts: could the car's colliders touch the track where it
    // stands? A box spanning collider.kn5's hull (kn5_info --bounds: x ±0.874,
    // y 0.138..1.169, z −1.899..1.885 in the model's frame, placed at
    // car.ini GRAPHICS_OFFSET 0, −0.42, 0.255 from the body) and the
    // colliders.ini box, each tested once against every static geom with
    // dCollide (no category filter: the widest test). A diagnostic; the
    // colliders themselves are not ported yet.
    if (bboxContacts) {
        struct Box {
            const char* name;
            core::vec3f centre, size;
        };
        const Box boxes[] = {{"collider.kn5 bounds", {0.0f, (0.137673f + 1.16935f) * 0.5f - 0.42f, (-1.89921f + 1.88549f) * 0.5f + 0.255f},
                              {2.0f * 0.873784f, 1.16935f - 0.137673f, 1.88549f + 1.89921f}},
                             {"colliders.ini COLLIDER_0", {0.0f, -0.215f, 0.3f}, {1.35f, 0.1f, 3.0f}}};
        for (const auto& b : boxes) {
            dGeomID g = dCreateBox(nullptr, b.size.x, b.size.y, b.size.z);
            dGeomSetBody(g, c.body().id());
            dGeomSetOffsetPosition(g, b.centre.x, b.centre.y, b.centre.z);
            int contacts = 0;
            float deepest = 0.0f;
            struct Ctx {
                dGeomID box;
                int* n;
                float* d;
            } ctx{g, &contacts, &deepest};
            dSpaceCollide2(g, reinterpret_cast<dGeomID>(core.staticSpace()), &ctx, [](void* data, dGeomID o1, dGeomID o2) {
                auto* x = static_cast<Ctx*>(data);
                auto check = [x](dGeomID a, dGeomID bb) {
                    dContactGeom cg[8];
                    const int n = dCollide(a, bb, 8, cg, sizeof(dContactGeom));
                    for (int i = 0; i < n; ++i) *x->d = std::max(*x->d, static_cast<float>(cg[i].depth));
                    *x->n += n;
                };
                if (dGeomIsSpace(o2)) {
                    dSpaceCollide2(x->box, o2, data, [](void* d2, dGeomID a, dGeomID bb) {
                        auto* y = static_cast<Ctx*>(d2);
                        dContactGeom cg[8];
                        const int n = dCollide(a, bb, 8, cg, sizeof(dContactGeom));
                        for (int i = 0; i < n; ++i) *y->d = std::max(*y->d, static_cast<float>(cg[i].depth));
                        *y->n += n;
                    });
                } else {
                    check(o1, o2);
                }
            });
            std::printf("--bbox-contacts: %s: %d contact(s), deepest %g m\n", b.name, contacts, deepest);
            dGeomDestroy(g);
        }
    }
    // --mass-case: the bodies' masses right before the logged steps against
    // acs.exe's Car::updateBodyMass on the same car fields (op 6).
    if (!massCasePath.empty() && oracle::writeBlob(massCasePath, oracle::bodyMassCase(core.world(), c)))
        std::printf("--mass-case -> %s\n", massCasePath.c_str());
    // --world-case: the ODE world right before the first logged step's
    // dWorldStep as an op-3 case (<prefix>.case) and our result of that
    // step (<prefix>.ours) — acs.exe's own dWorldStep on our world.
    // --component-case: one component group of the first logged step as an
    // op-4 case (<prefix>.case) and our result of it (<prefix>.ours) —
    // acs.exe's own Suspension::step / AntirollBar::step on our objects.
    if (!componentCasePrefix.empty()) {
        c.stageHook = [&c, &core](const char* group, bool after) {
            if (componentGroup != group) return;
            // --component-step k: skip the group's first k calls (k logged steps).
            static int seen = 0;
            if (!after && seen++ < componentStep) return;
            if (after && seen <= componentStep) return;
            if (!after) {
                oracle::Blob blob;
                if (oracle::snapshotComponents(core.world(), 0.003f, c, componentGroup, blob) &&
                    oracle::writeBlob(componentCasePrefix + ".case", blob))
                    std::printf("--component-case: %s -> %s.case\n", group, componentCasePrefix.c_str());
            } else {
                oracle::writeBlob(componentCasePrefix + ".ours", oracle::componentsAfter(core.world(), c));
                c.stageHook = nullptr;
            }
        };
    }
    // --sctm-case: one tyre's SCTM::solve at a logged step as an op-7 case
    // (<prefix>.case) and our output (<prefix>.ours) — acs.exe's own solve on
    // our SCTM and input.
    if (!sctmCasePrefix.empty()) {
        static int step = -1;
        engine.onPreStep.push_back([](double) { ++step; });
        physics::SCTM::solveHook = [&c](const physics::SCTM& s, const physics::SCTM::Input& in, const physics::SCTM::Output* out) {
            if (step != sctmStep || in.tyreIndex != sctmTyre) return;
            if (!out) {
                // The camber's asinf argument (ksCalcCamberRAD, 0x1402cafe0:
                // the hub's first row against the contact normal), exactly,
                // for `crt_cmp one` against the bottle's asinf.
                const core::mat44f m = c.suspension(sctmTyre).getHubWorldMatrix();
                const core::vec3f n = c.tyre(sctmTyre).contactNormal();
                std::printf("--sctm-case: camber asinf argument %a\n", static_cast<double>(m.M12 * n.y + m.M11 * n.x + m.M13 * n.z));
                if (oracle::writeBlob(sctmCasePrefix + ".case", oracle::sctmCase(s, in)))
                    std::printf("--sctm-case: tyre %d, step %d -> %s.case\n", sctmTyre, sctmStep, sctmCasePrefix.c_str());
            } else {
                oracle::writeBlob(sctmCasePrefix + ".ours", oracle::sctmOurs(*out));
            }
        };
    }
    // --tyre-case: tyre --sctm-tyre's addTyreForcesV10 at logged step
    // --sctm-step as an op-9 case (<prefix>.case) and ours after it
    // (<prefix>.ours) — acs.exe's own function on our tyre's whole state.
    if (!tyreCasePrefix.empty()) {
        static int step = -1;
        static oracle::TyreV10Case pending;
        engine.onPreStep.push_back([](double) { ++step; });
        physics::Tyre::callHook = [&core, &engine](const physics::Tyre& t, const char* fn, bool after, const core::vec3f& pos,
                                                    const core::vec3f& n, const physics::SurfaceDef* sd, float dt) {
            if (step != sctmStep || t.index() != sctmTyre || tyreCaseFn != fn) return;
            if (!after) {
                pending = oracle::tyreCallCase(fn, core.world(), t, engine, pos, n, sd, dt);
                if (oracle::writeBlob(tyreCasePrefix + ".case", pending.c.toBlob(core.world(), dt)))
                    std::printf("--tyre-case: tyre %d, step %d -> %s.case\n", sctmTyre, sctmStep, tyreCasePrefix.c_str());
            } else {
                // Ours after: the same case built again from the state the
                // call left (every block in the same order and size).
                const auto again = oracle::tyreCallCase(fn, core.world(), t, engine, pos, n, sd, dt);
                oracle::writeBlob(tyreCasePrefix + ".ours", pending.c.ours(core.world(), again.c.blocks));
            }
        };
    }
    // --steer-case: suspension --sctm-tyre's setSteerLengthOffset at logged
    // step --sctm-step as an op-9 case and ours after it.
    if (!steerCasePrefix.empty()) {
        static int step = -1;
        static oracle::SuspensionCase pending;
        engine.onPreStep.push_back([](double) { ++step; });
        physics::Suspension::steerLengthHook = [&core](physics::Suspension& s, bool after, float offset) {
            if (step != sctmStep || s.index() != sctmTyre) return;
            if (!after) {
                pending = oracle::steerLengthCase(core.world(), s, offset);
                if (oracle::writeBlob(steerCasePrefix + ".case", pending.c.toBlob(core.world(), 0.003f)))
                    std::printf("--steer-case: suspension %d, step %d -> %s.case\n", sctmTyre, sctmStep, steerCasePrefix.c_str());
            } else {
                const auto again = oracle::steerLengthCase(core.world(), s, offset);
                oracle::writeBlob(steerCasePrefix + ".ours", pending.c.ours(core.world(), again.c.blocks));
            }
        };
    }
    // --batch-cases <dir> <from> <to>: every op-9 case the hooks know —
    // each tyre's Tyre::step calls, each front suspension's
    // setSteerLengthOffset — on every logged step from..to, as
    // <dir>/<step>_<function>_<index>.case and .ours, with <dir>/list.txt
    // for `ode_oracle.exe --batch` (the bottle's Y: paths).
    if (!batchDir.empty()) {
        static int step = -1;
        static oracle::TyreV10Case pendingTyre;
        static oracle::SuspensionCase pendingSteer;
        static std::FILE* list = nullptr;
        std::filesystem::create_directories(batchDir);
        list = std::fopen((batchDir + "/list.txt").c_str(), "w");
        engine.onPreStep.push_back([](double) { ++step; });
        auto path = [](const std::string& fn, int index) {
            return batchDir + "/" + std::to_string(step) + "_" + fn + "_" + std::to_string(index);
        };
        auto listed = [](const std::string& p) {
            // The repository is Y:\Documents\project\OpenAsetto in the bottle.
            std::string w = "Y:\\Documents\\project\\OpenAsetto\\" + p;
            for (char& ch : w) if (ch == '/') ch = '\\';
            std::fprintf(list, "%s.case %s.result\n", w.c_str(), w.c_str());
        };
        physics::Tyre::callHook = [&core, &engine, path, listed](const physics::Tyre& t, const char* fn, bool after,
                                                               const core::vec3f& pos, const core::vec3f& n,
                                                               const physics::SurfaceDef* sd, float dt) {
            if (step < batchFrom || step > batchTo) return;
            const std::string p = path(fn, t.index());
            if (!after) {
                pendingTyre = oracle::tyreCallCase(fn, core.world(), t, engine, pos, n, sd, dt);
                oracle::writeBlob(p + ".case", pendingTyre.c.toBlob(core.world(), dt));
                listed(p);
            } else {
                const auto again = oracle::tyreCallCase(fn, core.world(), t, engine, pos, n, sd, dt);
                oracle::writeBlob(p + ".ours", pendingTyre.c.ours(core.world(), again.c.blocks));
            }
        };
        // dWorldStep (op 3) and the suspensions' and anti-roll bars' steps
        // (op 4) of every step in the range too.
        core.beforeWorldStep = [path, listed](dWorldID w, float dt) {
            if (step < batchFrom || step > batchTo) return;
            oracle::Blob b;
            if (oracle::snapshotWorld(w, dt, b) && oracle::writeBlob(path("dWorldStep", 0) + ".case", b)) listed(path("dWorldStep", 0));
        };
        core.afterWorldStep = [path](dWorldID w, float) {
            if (step < batchFrom || step > batchTo) return;
            oracle::writeBlob(path("dWorldStep", 0) + ".ours", oracle::worldAfter(w));
        };
        static oracle::CarCase pendingCar;
        c.stageHook = [&c, &core, &engine, path, listed](const char* group, bool after) {
            if (step < batchFrom || step > batchTo) return;
            const std::string g = group;
            if (g == "aero" && !after) {
                // RaceEngineer::getOptimalBrake on the state before the aero
                // stage (op 9 on the Car image; a pure function).
                const std::string p = path("getOptimalBrake", 0);
                const auto k = oracle::optimalBrakeCase(core.world(), c, engine);
                oracle::writeBlob(p + ".case", k.c.toBlob(core.world(), 0.003f));
                oracle::writeBlob(p + ".ours", k.c.ours(core.world(), {}, c.getOptimalBrake()));
                listed(p);
            }
            if (g == "aero") {
                // AeroMap::step (op 9 on the Car image, car_case.h).
                const std::string p = path("AeroMap_step", 0);
                if (!after) {
                    pendingCar = oracle::aeroStepCase(core.world(), c, engine, 0.003f);
                    oracle::writeBlob(p + ".case", pendingCar.c.toBlob(core.world(), 0.003f));
                    listed(p);
                } else {
                    const auto again = oracle::aeroStepCase(core.world(), c, engine, 0.003f);
                    oracle::writeBlob(p + ".ours", pendingCar.c.ours(core.world(), again.c.blocks));
                }
                return;
            }
            if (g != "suspensions" && g != "antirollBars") return;
            const std::string p = path(g, 0);
            if (!after) {
                oracle::Blob b;
                if (oracle::snapshotComponents(core.world(), 0.003f, c, g, b) && oracle::writeBlob(p + ".case", b)) listed(p);
            } else {
                oracle::writeBlob(p + ".ours", oracle::componentsAfter(core.world(), c));
            }
        };
        physics::Suspension::steerLengthHook = [&core, path, listed](physics::Suspension& s, bool after, float offset) {
            if (step < batchFrom || step > batchTo) return;
            const std::string p = path("setSteerLengthOffset", s.index());
            if (!after) {
                pendingSteer = oracle::steerLengthCase(core.world(), s, offset);
                oracle::writeBlob(p + ".case", pendingSteer.c.toBlob(core.world(), 0.003f));
                listed(p);
            } else {
                const auto again = oracle::steerLengthCase(core.world(), s, offset);
                oracle::writeBlob(p + ".ours", pendingSteer.c.ours(core.world(), again.c.blocks));
            }
        };
    }
    // --car-image <file>: ours in tools/ac_car_dump's format after logged
    // step --sctm-step — the Car block (carImage, pointers 0) and the four
    // suspensions' images — for a field-by-field diff with the original's.
    if (!carImagePath.empty()) {
        static int step = -1;
        engine.onStepCompleted.push_back([&c, &core, &engine](double) {
            if (++step != sctmStep) return;
            const oracle::CarCase k = oracle::carImage(core.world(), c, engine);
            std::FILE* f = std::fopen(carImagePath.c_str(), "wb");
            if (!f) return;
            const std::uint32_t s = static_cast<std::uint32_t>(step);
            std::fwrite("OACCAR01", 1, 8, f);
            std::fwrite(&s, 4, 1, f);
            std::fwrite(&s, 4, 1, f);
            std::vector<std::uint8_t> cb = k.c.blocks[static_cast<std::size_t>(k.car)];
            cb.resize(0x3f00, 0);
            std::fwrite(cb.data(), 1, cb.size(), f);
            for (int i = 0; i < 4; ++i) {
                const auto s2 = c.suspension(i).acsImage();
                std::fwrite(s2.data(), 1, s2.size(), f);
            }
            std::fclose(f);
            std::printf("--car-image: step %d -> %s\n", step, carImagePath.c_str());
        });
    }
    // --ray-case: tyre --sctm-tyre's ray at logged step --sctm-step as an
    // op-8 case — the hit mesh's triangles with a vertex within 2 m (x, z)
    // of the hit — for acs.exe's own ODE ray against them.
    if (!rayCasePath.empty()) {
        static int step = -1, call = 0;
        engine.onPreStep.push_back([](double) {
            ++step;
            call = 0;
        });
        physics::TrackSurfaces::rayHook = [](const core::vec3f& from, const core::vec3f& dir, float length, const physics::RayHit& hit,
                                            const std::vector<float>* v, const std::vector<std::uint16_t>* ix) {
            if (step != sctmStep || call++ != sctmTyre || !hit.hasContact || !v) return;
            std::vector<float> verts;
            std::vector<std::int32_t> idx;
            std::map<std::uint16_t, std::int32_t> remap;
            // Triangles whose x-z box, grown by 0.5 m, holds the hit.
            auto holds = [&](std::size_t t) {
                float lx = 1e30f, hx = -1e30f, lz = 1e30f, hz = -1e30f;
                for (int c = 0; c < 3; ++c) {
                    const std::uint16_t k = (*ix)[t + c];
                    lx = std::fmin(lx, (*v)[3 * k]), hx = std::fmax(hx, (*v)[3 * k]);
                    lz = std::fmin(lz, (*v)[3 * k + 2]), hz = std::fmax(hz, (*v)[3 * k + 2]);
                }
                return lx - 0.5f <= hit.pos.x && hit.pos.x <= hx + 0.5f && lz - 0.5f <= hit.pos.z && hit.pos.z <= hz + 0.5f;
            };
            for (std::size_t t = 0; t + 2 < ix->size(); t += 3) {
                if (!holds(t)) continue;
                for (int c = 0; c < 3; ++c) {
                    const std::uint16_t k = (*ix)[t + c];
                    auto it = remap.find(k);
                    if (it == remap.end()) {
                        it = remap.emplace(k, static_cast<std::int32_t>(verts.size() / 3)).first;
                        verts.insert(verts.end(), {(*v)[3 * k], (*v)[3 * k + 1], (*v)[3 * k + 2]});
                    }
                    idx.push_back(it->second);
                }
            }
            oracle::Blob b;
            b.op = oracle::kOpRaycast;
            b.arrays.push_back(oracle::Array::f32(verts.data(), verts.size()));
            b.arrays.push_back(oracle::Array::i32(idx.data(), idx.size()));
            const float r[7] = {from.x, from.y, from.z, dir.x, dir.y, dir.z, length};
            b.arrays.push_back(oracle::Array::f32(r, 7));
            if (oracle::writeBlob(rayCasePath, b))
                std::printf("--ray-case: tyre %d, step %d: %zu triangles -> %s (ours: pos %.9g %.9g %.9g normal %.9g %.9g %.9g, "
                            "surface %s, mesh of %zu triangles)\n",
                            sctmTyre, sctmStep, idx.size() / 3, rayCasePath.c_str(), hit.pos.x, hit.pos.y, hit.pos.z, hit.normal.x,
                            hit.normal.y, hit.normal.z, hit.surface ? hit.surface->key.c_str() : "-", ix->size() / 3);
        };
    }
    // --collide-case <prefix> <from> <to>: every dCollide of a box on a body
    // (a car's collider) against a track mesh at logged steps from..to as an
    // op-10 case — the mesh's triangles whose x-z box, grown by the box's
    // largest length, holds the box's centre — with ours' contacts printed.
    if (!collideCasePrefix.empty()) {
        static int step = -1;
        engine.onPreStep.push_back([](double) { ++step; });
        physics::PhysicsCore::collideHook = [&trackSurfaces](dGeomID g1, dGeomID g2, int maxContacts, const dContactGeom* contacts, int n) {
            if (step < collideFrom || step > collideTo) return;
            const bool boxFirst = dGeomGetClass(g1) == dBoxClass;
            const dGeomID box = boxFirst ? g1 : g2, mesh = boxFirst ? g2 : g1;
            const std::vector<float>* v = nullptr;
            const std::vector<std::uint16_t>* ix = nullptr;
            if (dGeomGetClass(box) != dBoxClass || !dGeomGetBody(box) || !trackSurfaces.meshData(mesh, v, ix)) return;
            static int index = 0;
            dVector3 len;
            dGeomBoxGetLengths(box, len);
            const dReal* c = dGeomGetPosition(box);
            const float grow = std::fmax(len[0], std::fmax(len[1], len[2]));
            std::vector<float> verts;
            std::vector<std::int32_t> idx;
            std::map<std::uint16_t, std::int32_t> remap;
            for (std::size_t t = 0; t + 2 < ix->size(); t += 3) {
                float lx = 1e30f, hx = -1e30f, lz = 1e30f, hz = -1e30f;
                for (int k = 0; k < 3; ++k) {
                    const std::uint16_t q = (*ix)[t + k];
                    lx = std::fmin(lx, (*v)[3 * q]), hx = std::fmax(hx, (*v)[3 * q]);
                    lz = std::fmin(lz, (*v)[3 * q + 2]), hz = std::fmax(hz, (*v)[3 * q + 2]);
                }
                if (!(lx - grow <= c[0] && c[0] <= hx + grow && lz - grow <= c[2] && c[2] <= hz + grow)) continue;
                for (int k = 0; k < 3; ++k) {
                    const std::uint16_t q = (*ix)[t + k];
                    auto it = remap.find(q);
                    if (it == remap.end()) {
                        it = remap.emplace(q, static_cast<std::int32_t>(verts.size() / 3)).first;
                        verts.insert(verts.end(), {(*v)[3 * q], (*v)[3 * q + 1], (*v)[3 * q + 2]});
                    }
                    idx.push_back(it->second);
                }
            }
            // No triangle near the box: nothing to compare (an empty mesh in
            // acs.exe's batch keeps the previous case's OPCODE model).
            if (idx.empty()) return;
            const dBodyID body = dGeomGetBody(box);
            float p[33];
            std::memcpy(p, dBodyGetPosition(body), 12);
            std::memcpy(p + 3, dBodyGetRotation(body), 48);
            std::memcpy(p + 15, dGeomGetOffsetPosition(box), 12);
            std::memcpy(p + 18, dGeomGetOffsetRotation(box), 48);
            std::memcpy(p + 30, len, 12);
            const std::int32_t k[2] = {maxContacts, boxFirst ? 1 : 0};
            oracle::Blob b;
            b.op = oracle::kOpCollideBox;
            b.arrays.push_back(oracle::Array::f32(verts.data(), verts.size()));
            b.arrays.push_back(oracle::Array::i32(idx.data(), idx.size()));
            b.arrays.push_back(oracle::Array::f32(p, 33));
            b.arrays.push_back(oracle::Array::i32(k, 2));
            const std::string path = collideCasePrefix + "_" + std::to_string(step) + "_" + std::to_string(index++) + ".case";
            if (!oracle::writeBlob(path, b)) return;
            std::printf("--collide-case: step %d, %zu triangles, %d contact(s) -> %s", step, idx.size() / 3, n, path.c_str());
            for (int i = 0; i < n; ++i)
                std::printf("  [%.9g %.9g %.9g n %.9g %.9g %.9g d %.9g]", contacts[i].pos[0], contacts[i].pos[1], contacts[i].pos[2],
                            contacts[i].normal[0], contacts[i].normal[1], contacts[i].normal[2], contacts[i].depth);
            std::printf("\n");
        };
    }
    // --lcp-steps <from> <to> (with --lcp-case <prefix>): the logged step the
    // LCP hook is in, counted as --collide-case counts.
    if (lcpFrom >= 0) engine.onPreStep.push_back([](double) { ++lcpStep; });
    if (!worldCasePrefix.empty()) {
        core.beforeWorldStep = [](dWorldID w, float dt) {
            // --world-step k: the k-th logged step (0 = the first).
            static int seen = 0;
            if (seen++ < worldStep) return;
            oracle::Blob c;
            if (oracle::snapshotWorld(w, dt, c) && oracle::writeBlob(worldCasePrefix + ".case", c))
                std::printf("--world-case: %d bodies, %d joints -> %s.case\n", c.arrays[1].i()[0], c.arrays[1].i()[1],
                            worldCasePrefix.c_str());
        };
        core.afterWorldStep = [&core](dWorldID w, float) {
            static int seen = 0;
            if (seen++ < worldStep) return;
            oracle::writeBlob(worldCasePrefix + ".ours", oracle::worldAfter(w));
            core.beforeWorldStep = nullptr;
            core.afterWorldStep = nullptr;
        };
    }

    // The log.
    std::FILE* f = std::fopen(out.c_str(), "wb");
    telemetry::ShmLogHeader h{};
    std::memcpy(h.magic, telemetry::kShmLogMagic, 8);
    h.version = telemetry::kShmLogVersion;
    h.physicsSize = sizeof(telemetry::SPageFilePhysics);
    h.graphicSize = sizeof(telemetry::SPageFileGraphic);
    h.staticSize = sizeof(telemetry::SPageFileStatic);
    h.qpcFrequency = 1000; // timestamps: physics time in ms
    std::fwrite(&h, sizeof h, 1, f);

    std::FILE* tr = trace.empty() ? nullptr : std::fopen(trace.c_str(), "w");
    std::optional<telemetry::RecordedControls> inputs;
    if (!inputsPath.empty()) {
        std::string err;
        const auto log = telemetry::ShmLog::load(inputsPath, &err);
        if (!log) {
            std::fprintf(stderr, "--inputs: %s\n", err.c_str());
            return 1;
        }
        inputs.emplace(*log);
        std::printf("--inputs: %zu pages, step 0 = packet %ld\n", inputs->size(), inputsOffset);
    }
    long missedInputs = 0, heldGas = 0, heldMismatch = 0;
    float providerGas = 0.0f;
    if (!injectCase.empty()) {
        oracle::Blob b;
        if (!oracle::readBlob(injectCase, b) || b.arrays.size() < 2) {
            std::fprintf(stderr, "--inject-anchors: cannot read %s\n", injectCase.c_str());
            return 1;
        }
        const int nb = b.arrays[1].i()[0];
        const auto joints = oracle::jointsInCreationOrder(core.world());
        for (std::size_t p = 0, q; p < injectJoints.size(); p = q + 1) {
            q = injectJoints.find(',', p);
            if (q == std::string::npos) q = injectJoints.size();
            const int j = std::atoi(injectJoints.substr(p, q - p).c_str());
            const std::size_t at = static_cast<std::size_t>(2 + nb + 2 * j + 1);
            if (j < 0 || static_cast<std::size_t>(j) >= joints.size() || at >= b.arrays.size()) continue;
            // Only the words at 0x88..0xa8 of the patch.
            const auto& raw = b.arrays[at].raw;
            for (std::size_t k = 0; k + 2 <= raw.size();) {
                const std::uint32_t off = raw[k], n = raw[k + 1];
                for (std::uint32_t w = 0; w < n; ++w) {
                    const std::uint32_t o = off + 4 * w;
                    if (o >= 0x88 && o < 0xa8) std::memcpy(reinterpret_cast<unsigned char*>(joints[j]) + o, &raw[k + 2 + w], 4);
                }
                k += 2 + n;
            }
            std::printf("--inject-anchors: joint %d from %s\n", j, injectCase.c_str());
        }
    }
    if (tr) std::fprintf(tr, "step\ttyre\tslipRatio\tslipAngle\tFx\tFy\troadVx\tslideVx\tslideVy\tfeedback\tomega\tload\tbodyX\tbodyY\tbodyZ\n");
    const long steps = static_cast<long>(seconds * 1000.0 / 3.0);
    for (long s = 0; s < steps; ++s) {
        // A missed page keeps the previous step's controls (counted).
        if (inputs) {
            if (const auto rc = inputs->at(static_cast<std::int32_t>(inputsOffset + s))) {
                // The page's gas is written after AutoShifter::step, which
                // zeroes controls.gas while its gasCutoff runs (0x1402ba7f0)
                // — after Autoclutch::step has read the provider's gas. A
                // released key gives 0 at once too (KeyboardCarControl::
                // acquireControls, 0x14010f2e0). A drop to 0 is the cutoff
                // when ours' cutoff is running (gasCutoff > 0: the original's
                // is the same while the two agree), or when it starts here:
                // the shifter starts it only with an upshift and the gas
                // above 0.2f (0x1402ba7f0), so the recorded gear must rise
                // above the one before this step within the cutoff's length
                // (GAS_CUTOFF_TIME / 3 ms + 1 steps; a downshift, which
                // cuts nothing, ends lower). Then the provider's gas is held
                // (06-driven-case.md). A key released inside a cutoff is not
                // seen: counted.
                auto cutoff = [&]() {
                    if (rc->gas != 0.0f || !(0.0f < providerGas)) return false;
                    if (0.0f < c.autoShift().gasCutoff) return true;
                    if (!(0.2f < providerGas)) return false;
                    const auto before = inputs->at(static_cast<std::int32_t>(inputsOffset + s - 1));
                    if (!before) return false;
                    const long n = static_cast<long>(c.autoShift().gasCutoffTime / 0.003f) + 1;
                    for (long k = 0; k <= n; ++k) {
                        const auto ahead = inputs->at(static_cast<std::int32_t>(inputsOffset + s + k));
                        if (ahead && ahead->gear > before->gear) return true;
                    }
                    return false;
                };
                if (cutoff()) {
                    c.controls.gas = providerGas;
                    ++heldGas;
                } else {
                    if (heldGas > 0 && rc->gas != providerGas && 0.0121f < std::fabs(rc->gas - providerGas)) ++heldMismatch;
                    providerGas = rc->gas;
                    c.controls.gas = rc->gas;
                }
                c.controls.brake = rc->brake;
                c.controls.steer = rc->steer;
                // The keyboard provider writes the paddles from the keys every
                // step (KeyboardCarControl::acquireControls, 0x14010f2e0): none
                // pressed in these cases — false. AutoShifter::step returns
                // early while either is set (0x1402ba7f0), so a request it
                // made must not outlive the step.
                c.controls.gearUp = false;
                c.controls.gearDn = false;
            } else {
                ++missedInputs;
            }
        }
        t += 3.0;
        engine.step(0.003f, t, t);
        if (tr) {
            for (int i = 0; i < 4; ++i) {
                const auto& ty = c.tyre(i);
                const auto& st = ty.status();
                const auto bp = c.body().getPosition();
                std::fprintf(tr, "%ld\t%d\t%.9g\t%.9g\t%.9g\t%.9g\t%.9g\t%.9g\t%.9g\t%.9g\t%.9g\t%.9g\t%.9g\t%.9g\t%.9g\n", s, i,
                             st.slipRatio, st.slipAngleRAD, st.Fx, st.Fy, ty.roadVelocityX(), ty.slidingVelocityX(),
                             ty.slidingVelocityY(), st.feedbackTorque, st.angularVelocity, st.load, bp.x, bp.y, bp.z);
            }
        }
        telemetry::SPageFilePhysics p{};
        p.packetId = static_cast<std::int32_t>(s);
        // airTemp, roadTemp: ksPhysics->ambientTemperature, ->roadTemperature
        // (docs/functions/acs.md, the physics page).
        p.airTemp = engine.ambientTemperature;
        p.roadTemp = engine.roadTemperature;
        // The fields SharedMemoryWriter takes from TyreStatus and the tyre
        // (docs/functions/acs.md, the physics page).
        for (int i = 0; i < 4; ++i) {
            const auto& ts = c.tyre(i).status();
            p.wheelSlip[i] = ts.ndSlip;
            p.wheelLoad[i] = ts.load;
            p.wheelsPressure[i] = ts.pressureDynamic;
            p.wheelAngularSpeed[i] = ts.angularVelocity;
            p.tyreDirtyLevel[i] = ts.dirtyLevel;
            p.camberRAD[i] = ts.camberRAD;
            // tyreCoreTemperature: thermalModel.coreTemp; tyreTempI/M/O:
            // TyreThermalModel::getIMO's three values in that order
            // (docs/functions/acs.md, the physics page).
            const auto& th = c.tyre(i).thermalModel();
            p.tyreCoreTemperature[i] = th.coreTemp;
            float imo[3];
            th.getIMO(imo);
            p.tyreTempI[i] = imo[0];
            p.tyreTempM[i] = imo[1];
            p.tyreTempO[i] = imo[2];
            // getStatus().travel minus physicsInfo.bumpStopsDn[i] (updatePhysics,
            // 0x140186ef0; the base is SharedMemoryWriter+0x140 = physicsInfo+0x78).
            // That bumpStopsDn is the suspension's own value is from the static
            // page: suspensionMaxTravel = bumpStopsUp - bumpStopsDn = 0.08 / 0.12
            // on the original for BUMPSTOP_UP/DN 0.02/0.06, 0.05/0.07.
            p.suspensionTravel[i] = c.suspension(i).status().travel - c.suspension(i).bumpStopDn();
            p.tyreContactPoint[i][0] = c.tyre(i).contactPoint().x;
            p.tyreContactPoint[i][1] = c.tyre(i).contactPoint().y;
            p.tyreContactPoint[i][2] = c.tyre(i).contactPoint().z;
            p.tyreContactNormal[i][0] = c.tyre(i).contactNormal().x;
            p.tyreContactNormal[i][1] = c.tyre(i).contactNormal().y;
            p.tyreContactNormal[i][2] = c.tyre(i).contactNormal().z;
            p.tyreContactHeading[i][0] = c.tyre(i).roadHeading().x;
            p.tyreContactHeading[i][1] = c.tyre(i).roadHeading().y;
            p.tyreContactHeading[i][2] = c.tyre(i).roadHeading().z;
            // tyreWear: modelData.wearCurve.getValue((float)status.virtualKM)
            // · 100.0f (0x42c80000); brakeTemp: brakeSystem.discs[i].t
            // (updatePhysics, 0x140186ef0).
            p.tyreWear[i] = c.tyre(i).wearCurve().getValue(static_cast<float>(ts.virtualKM)) * 100.0f;
            p.brakeTemp[i] = c.brakeSystem().discs[i].t;
        }
        // tc: tractionControl.slipRatioLimit, 0 unless isActive; abs:
        // abs.slipRatioLimit when isPresent and isActive, else 0; cgHeight:
        // Car::getCGHeight; autoShifterOn: autoShift.isActive; ballast,
        // airDensity: car->ballastKG, aeroMap.airDensity; brakeBias:
        // BrakeSystem::getFrontBias (updatePhysics, 0x140186ef0).
        p.tc = c.tractionControl().isActive ? c.tractionControl().slipRatioLimit : 0.0f;
        p.abs = c.abs().isPresent && c.abs().isActive ? c.abs().slipRatioLimit : 0.0f;
        p.cgHeight = c.getCGHeight();
        p.autoShifterOn = c.autoShift().isActive ? 1 : 0;
        p.ballast = c.ballastKG();
        p.numberOfTyresOut = c.lapInvalidator().currentTyresOut(); // lapInvalidator.currentTyresOut
        p.airDensity = c.airDensity();
        p.brakeBias = c.brakeSystem().getFrontBias();
        // currentMaxRpm: avatar->physicsState.limiterRPM — Car::getPhysicsState's
        // ACEngine vfunc +0x8 (getLimiterRPM), copied to the avatar once per
        // graphics frame (CarAvatar::setNewPhysicsState); constant here.
        p.currentMaxRpm = c.drivetrain().acEngine.getLimiterRPM();
        const auto v = c.body().getVelocity();
        p.velocity[0] = v.x;
        p.velocity[1] = v.y;
        p.velocity[2] = v.z;
        // accG ← car->accG (SharedMemoryWriter::updatePhysics, acs.md).
        p.accG[0] = c.accG().x;
        p.accG[1] = c.accG().y;
        p.accG[2] = c.accG().z;
        p.fuel = static_cast<float>(c.fuel());
        {
            // Car::getLocalAngularVelocity / getLocalVelocity: the body's
            // angular / linear velocity through worldToLocalNormal (vtable
            // +0x68; dBodyVectorFromWorld).
            const auto w = c.body().getAngularVelocity();
            dVector3 lw, lv;
            dBodyVectorFromWorld(c.body().id(), w.x, w.y, w.z, lw);
            dBodyVectorFromWorld(c.body().id(), v.x, v.y, v.z, lv);
            for (int k = 0; k < 3; ++k) {
                p.localAngularVel[k] = static_cast<float>(lw[k]);
                p.localVelocity[k] = static_cast<float>(lv[k]);
            }
        }
        {
            // heading, pitch, roll from body->getWorldMatrix() (updatePhysics;
            // docs/functions/acs.md, the physics page).
            // The original calls MSVCR120's asinf / atan2f: through core/crt.h
            // (the bottle's math), not std::.
            const auto m = c.body().getWorldMatrix();
            p.pitch = oac::crt::asinf(std::fmin(std::fmax(m.M32, -1.0f), 1.0f));
            if (m.M12 == 0.0f && m.M22 == 0.0f) {
                p.heading = 0.0f;
                p.roll = oac::crt::atan2f(m.M21, m.M11);
            } else {
                p.heading = oac::crt::atan2f(-m.M31, m.M33);
                p.roll = oac::crt::atan2f(-m.M12, m.M22);
            }
        }
        p.brake = c.controls.brake;
        p.gear = c.drivetrain().currentGear;                         // drivetrain.currentGear
        p.rpms = static_cast<std::int32_t>(c.drivetrain().getEngineRPM()); // (int)getEngineRPM()
        p.gas = c.controls.gas;
        // steerAngle 0x18, clutch 0x16c: car->controls.steer, .clutch
        // (updatePhysics, 0x140186ef0) — the clutch after Autoclutch::step.
        p.steerAngle = c.controls.steer;
        p.clutch = c.controls.clutch;
        p.speedKmh = c.getSpeed() * 3.6f; // SharedMemoryWriter: Car::getSpeed() * 3.6f (__real@40666666)
        telemetry::ShmLogRecordHeader r{static_cast<std::int64_t>(t), static_cast<std::uint32_t>(sizeof p),
                                        static_cast<std::uint8_t>(telemetry::PageKind::Physics), {0, 0, 0}};
        std::fwrite(&r, sizeof r, 1, f);
        std::fwrite(&p, sizeof p, 1, f);
        if (s % 1000 == 999 || s == 0) {
            std::printf("t %6.2f s  loads %8.1f %8.1f %8.1f %8.1f  sum %8.1f  vy % .5f\n", t / 1000.0, p.wheelLoad[0], p.wheelLoad[1],
                        p.wheelLoad[2], p.wheelLoad[3], p.wheelLoad[0] + p.wheelLoad[1] + p.wheelLoad[2] + p.wheelLoad[3], v.y);
        }
    }
    std::fclose(f);
    if (inputs) {
        std::printf("--inputs: %ld steps without a recorded page (previous controls kept)\n", missedInputs);
        std::printf("--inputs: gas held through a cutoff on %ld steps; %ld returns not matching the held gas\n", heldGas, heldMismatch);
    }
    if (tr) std::fclose(tr);
    std::printf("wrote %s (%ld steps)\n", out.c_str(), steps);
    return 0;
}
