#pragma once

// Ours, not an object of acs: the program's command-line options (the
// measuring aids: screenshots, key scripts, fixed cameras, --drive,
// --clouds) and their small loaders, and the wall clock (ksGetTime's stand-in).
// Shared by main.cpp (wWinMain) and sim.cpp (the Sim).

#include "core/math.h"
#include "render/sky_box.h"
#include "kscommon/ini_reader.h"

#include <filesystem>
#include <optional>
#include <string>

namespace oac::app {

struct Options {
    std::filesystem::path root = "Game Files";
    std::filesystem::path raceIni; // default: the documents folder's cfg/race.ini
    bool top = false;
    std::string screenshot;
    int frames = 3;
    // --splash-screenshot <bmp>: each splash redraw during the load is saved
    // there, so the file ends as the last loading frame.
    std::string splashScreenshot;
    // --fmod <dir>: where the user's FMOD Studio API libraries are (not
    // shipped: FMOD's licence); without them the audio is off.
    std::string fmodDirectory;
    // --benchmark <acr> --replay-frame k: a replay played from frame k, seen
    // from the cockpit camera of its car 0 (docs/research/04-benchmark.md);
    // with --screenshot, frame k itself;
    // --onboard-ini: the user's cfg/camera_onboard.ini; --size W H the window.
    std::filesystem::path benchmark;
    int replayFrame = 0;
    std::filesystem::path onboardIni;
    int width = 0, height = 0; // --size; 0 = the video settings'
    // --free-camera: the session seen from our free camera (a viewing aid)
    // instead of the game's start camera.
    bool freeCamera = false;
    // --controls-log: an instrument line every 100 physics steps — car 0's
    // controls, lock and speed (the page's gas, brake, steerAngle, speedKmh).
    bool controlsLog = false;
    // --key-script <file>: tools/ac_input's script played from TIME TO INIT
    // instead of the keyboard (app/key_script.h).
    std::filesystem::path keyScript;
    // --camera <file>: the scene camera fixed to one the original drew
    // (tools/ac_camera_probe: fov, near, far, matrix, shadow splits) — a
    // measuring aid, so a frame of ours compares with the original's shot.
    std::filesystem::path cameraFile;
    // --shot-after <s>: the screenshot `s` seconds of wall time after TIME TO
    // INIT, every clock running in real time (no fast-forward of the
    // fades) — the moment tools/ac_camera_probe/run.sh <dir> <s> takes the
    // original's shot.
    double shotAfter = -1.0;
    // --shot-at-step <n>: the screenshot at the first frame whose physics has
    // run n steps (PhysicsEngine::stepCounter) — ac_camera_probe's `# step`.
    long shotAtStep = -1;
    // --drive <capture.oacshm> <respawn packet> [<startTimeMS> <physicsTime> <step>]:
    // car 0 driven by a capture of the original (ac_shm_log /
    // ac_transponder_probe's lap_case.sh): after `packet + 300` steps it is
    // put back on its PIT spot (the original's respawn, tools/ac_command.py
    // pit), then each step takes the page's gas, brake, steer
    // (telemetry::RecordedDriver) — rest_probe --inputs in the app. With the
    // three numbers, the original's race start as ac_transponder_probe
    // printed it, moved onto our physics clock (rest_probe --race-start).
    // The rear toe-link anchors are not injected (rest_probe --inject-anchors
    // is a tools-only measurement), so the run is not bit-exact.
    std::string driveCapture;
    long driveRespawnPacket = -1;
    bool driveRaceStart = false;
    double driveStartTimeMS = 0.0, drivePhysicsTime = 0.0;
    long driveStartStep = 0;
    // --clouds <file>: the sky's clouds of an ac_camera_probe file (`#
    // cloud θ φ r speed texture` — the original's, which its rand seeded by
    // the clock made) put in place of ours after the load, each φ taken
    // back by speed · T, T = (the dump's sun angle − SUN_ANGLE) / 0.0044 —
    // the animation's time (SunAnimator: angle − base = T · 0.0044 when
    // timeMult is 1). A measuring aid.
    std::filesystem::path cloudsFile;
};

// tools/ac_camera_probe's file: `fov f`, `near f`, `far f`, `aspect f`,
// `matrix` 16 floats, `splits` 4 floats; `#` lines are comments.
struct FixedCamera {
    float fov = 0, nearPlane = 0, farPlane = 0;
    core::mat44f matrix;
    float splits[4] = {};
};
std::optional<FixedCamera> loadFixedCamera(const std::filesystem::path& file);

// --clouds (see Options::cloudsFile).
void loadMeasuredClouds(const std::filesystem::path& file, render::SkyBox& sky, const ks::INIReader* race);

// The engine's clock: ks::ksGetTime (0x140238a30), ms since ksInitTimer
// (Game::Game, main.cpp).
double nowMS();

} // namespace oac::app
