// openasetto: the entry point — wWinMain's order (acs.exe 0x1400c29c0,
// docs/functions/acs.md "The program's entry"), Game::run's frame loop, the
// splash screen while the session loads.
//
// What the session is today: the track's and the car's kn5 files through the
// engine's own readers, drawn by the debug geometry view (gfx/debug_view.h —
// not the original's renderer). No physics in the window yet.
//
//   openasetto [--root <install>] [--race-ini <race.ini>]
//              [--top] [--screenshot <out.bmp> [--frames N]] [--splash-screenshot <out.bmp>]
//              [--benchmark <acr> [--replay-frame k] [--onboard-ini <ini>]]
//              [--size W H] [--free-camera] [--camera <ac_camera_probe file>] [--shot-after <s> | --shot-at-step <n>]
//
// Controls: with the ESC menu shown the mouse is the GUI's (clicks, roll-over);
// with it hidden the mouse looks. W/A/S/D move, Q/E down/up, Shift faster,
// Esc quits.
// Everything printed goes to the terminal and to
// Documents/Assetto Corsa/logs/openasetto_log.txt (app/debug_log.h).

#include "benchmark.h"
#include "car_hints.h"
#include "config/ini.h"
#include "debug_log.h"
#include "documents.h"
#include "gfx/debug_view.h"
#include "gfx/device.h"
#include "gfx/screen2d.h"
#include "render/camera_pass.h"
#include "render/shadow_maps.h"
#include "render/sky_box.h"
#include "race_ini_check.h"
#include "race_manager.h"
#include "start_game.h"
#include "starting_lights.h"
#include "session_view.h"
#include "car_fake_shadow.h"
#include "game_time.h"
#include "sim_cubemaps.h"
#include "suspension_avatar.h"
#include "weather_manager.h"
#include "camera_mode_start.h"
#include "car_animations.h"
#include "car_brake_lights.h"
#include "pit_stop.h"
#include "ideal_line.h"

#include <array>
#include "skin_choice.h"
#include "physics_race_cars.h"
#include "telemetry/recorded_driver.h"
#include "telemetry/shm_log.h"
#include "physics_session.h"
#include "sim.h"
#include "camera_car_manager.h"
#include "virtual_keys.h"
#include "key_script.h"
#include "camera_on_board.h"
#include "camera_drivable_manager.h"
#include "model_boundaries.h"
#include "car_avatar.h"
#include "splash_screen.h"
#include "sun_animator.h"
#include "esc_menu.h"
#include "ui/gui.h"
#include "video_settings.h"
#include "window_mouse.h"
#include "vfs/dlc.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <cstring>
#include <fstream>
#include <sstream>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using namespace oac;

namespace {

struct Options {
    fs::path root = "Game Files";
    fs::path raceIni; // default: the documents folder's cfg/race.ini
    bool top = false;
    std::string screenshot;
    int frames = 3;
    // --splash-screenshot <bmp>: each splash redraw during the load is saved
    // there, so the file ends as the last loading frame.
    std::string splashScreenshot;
    // --benchmark <acr> --replay-frame k: a replay played from frame k, seen
    // from the cockpit camera of its car 0 (docs/research/04-benchmark.md);
    // with --screenshot, frame k itself;
    // --onboard-ini: the user's cfg/camera_onboard.ini; --size W H the window.
    fs::path benchmark;
    int replayFrame = 0;
    fs::path onboardIni;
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
    fs::path cameraFile;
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
    fs::path cloudsFile;
};

// tools/ac_camera_probe's file: `fov f`, `near f`, `far f`, `aspect f`,
// `matrix` 16 floats, `splits` 4 floats; `#` lines are comments.
struct FixedCamera {
    float fov = 0, nearPlane = 0, farPlane = 0;
    core::mat44f matrix;
    float splits[4] = {};
};

// --clouds (see Options::cloudsFile).
void loadMeasuredClouds(const fs::path& file, render::SkyBox& sky, const config::Ini* race) {
    std::ifstream in(file);
    std::vector<render::SkyBox::CloudBillboard> clouds;
    float angle = 0.0f;
    bool haveAngle = false;
    std::string line;
    while (std::getline(in, line)) {
        std::istringstream s(line);
        std::string hash, key;
        s >> hash >> key;
        if (key == "cloud") {
            render::SkyBox::CloudBillboard c;
            std::string tex;
            s >> c.theta_rad >> c.phi_rad >> c.radius_mt >> c.speedMult >> tex;
            c.texture = sky.graphics.resourceStore->getTexture(tex, false);
            clouds.push_back(c);
        } else if (key == "lightingSettings") {
            float v = 0.0f;
            for (int i = 0; i <= 24 && (s >> v); ++i) {
                if (i == 24) {
                    angle = v; // LightingSettings::angle (+0x60, the 25th float)
                    haveAngle = true;
                }
            }
        }
    }
    const float base = race ? race->getFloat("LIGHTING", "SUN_ANGLE").value_or(0.0f) : 0.0f;
    const float t = haveAngle ? (angle - base) / 0.00439999998f : 0.0f;
    for (auto& c : clouds) c.phi_rad = c.phi_rad - c.speedMult * t;
    std::printf("clouds: %zu from %s (animation time %.3f s taken back)\n", clouds.size(), file.string().c_str(),
                static_cast<double>(t));
    if (!clouds.empty()) sky.clouds = std::move(clouds);
}

std::optional<FixedCamera> loadFixedCamera(const fs::path& file) {
    std::ifstream in(file);
    if (!in) return std::nullopt;
    FixedCamera c;
    int seen = 0;
    std::string key;
    while (in >> key) {
        if (key[0] == '#') {
            std::getline(in, key);
        } else if (key == "fov") {
            in >> c.fov, seen |= 1;
        } else if (key == "near") {
            in >> c.nearPlane, seen |= 2;
        } else if (key == "far") {
            in >> c.farPlane, seen |= 4;
        } else if (key == "matrix") {
            float m[16];
            for (float& v : m) in >> v;
            static_assert(sizeof(core::mat44f) == sizeof m);
            std::memcpy(&c.matrix, m, sizeof m);
            seen |= 8;
        } else if (key == "splits") {
            for (float& s : c.splits) in >> s;
            seen |= 16;
        } else {
            std::getline(in, key); // aspect and anything else: not used
        }
    }
    if (!in.eof() || seen != 31) return std::nullopt;
    return c;
}

double nowMS() {
    using namespace std::chrono;
    return duration<double, std::milli>(steady_clock::now().time_since_epoch()).count();
}

// changelog.txt's first line (wWinMain, SplashScreen's ctor); nullopt
// without the file.
std::optional<std::string> changelogFirstLine(const fs::path& root) {
    std::ifstream in(root / "changelog.txt");
    if (!in) return std::nullopt;
    std::string line;
    std::getline(in, line);
    if (!line.empty() && line.back() == '\r') line.pop_back(); // wifstream text mode drops the CR
    return line;
}

// checkRedirect (0x1400c1430): redirect.ini [REDIRECT] PATH →
// SetCurrentDirectoryW; ours moves the install root instead of the process.
void checkRedirect(fs::path& root) {
    const auto ini = config::Ini::load((root / "redirect.ini").string());
    if (!ini) return;
    const std::string path = ini->getString("REDIRECT", "PATH");
    root = fs::path(path);
}

// ResourceStore::getTexture for the GUI: PNGs from the install, through
// Screen2D, each path loaded once.
class ScreenTextures : public ui::TextureStore {
public:
    ScreenTextures(fs::path root, gfx::Screen2D& screen) : root_(std::move(root)), screen_(screen) {}
    bool exists(const std::string& path) override { return fs::exists(root_ / path); }
    ui::Texture get(const std::string& path) override {
        auto it = cache_.find(path);
        if (it != cache_.end()) return it->second;
        ui::Texture t;
        t.fileName = path;
        if (exists(path)) t.id = screen_.loadPng(root_ / path, t.width, t.height);
        return cache_[path] = t;
    }

private:
    fs::path root_;
    gfx::Screen2D& screen_;
    std::map<std::string, ui::Texture> cache_;
};

// A verbose INIReader::getInt (0x140235c70): a non-empty value is printed
// as "[SECTION] KEY: value"; an empty one is 0, silently.
int verboseInt(const config::Ini& ini, const char* section, const char* key) {
    const auto v = ini.getInt(section, key);
    if (!v) return 0;
    std::printf("[%s] %s: %d\n", section, key, *v);
    return *v;
}

} // namespace

int main(int argc, char** argv) {
    Options opt;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--root" && i + 1 < argc) opt.root = argv[++i];
        else if (a == "--race-ini" && i + 1 < argc) opt.raceIni = argv[++i];
        else if (a == "--top") opt.top = true;
        else if (a == "--free-camera") opt.freeCamera = true;
        else if (a == "--controls-log") opt.controlsLog = true;
        else if (a == "--key-script" && i + 1 < argc) opt.keyScript = argv[++i];
        else if (a == "--camera" && i + 1 < argc) opt.cameraFile = argv[++i];
        else if (a == "--shot-after" && i + 1 < argc) opt.shotAfter = std::atof(argv[++i]);
        else if (a == "--shot-at-step" && i + 1 < argc) opt.shotAtStep = std::atol(argv[++i]);
        else if (a == "--clouds" && i + 1 < argc) opt.cloudsFile = argv[++i];
        else if (a == "--drive" && i + 2 < argc) {
            opt.driveCapture = argv[++i];
            opt.driveRespawnPacket = std::atol(argv[++i]);
            if (i + 3 < argc && argv[i + 1][0] != '-') {
                opt.driveRaceStart = true;
                opt.driveStartTimeMS = std::strtod(argv[++i], nullptr);
                opt.drivePhysicsTime = std::strtod(argv[++i], nullptr);
                opt.driveStartStep = std::atol(argv[++i]);
            }
        }
        else if (a == "--screenshot" && i + 1 < argc) opt.screenshot = argv[++i];
        else if (a == "--frames" && i + 1 < argc) opt.frames = std::atoi(argv[++i]);
        else if (a == "--splash-screenshot" && i + 1 < argc) opt.splashScreenshot = argv[++i];
        else if (a == "--benchmark" && i + 1 < argc) opt.benchmark = argv[++i];
        else if (a == "--replay-frame" && i + 1 < argc) opt.replayFrame = std::atoi(argv[++i]);
        else if (a == "--onboard-ini" && i + 1 < argc) opt.onboardIni = argv[++i];
        else if (a == "--size" && i + 2 < argc) {
            opt.width = std::atoi(argv[++i]);
            opt.height = std::atoi(argv[++i]);
        } else if (a == "-request" || a == "-video_modes" || a == "-test" || a == "-get_car_range" ||
                   a == "-get_car_bestlap" || a == "-autodrive" || a == "-online") {
            // wWinMain's own switches (0x1400c29c0): each a tool mode, or the
            // multiplayer for -online — not ported.
            std::fprintf(stderr, "ERROR: %s is not ported\n", a.c_str());
            return 2;
        } else {
            std::fprintf(stderr, "unknown argument: %s\n", a.c_str());
            return 2;
        }
    }

    // 3. DebugLog: from here every printf goes to the log too.
    const app::DebugLog debugLog(opt.root);
    // 4. CrashGuard: the original installs its fault handler when acs.pdb
    // exists and prints "Installing CrashGuard Fault Handler"; ours has none.
    // 5. checkRedirect.
    checkRedirect(opt.root);

    // 7. SteamInit's DLC registration, from the Steam client's manifest.
    const auto dlcKeys = vfs::installedDlcKeys(vfs::appManifestFor(opt.root));
    std::printf("DLC keys registered: %zu of %zu\n", dlcKeys.size(), vfs::dlcTable().size());

    // 8. The version, from changelog.txt.
    const auto changelog = changelogFirstLine(opt.root);
    if (changelog) {
        std::printf("LOADING AC VERSION : %s ", changelog->c_str());
        std::printf("(x64)\n");
    }

    // 9. loadVideoSettings.
    const fs::path documents = app::documentsBase(opt.root);
    app::VideoSettings video = app::loadVideoSettings((documents / "cfg" / "video.ini").string());

    // 10. checkRaceINI (the benchmark plays a replay: no race.ini session).
    if (opt.raceIni.empty()) opt.raceIni = documents / "cfg" / "race.ini";
    std::string track, layout, car, skin;
    std::optional<config::Ini> raceIniData; // for initLighting, inside the Sim's load
    bool fixedSetup = false; // RaceManager::initOffline: [RACE] FIXED_SETUP > 0
    app::RaceControlState raceControl;
    std::vector<app::Session> raceSessions;
    // Game::isClosing (Game::shutdown sets it; Game::run leaves its loop).
    bool isClosing = false;
    std::optional<app::BenchmarkView> bench;
    if (!opt.benchmark.empty()) {
        std::string error;
        bench = app::loadBenchmarkView(opt.root, opt.benchmark, opt.onboardIni, dlcKeys, &error);
        if (!bench) {
            std::printf("ERROR: %s\n", error.c_str());
            return 1;
        }
        track = bench->replay.track;
        layout = bench->replay.trackLayout;
    } else {
        const auto race = config::Ini::load(opt.raceIni.string());
        std::string error;
        // A race.ini that does not open: what checkRaceINI returns then is
        // not read; ours stops with RaceManager::loadSessions' message.
        bool ok = false;
        if (!race) error = "race.ini not found";
        else ok = app::checkRaceIni(opt.root, *race, dlcKeys, error);
        if (!ok) {
            std::printf("ERROR: %s\n", error.c_str());
            SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "ERROR", error.c_str(), nullptr);
            std::printf("CLEAN EXIT\n");
            return 1;
        }
        track = race->getString("RACE", "TRACK");
        layout = race->getString("RACE", "CONFIG_TRACK");
        car = race->getString("RACE", "MODEL");
        skin = race->getString("CAR_0", "SKIN");
        raceIniData = race;
        fixedSetup = race->getInt("RACE", "FIXED_SETUP").value_or(0) > 0;
        // What the race control screen reads (docs/functions/acs.md, "The
        // race control screen"): initOffline's sessions (the RaceManager is
        // made with the Sim); initLighting's sun angle when [LIGHTING]
        // exists.
        raceSessions = app::readSessions(*race);
        if (race->hasSection("LIGHTING")) raceControl.sunAngle = race->getFloat("LIGHTING", "SUN_ANGLE").value_or(0.0f);
        // Grip, temperatures and wind keep PhysicsAvatar's constructor values
        // (grip 1, {26, 32}, wind zero): their later writers are not ported.
    }
    std::printf("SESSION: track '%s' layout '%s' car '%s'\n", track.c_str(), layout.c_str(), car.c_str());
    // 11. initLocalization writes Documents/Assetto Corsa/dblocales and sets
    // the locale (acLocaleSaveTemplate / acLocaleSaveDefault not read): not ported.

    // 12. Game::Game: the window. A WIDTH/HEIGHT of 0 (missing keys) falls
    // back to the desktop resolution, windowed — the original's log.txt
    // ("trying safe mode with desktop res", the swap chain "Windowed: 1").
    if (opt.width > 0 && opt.height > 0) {
        video.width = opt.width;
        video.height = opt.height;
        video.isFullscreen = false;
    }
    bool fullscreen = video.isFullscreen;
    if (video.width <= 0 || video.height <= 0) {
        int w = 0, h = 0;
        if (!gfx::desktopSize(w, h)) {
            std::printf("ERROR: no display: %s\n", SDL_GetError());
            return 1;
        }
        // GraphicsManager::GraphicsManager's safe mode (0x140201938): kglInit
        // again with the desktop's size, aaSamples 1, aaQuality 0, anisotropic
        // 4, windowed, no vsync, no triple buffer; then width, height,
        // aaSamples and aaQuality are written back into its videoSettings —
        // the splash's version line reads "AA: OFF" (captures/splash_orig).
        std::printf("Could not find a suitable video mode\n");
        std::printf("Could not initialize DirectX11 subsystem, trying safe mode with desktop res %d %d\n", w, h);
        video.width = w;
        video.height = h;
        video.aaSamples = 1;
        video.aaQuality = 0;
        fullscreen = false;
    }
    // GraphicsManager::initRenderFlags (0x140202f60), before kglInit:
    // system/cfg/graphics.ini [DX11], verbose.
    render::RendererFlags renderFlags;
    if (const auto gfxIni = config::Ini::load((opt.root / "system" / "cfg" / "graphics.ini").string())) {
        renderFlags.maxFrameLatency = verboseInt(*gfxIni, "DX11", "MAXIMUM_FRAME_LATENCY");
        if (const auto bias = gfxIni->getFloat("DX11", "MIP_LOD_BIAS")) {
            renderFlags.mipLodBias = *bias;
            std::printf("[DX11] MIP_LOD_BIAS: %f\n", static_cast<double>(*bias));
        }
    }
    std::string error;
    // The back buffer is width × height pixels (log.txt's swap chain
    // BufferDesc.Width/Height), scaled to the display by the system.
    auto device = gfx::Device::create(
        {"Assetto Corsa", video.width, video.height, false, fullscreen && opt.screenshot.empty(), false, false}, &error);
    if (!device) {
        std::printf("ERROR: %s\n", error.c_str());
        return 1;
    }
    std::printf("GPU: %s\n", std::string(device->driver()).c_str());

    // 13. system/cfg/assetto_corsa.ini, verbose.
    int sleepTime = 0;
    float disableShowMode = 0.0f;
    float overTimeMult = 1.5f; // RaceManager's ctor (0x3fc00000)
    if (const auto acIni = config::Ini::load((opt.root / "system" / "cfg" / "assetto_corsa.ini").string())) {
        sleepTime = verboseInt(*acIni, "ASSETTO_CORSA", "SLEEP_TIME");
        verboseInt(*acIni, "ASSETTO_CORSA", "WARNINGS_AS_ERRORS");
        // [TIMER] FORCE_TGT → ksTimerForceTGT: the Windows timer source; no
        // counterpart here.
        if (acIni->hasSection("TIMER")) verboseInt(*acIni, "TIMER", "FORCE_TGT");
        // OptionsManager's [OPTIONS] (its reader is not read; log.txt prints
        // the keys as a verbose getFloat): DISABLE_SHOW_MODE decides the
        // ESC menu after loading (Sim::Sim, 0x140194b03).
        disableShowMode = acIni->getFloat("OPTIONS", "DISABLE_SHOW_MODE").value_or(0.0f);
        std::printf("[OPTIONS] DISABLE_SHOW_MODE: %f\n", static_cast<double>(disableShowMode));
        // RaceManager::RaceManager (0x140132db0): [RACE] OVER_TIME_MULT when
        // the section exists (else the ctor's 1.5).
        if (acIni->hasSection("RACE")) overTimeMult = acIni->getFloat("RACE", "OVER_TIME_MULT").value_or(0.0f);
    }

    // 14. The SplashScreen, then Game::run.
    gfx::Screen2D screen;
    // kglCreateFont (0x1400198b0) prints this for every font; the family
    // comes from content/fonts (acFontCollection).
    std::printf("KGL CREATE FONT Segoe UI with locale \n");
    const fs::path fontFile = gfx::findFont(opt.root / "content" / "fonts", "Segoe UI", false);
    if (fontFile.empty()) std::printf("WARNING: no Segoe UI in content/fonts; no text drawn\n");
    // GraphicsManager's video settings: the fields its ported part reads.
    render::VideoSettings gmVideo;
    gmVideo.aaSamples = video.aaSamples;
    gmVideo.width = video.width;
    gmVideo.height = video.height;
    gmVideo.anisotropic = video.anisotropic;
    gmVideo.ppHDREnabled = video.ppHDREnabled;
    gmVideo.shadowMapSize = video.shadowMapSize;
    gmVideo.worldDetail = video.worldDetail;
    if (!screen.init(*device, opt.root, gmVideo, renderFlags, fontFile, &error)) {
        std::printf("ERROR: %s\n", error.c_str());
        return 1;
    }

    app::SplashScreen::Init splashInit;
    splashInit.screenWidth = video.width;
    splashInit.screenHeight = video.height;
    splashInit.aaSamples = video.aaSamples;
    splashInit.changelogFirstLine = changelog;
    float escMenuFadeMS = 0.0f;
    if (const auto fades = config::Ini::load((opt.root / "system" / "cfg" / "fades.ini").string())) {
        splashInit.haveFades = true;
        splashInit.fadeOutLoadingMS = fades->getFloat("FADE_OUT_LOADING", "MS").value_or(0.0f);
        escMenuFadeMS = fades->getFloat("ESC_MENU_FADE", "MS").value_or(0.0f);
    }
    auto loadImage = [&](const fs::path& relative) -> std::optional<app::SplashImage> {
        if (!fs::exists(opt.root / relative)) return std::nullopt;
        app::SplashImage image;
        image.file = relative;
        image.id = screen.loadPng(opt.root / relative, image.width, image.height);
        return image;
    };
    splashInit.splash = loadImage("content/gui/splash.png");
    // initHints: unless [REMOTE] or [REPLAY] ACTIVE — the offline session's car.
    if (!bench) {
        splashInit.car = car;
        splashInit.carLogo = loadImage("content/cars/" + car + "/logo.png");
        splashInit.hints = app::loadCarHints(opt.root, car, documents / "cfg" / "assists.ini", dlcKeys);
    }
    app::SplashScreen splash(splashInit);

    // Game::Game's ksgui::GUI (the skin, its textures through Screen2D).
    ScreenTextures guiTextures(opt.root, screen);
    ui::GUI gui(opt.root, guiTextures);
    app::EscMenu* escMenu = nullptr;

    // Font::getFontWrapper (0x1402010d0) keeps one wrapper per family +
    // " Italic" + " Bold"; each is a file of content/fonts here, loaded on
    // first use. Face 0 is Segoe UI regular (the splash's).
    std::map<std::string, int> faces{{"Segoe UI", 0}};
    auto faceFor = [&](const ui::DrawCmd& d) {
        std::string key = d.font == ui::FontType::Proportional ? "Segoe UI" : "Consolas";
        const std::string family = key;
        if (d.italic) key += " Italic";
        if (d.bold) key += " Bold";
        auto it = faces.find(key);
        if (it == faces.end()) {
            std::printf("KGL CREATE FONT %s with locale \n", family.c_str());
            const fs::path file = gfx::findFont(opt.root / "content" / "fonts", family, d.bold, d.italic);
            if (file.empty()) std::printf("WARNING: no %s in content/fonts; no text drawn with it\n", key.c_str());
            it = faces.emplace(key, screen.addFont(file)).first;
        }
        return it->second;
    };

    // Sim::Sim's ACCameraManager (its fade), the RaceManager's sessions, the
    // start lights; the main thread's CRT rand; game->gameTime.now.
    std::optional<app::CameraFade> cameraFade;
    std::optional<app::RaceManager> raceManager;
    std::optional<app::StartingLights> startingLights;
    core::CrtRandom mainRng;
    double gameNow = 0.0;

    auto drawList = [&](const ui::DrawList& list) {
        for (const ui::DrawCmd& d : list) {
            if (d.kind == ui::DrawCmd::Kind::Quad) {
                screen.quad(d.x0, d.y0, d.x1 - d.x0, d.y1 - d.y0, d.texture, d.color.r, d.color.g, d.color.b, d.color.a, d.angle);
            } else if (d.kind == ui::DrawCmd::Kind::Line) {
                screen.line(d.x0, d.y0, d.x1, d.y1, d.color.r, d.color.g, d.color.b, d.color.a);
            } else if (d.kind == ui::DrawCmd::Kind::LineStrip) {
                screen.lineStrip(d.strip, d.color.r, d.color.g, d.color.b, d.color.a);
            } else {
                const gfx::Align align = d.align == ui::Align::Left     ? gfx::Align::Left
                                         : d.align == ui::Align::Center ? gfx::Align::Center
                                                                        : gfx::Align::Right;
                screen.text(d.text, d.x0, d.y0, d.size, align, d.color.r, d.color.g, d.color.b, d.color.a, faceFor(d));
            }
        }
    };

    // The 2D layer of a frame, as Game::onIdle orders it: the GUI
    // (GUI::render), the tree's renderHUD — the splash (the root's first
    // child), then the Sim's start lights — and evOnPostGui: the camera
    // manager's fade over everything.
    auto drawSplash = [&](const gfx::Frame& frame, float dt, bool clear) {
        screen.begin();
        ui::DrawList guiDraws;
        gui.render(dt, guiDraws);
        drawList(guiDraws);
        auto postGui = [&] {
            if (!cameraFade) return;
            if (startingLights && raceManager) {
                ui::DrawList lights;
                startingLights->renderHUD({raceManager->hasSessionStarted(), raceManager->currentSession.sessionType,
                                           raceManager->getTimeToSessionStart()},
                                          static_cast<float>(video.width), false, lights);
                drawList(lights);
            }
            ui::DrawList fade;
            cameraFade->onPostGui(dt, static_cast<float>(video.width), static_cast<float>(video.height), fade);
            drawList(fade);
        };
        if (!splash.isActive()) {
            postGui();
            screen.end(frame, clear);
            return;
        }
        for (const app::SplashDraw& d : splash.renderHUD(dt)) {
            if (d.kind == app::SplashDraw::Kind::Quad) {
                screen.quad(d.x, d.y, d.w, d.h, d.image, d.r, d.g, d.b, d.a);
            } else {
                const gfx::Align align = d.align == app::TextAlign::Left     ? gfx::Align::Left
                                         : d.align == app::TextAlign::Center ? gfx::Align::Center
                                                                             : gfx::Align::Right;
                screen.text(d.text, d.x, d.y, d.size, align, d.r, d.g, d.b, d.a);
            }
        }
        postGui();
        screen.end(frame, clear);
    };
    auto presentSplash = [&](float dt) {
        device->pumpEvents();
        auto frame = device->beginFrame();
        if (!frame) return;
        drawSplash(*frame, dt, true);
        if (opt.splashScreenshot.empty()) device->submit(*frame);
        else if (!device->submitAndSave(*frame, opt.splashScreenshot.c_str(), &error)) std::printf("ERROR: %s\n", error.c_str());
    };

    std::optional<app::SessionView> session;
    std::optional<FixedCamera> fixedCamera;
    double initDoneMs = 0.0; // when TIME TO INIT was printed (--shot-after)
    if (!opt.cameraFile.empty()) {
        fixedCamera = loadFixedCamera(opt.cameraFile);
        if (!fixedCamera) {
            std::fprintf(stderr, "ERROR: cannot read the camera file %s\n", opt.cameraFile.string().c_str());
            return 2;
        }
    }
    std::optional<app::SunAnimator> sunAnimator;
    app::WeatherManager weatherManager; // Sim::Sim's WEATHER_MANAGER game object
    std::optional<app::TrackAvatar> trackAvatar; // Sim::loadTrack's
    app::Sim sim;                // sim.obj (sim.h: its main-thread channel so far)
    app::AsyncKeyState asyncKeys; // GetAsyncKeyState for the physics thread
    std::unique_ptr<app::PhysicsSession> physicsSession;
    std::optional<app::PhysicsRaceCars> raceCars; // what RaceManager reads of car 0
    std::optional<telemetry::ShmLog> driveLog;     // --drive
    std::optional<telemetry::RecordedControls> driveInputs;
    std::optional<telemetry::RecordedDriver> driveDriver;
    double driveStart = 0.0;
    // Sim::physicsAvatar: declared after everything its thread touches, so
    // it is destroyed (the thread joined) first.
    std::unique_ptr<app::PhysicsAvatar> physicsAvatar;
    std::optional<app::CameraModeStart> startCamera;
    std::optional<app::StartCameraOut> startCameraOut;
    // ACCameraManager's mode and its eCar object (CameraCarManager) over
    // car 0's CameraCarDefinitions (CarAvatar::initCameraCar).
    app::CameraMode cameraMode = app::CameraMode::Start;
    std::vector<app::CameraCarDefinition> carCameras;
    app::CameraCarManager cameraCar;
    std::optional<app::CarCameraOut> carCameraOut;
    // Sim::initHDRLevels: system/cfg/lighting.ini [HDR] MIN_EXPOSURE,
    // MAX_EXPOSURE (the ctor's 0 and 10000 when the file is not opened).
    float hdrMinExposure = 0.0f, hdrMaxExposure = 10000.0f;
    // Sim::cameraFadeTime (+0x224): system/cfg/fades.ini
    // [CHANGE_CAMERA_FADE] MS · 0.001f (0x3a83126f); 0 when not opened.
    float cameraFadeTime = 0.0f;
    // The scene camera's nearPlane as setMode leaves it (eCar: 0.05f).
    float sceneNearPlane = 0.1f;
    bool f6WasDown = false; // ours: F6's edge (WM_KEYDOWN repeats are not)
    // Car 0's CarAvatar (car_avatar.h: the parts moved there so far).
    app::CarAvatar carAvatar;
    // ACCameraManager's cameraOnBoard (eCockpit) for car 0, and the scene
    // camera it writes.
    std::optional<app::CameraOnBoard> onBoardCamera;
    std::optional<app::CameraDrivableManager> drivableCamera; // eDrivable
    render::Camera drivableCam;           // the scene camera eDrivable writes
    app::DrivableCameraOut drivableOut;   // and its fov, planes, splits
    app::CameraMode lastDrivingMode = app::CameraMode::Cockpit; // ACCameraManager::lastDrivingMode
    render::Camera onBoardCam;
    bool f1WasDown = false;
    core::mat44f sceneCameraMatrix; // the scene camera's matrix of the last frame drawn
    std::optional<app::KeyScript> keyScript; // --key-script
    if (!opt.keyScript.empty()) {
        std::string err;
        keyScript = app::KeyScript::load(opt.keyScript, &err);
        if (!keyScript) {
            std::fprintf(stderr, "ERROR: --key-script: %s\n", err.c_str());
            return 2;
        }
    }
    std::optional<app::CarAnimations> carAnimations;
    std::optional<app::CarBrakeLights> brakeLights;
    std::optional<app::PitStop> pitStop;
    std::optional<app::SuspensionAvatar> suspensionAvatar; // CarAvatar::suspensionAvatar
    std::optional<app::CarFakeShadow> fakeShadow;          // the car's CarFakeShadow
    render::Node* idealLine = nullptr; // TrackAvatar::idealLine (owned by the track node)
    bool assistIdealLine = false;      // DrivingAssistManager::idealLine (+0x60)
    // CarAvatar::updateInPitlaneState's input: each tyre's last copied
    // SurfaceDef isPitlane (Car::getPhysicsState copies it only when the
    // tyre's surfaceDef is not null). Sampled once per frame here, the
    // original once per physics step.
    std::array<bool, 4> tyrePitlane{};
    std::unique_ptr<render::ShadowMaps> shadowMaps; // the scene camera's (CameraForward ← CameraShadowMapped)
    std::unique_ptr<render::SkyBox> skyBox;
    // CameraForward's cube map (Sim::initCubemaps), and the static cube
    // map's model (Sim::initStaticCubemap) until its draw.
    std::unique_ptr<app::SceneCubeMap> sceneCube;
    std::optional<render::Kn5Scene> staticCubemapModel;
    std::optional<render::LightingSettings> postLoadLighting; // the lighting at Sim::onPostLoad
    gfx::DebugView view;
    core::vec3f eye{}, lo{}, hi{};
    float yaw = 0.0f, pitch = -0.15f;
    int recordedFrames = 0;
    app::ReplayClock clock;
    clock.currentFrame = opt.replayFrame;

    // SplashScreen::postRender (0x1401a0e50): after the first presented
    // frame, the Sim is built here, synchronously; each splash message
    // redraws (setCurrentMessage: renderHUD(1.0f) and endScene).
    auto loadSim = [&]() -> bool {
        const double t0 = nowMS();
        app::SessionRequest request;
        request.root = opt.root;
        request.track = track;
        request.layout = layout;
        request.car = car;
        request.skin = skin;
        request.documents = documents;
        request.bench = bench ? &*bench : nullptr;
        // KunosSim's scene for the race session (the benchmark keeps the
        // debug view: its replay cars are drawn by parts there).
        if (!bench) request.graphics = screen.graphics();
        request.dlcKeys = dlcKeys;
        request.splashMessage = [&](const std::string& m) {
            splash.setCurrentMessage(m);
            presentSplash(1.0f);
        };
        // Sim::Sim (0x140192070): srand(ksGetSystemTime()) before
        // everything that draws — ksGetSystemTime is not read; the clock
        // here (the original's seed is the clock too: not reproducible).
        mainRng.srand(static_cast<std::uint32_t>(nowMS()));
        // Sim::Sim (0x140194529..): the SkyBox — its clouds draw on the main
        // thread's rand — before the scene graph and the RaceManager.
        if (!bench && screen.graphics()) skyBox = std::make_unique<render::SkyBox>(*screen.graphics(), raceIniData ? &*raceIniData : nullptr, mainRng);
        // RaceManager::initOffline: initLighting first, then Sim::loadTrack
        // (TrackAvatar's data/lighting.ini), then the cars.
        if (!bench && raceIniData) {
            sunAnimator = app::initLighting(*raceIniData, *screen.graphics());
            // Sim::loadTrack's TrackAvatar: its dynamic objects draw on the
            // main thread's rand here (initDynamicObjects, after init3D and
            // initPhysics — neither draws), before initOffline's wind and
            // skin draws; the models load with the scene below.
            trackAvatar.emplace(opt.root, track, layout);
            trackAvatar->drawDynamicObjects(mainRng);
            app::loadTrackLighting(trackAvatar->getDataFolder(), *screen.graphics());
        }
        // The physics of car 0 and the track (initOffline's physics side,
        // with the skin's draw in its place; in the original the track's
        // and the car's graphics load interleaved with it — here the
        // physics first, then the graphics, so log.txt's order differs).
        if (!bench && raceIniData && !car.empty()) {
            std::map<std::string, int> skinCounters; // initOffline's map<model, int>
            // The keyboard provider's GetAsyncKeyState: SDL's key state
            // (app/virtual_keys.h). --drive feeds the capture's inputs
            // instead: no provider.
            // The provider runs on the physics thread: it reads asyncKeys,
            // which the main loop fills each frame from the key script or SDL.
            physics::KeyboardCarControl::KeyDown keyDown;
            if (keyScript || (opt.driveCapture.empty() && opt.screenshot.empty()))
                keyDown = [&asyncKeys](int vk) { return asyncKeys.isDown(vk); };
            physicsSession = app::PhysicsSession::create(opt.root, track, car, *raceIniData, documents / "cfg", mainRng,
                                                         [&] {
                                                             request.skin = app::chooseSkin(opt.root, car, skin, skinCounters, mainRng);
                                                             // Sim::addCar → CarAvatar's ctor: checkACD first.
                                                             app::CarAvatar::checkACD(opt.root, car, dlcKeys);
                                                         },
                                                         std::move(keyDown));
            if (!physicsSession) return false;
            // Sim::Sim's PhysicsAvatar (built before the RaceManager in the
            // original — here after the physics it wraps, so its log lines
            // come later).
            physicsAvatar = std::make_unique<app::PhysicsAvatar>(
                *physicsSession, opt.root, documents / "cfg", [] { return nowMS(); },
                [&sim](std::function<void()> f) { sim.executeOnMainThread(std::move(f)); });
            physicsSession->setAvatar(physicsAvatar.get());
            // --controls-log: every 100th step, on the physics thread.
            if (opt.controlsLog) {
                app::PhysicsSession* ps = physicsSession.get();
                physicsAvatar->evOnStepCompleted.push_back([ps](const app::OnPhysicsStepCompleted&) {
                    if (ps->stepCounter() % 100 != 0) return;
                    const physics::Car& c = ps->car();
                    std::printf("CONTROLS step %u: gas %.3f brake %.3f steer %.3f clutch %.3f gear %d locked %d speed %.2f km/h\n",
                                ps->stepCounter(), c.controls.gas, c.controls.brake, c.controls.steer, c.controls.clutch,
                                ps->car().drivetrain().currentGear - 1, c.isControlsLocked() ? 1 : 0, c.getSpeed() * 3.6f);
                });
            }
        }
        request.trackAvatar = trackAvatar ? &*trackAvatar : nullptr;
        session = app::loadSessionView(request);
        // TrackAvatar's ctor ends with the best-lap spline's length.
        if (trackAvatar && physicsSession)
            trackAvatar->setTrackLength(physicsSession->engine().trackAI.bestLapSpline.spline.length());
        if (!session) return false;
        if (!session->carNode) {
            physicsAvatar.reset();
            physicsSession.reset();
        }
        // CarAvatar's ctor: car.ini [GRAPHICS] USE_ANIMATED_SUSPENSIONS
        // (getInt) 0 → "USING PHYSICS DRIVEN SUSPENSIONS" and a
        // SuspensionAvatar; else SuspensionAnimator (not ported). Then
        // CarLodManager::loadLod's addModel(the car's model) — here after
        // the model is built, so the log lines come later than the original's.
        if (physicsSession && session->carRootNode) {
            const auto carIni = physicsSession->carDataIni("car.ini");
            if ((carIni ? carIni->getInt("GRAPHICS", "USE_ANIMATED_SUSPENSIONS").value_or(0) : 0) == 0) {
                std::printf("USING PHYSICS DRIVEN SUSPENSIONS\n");
                suspensionAvatar.emplace(*session->carRootNode);
                const auto susIni = physicsSession->carDataIni("suspensions.ini");
                // loadLod's suspensionAvatar->addModel(model), every LOD in turn.
                if (session->carLods)
                    for (const app::CarLodDef& d : session->carLods->lods)
                        if (!d.nodes.empty()) suspensionAvatar->addModel(*d.nodes.front(), susIni ? &*susIni : nullptr);
            } else {
                std::printf("USING ANIMATED SUSPENSIONS\n");
                std::printf("WARNING: SuspensionAnimator is not ported\n");
            }
            // CarAvatar's CarFakeShadow on the Sim's CAR_SHADOWS node.
            const auto ambientIni = physicsSession->carDataIni("ambient_shadows.ini");
            fakeShadow.emplace(opt.root, car, *screen.graphics(), *session->carFakeShadowsNode, *session->carRootNode,
                               *session->carNode, carAvatar.physicsState, ambientIni ? &*ambientIni : nullptr);
        }
        // ACCameraManager::setMode(eStart) (DISABLE_SHOW_MODE 0): the start
        // camera around car 0.
        if (physicsSession) startCamera.emplace(opt.root, track, layout);
        // CarAvatar::initCameraCar (car 0's data/cameras.ini), Sim::
        // initHDRLevels, Sim's cameraFadeTime (its ctor).
        if (physicsSession) carCameras = app::initCameraCar(physicsSession->carDataIni("cameras.ini"));
        if (physicsSession) {
            // ACCameraManager's ctor: CameraOnBoard (0x1400c84e0) for car 0.
            const auto onboardIni = config::Ini::load((documents / "cfg" / "camera_onboard.ini").string());
            const auto managerIni = config::Ini::load((documents / "cfg" / "camera_manager.ini").string());
            const auto carIniData = physicsSession->carDataIni("car.ini");
            const auto viewIni = config::Ini::load((documents / "cfg" / "cars" / car / "view.ini").string());
            // CarAvatar::modelBoundaries (initPhysics: computeAAModelBoundaries
            // over collider.kn5's root).
            app::ModelBoundariesCoordinates bounds;
            if (const auto col = physics::loadKn5File(opt.root / "content" / "cars" / car / "collider.kn5"))
                bounds = app::computeModelBoundaries(*col);
            onBoardCamera.emplace(onboardIni ? &*onboardIni : nullptr, managerIni ? &*managerIni : nullptr,
                                  carIniData ? &*carIniData : nullptr, viewIni ? &*viewIni : nullptr, bounds);
            // ACCameraManager's ctor: CameraDrivableManager (0x1400c4a80).
            const auto drivableIni = config::Ini::load((opt.root / "system" / "cfg" / "camera_drivable.ini").string());
            const auto chaseIni = config::Ini::load((opt.root / "system" / "cfg" / "chase_cam.ini").string());
            const auto dashIni = physicsSession->carDataIni("dash_cam.ini");
            drivableCamera.emplace(drivableIni ? &*drivableIni : nullptr, managerIni ? &*managerIni : nullptr,
                                   onboardIni ? &*onboardIni : nullptr, carIniData ? &*carIniData : nullptr,
                                   dashIni ? &*dashIni : nullptr, chaseIni ? &*chaseIni : nullptr, bounds);
            // Car 0's CarAvatar: its physics, nodes and drivers; initPhysics'
            // graphicSteerLockDegrees; initCommonPostPhysics' video.ini keys.
            carAvatar.physics = &physicsSession->car();
            carAvatar.physicsAvatar = physicsAvatar.get();
            carAvatar.physicsSession = physicsSession.get();
            carAvatar.initPhysicsInfo(physicsSession->car());
            carAvatar.attachTyreCompoundChannel();
            // The setup screen's compound was applied in PhysicsSession::
            // create, before this handler existed (the original queues it to
            // the physics thread, after the CarAvatar is built): taken here.
            for (int i = 0; i < 4; ++i) carAvatar.currentTyreCompoundIndex[i] = physicsSession->car().tyre(i).compound();
            if (carIniData) carAvatar.readGraphicsOffset(*carIniData);
            carAvatar.suspensionAvatar = suspensionAvatar ? &*suspensionAvatar : nullptr;
            // Sim::addCar: the car's PIT and START spawn indices = its index (0).
            carAvatar.spawnPositionIndices["PIT"] = 0;
            carAvatar.spawnPositionIndices["START"] = 0;
            carAvatar.bodyTransform = session->carNode;
            carAvatar.steerTransformHR = session->steerTransform;
            carAvatar.orgSteerMatrix = session->orgSteerMatrix;
            carAvatar.driverModel_HR = session->driverHR.get();
            carAvatar.driverModel_LR = session->driverLR.get();
            const auto gameplayIni = config::Ini::load((documents / "cfg" / "gameplay.ini").string());
            carAvatar.initGraphicSteerLock(gameplayIni ? &*gameplayIni : nullptr);
            const auto videoIni = config::Ini::load((documents / "cfg" / "video.ini").string());
            carAvatar.readVideoIni(videoIni ? &*videoIni : nullptr);
        }
        if (const auto li = config::Ini::load((opt.root / "system" / "cfg" / "lighting.ini").string())) {
            hdrMinExposure = li->getFloat("HDR", "MIN_EXPOSURE").value_or(0.0f);
            hdrMaxExposure = li->getFloat("HDR", "MAX_EXPOSURE").value_or(0.0f);
        }
        if (const auto fi = config::Ini::load((opt.root / "system" / "cfg" / "fades.ini").string()))
            cameraFadeTime = fi->getFloat("CHANGE_CAMERA_FADE", "MS").value_or(0.0f) * 0.00100000005f;
        // Sim::Sim: the scene camera (CameraForward: its CubeMapRenderer and
        // a 512 cube), then Sim::initCubemaps (0x14019451d).
        if (session->scene && screen.graphics()) {
            sceneCube = std::make_unique<app::SceneCubeMap>(*screen.graphics());
            app::initCubemaps(*sceneCube, documents / "cfg" / "video.ini");
        }
        // TrackAvatar::TrackAvatar's ideal line (0x1401c58de) under the
        // track node, laid on the track by Track::rayCast; the data folder
        // as loadTrackLighting takes it.
        if (physicsSession && screen.graphics())
            idealLine = app::addIdealLine(opt.root, physics::trackDataFolder(track, layout), *screen.graphics(),
                                          physicsSession->trackSurfaces(), *session->trackNode);
        // DrivingAssistManager (0x1400fbd90): Documents' cfg/assists.ini
        // [ASSISTS] IDEAL_LINE ≠ 0 (getInt: a missing key is 0).
        if (const auto assists = config::Ini::load((documents / "cfg" / "assists.ini").string()))
            assistIdealLine = assists->getInt("ASSISTS", "IDEAL_LINE").value_or(0) != 0;
        // CarAvatar::initCommonPostPhysics: CarAnimations on the car's body
        // node.
        if (physicsSession) {
            const auto wingIni = physicsSession->carDataIni("wing_animations.ini");
            carAnimations.emplace(opt.root, car, physicsSession->driverEyesPosition(), session->carNode,
                                  wingIni ? &*wingIni : nullptr);
            // Then CarBrakeLights (0x1400d674e) on data/lights.ini.
            const auto lightsIni = physicsSession->carDataIni("lights.ini");
            brakeLights.emplace(lightsIni ? &*lightsIni : nullptr, session->carNode, *screen.graphics(), mainRng);
            // initOffline after the cars (their CarAvatars, the brake lights'
            // ksRand included) and RaceTimingServices: [WEATHER] NAME (when
            // the section exists) → Sim::applyCustomWeather — the clouds'
            // second generation draws on the main thread's rand here, as the
            // original's ("Update Clouds Generation" twice in log.txt).
            if (raceIniData && raceIniData->hasSection("WEATHER"))
                app::simApplyCustomWeather(weatherManager, raceIniData->getString("WEATHER", "NAME"), *screen.graphics(),
                                           skyBox.get(), mainRng);
            if (!opt.cloudsFile.empty() && skyBox) loadMeasuredClouds(opt.cloudsFile, *skyBox, raceIniData ? &*raceIniData : nullptr);
            // Sim::Sim's PitStop (0x140194818): the pit indicator at car
            // 0's PIT spawn (getSpawnPositionIndex: the map's default 0 →
            // AC_PIT_0) under the track node.
            const auto gameplayIni = config::Ini::load((documents / "cfg" / "gameplay.ini").string());
            pitStop.emplace(opt.root, *screen.graphics(), *session->trackNode, physicsSession->pitPosition(),
                            gameplayIni ? &*gameplayIni : nullptr);
            carAvatar.pitStop = &*pitStop; // sim->pitStop
        }
        if (!session->scene && !view.init(*device, session->geometry, &error)) {
            std::printf("ERROR: %s\n", error.c_str());
            return false;
        }
        // Camera: behind the car, along its +Z (the third row of its matrix).
        const core::mat44f& spawn = session->spawn;
        const core::vec3f carPos{spawn.M41, spawn.M42, spawn.M43};
        const core::vec3f carFwd{spawn.M31, spawn.M32, spawn.M33};
        eye = {carPos.x - carFwd.x * 7.0f, carPos.y + 2.5f, carPos.z - carFwd.z * 7.0f};
        yaw = std::atan2(carFwd.x, carFwd.z);
        // Bounds for the top view.
        lo = {1e30f, 1e30f, 1e30f};
        hi = {-1e30f, -1e30f, -1e30f};
        for (const auto& v : session->geometry.vertices) {
            lo = {std::fmin(lo.x, v.pos.x), std::fmin(lo.y, v.pos.y), std::fmin(lo.z, v.pos.z)};
            hi = {std::fmax(hi.x, v.pos.x), std::fmax(hi.y, v.pos.y), std::fmax(hi.z, v.pos.z)};
        }
        if (bench) {
            // ReplayManager::recordedFrames: taken as the cars' common frame count.
            recordedFrames = static_cast<int>(bench->replay.cars[0].frames.size());
            for (const auto& c : bench->replay.cars) recordedFrames = std::min(recordedFrames, static_cast<int>(c.frames.size()));
            if (opt.replayFrame < 0 || opt.replayFrame >= recordedFrames) {
                std::printf("ERROR: --replay-frame outside 0..%d\n", recordedFrames - 1);
                return false;
            }
        }
        // Sim::Sim: the camera manager (its fade from black), the race
        // manager (initOffline's sessions, setCurrentSession(0) on the
        // engine's clock, ksGetTime in ms).
        // (srand: at the top of loadSim.)
        cameraFade.emplace();
        raceManager.emplace(raceSessions, [] { return nowMS(); }, [&] { return gameNow; }, &*cameraFade, &mainRng);
        raceManager->overTimeMult = overTimeMult;
        if (physicsSession) {
            // The physics' share (setCurrentSession's penalty mode, the
            // race start's lambdas) and the cars: initOffline's timing
            // services and loadSessions' per-car lists. The car's guiName
            // (ui_car.json) is not read: the car's folder name.
            // Both reach the engine on the physics thread (PhysicsAvatar's
            // queued lambdas: the session info, lambda 910a5785).
            raceManager->setPhysicsPenaltyMode = [&](int m) {
                physicsSession->executeOnPhysicsThread([&, m] { physicsSession->engine().penaltyMode = m; });
            };
            raceManager->setPhysicsSessionStartTime = [&](double t) {
                physicsSession->executeOnPhysicsThread([&, t] { physicsSession->engine().setCurrentSessionStartTime(t); });
            };
            raceCars.emplace(*physicsSession, carAvatar, car);
            raceManager->attachCars(&*raceCars,
                                    static_cast<int>(physicsSession->engine().trackTiming.sectorsNormalizedPositions.size()),
                                    nowMS());
        }
        raceManager->setCurrentSession(0);
        // --drive: a capture's inputs from its respawn on (Options).
        if (physicsSession && !opt.driveCapture.empty()) {
            std::string err;
            driveLog = telemetry::ShmLog::load(opt.driveCapture, &err);
            if (!driveLog) {
                std::printf("ERROR: --drive: %s\n", err.c_str());
                return false;
            }
            driveInputs.emplace(*driveLog);
            driveDriver.emplace(*driveInputs);
            const std::uint32_t pre = static_cast<std::uint32_t>(opt.driveRespawnPacket + 300);
            // The original's start on our clock (rest_probe --race-start):
            // physicsTime of step n is the clock's start + 3 ms · n
            // (PhysicsDriveThread::run), the start known at step 1.
            if (opt.driveRaceStart)
                driveStart = opt.driveStartTimeMS - opt.drivePhysicsTime + 3.0 * static_cast<double>(opt.driveStartStep);
            std::printf("--drive: %s, respawn at step %u, inputs from packet %ld\n", opt.driveCapture.c_str(), pre + 1,
                        opt.driveRespawnPacket);
            // On the physics thread, before each step.
            physicsAvatar->driveThread.beforeStep = [&, pre](std::uint32_t step, double physicsTime) {
                if (step == 1 && opt.driveRaceStart) {
                    // The clock's origin is known once the first step runs.
                    physicsSession->engine().setCurrentSessionStartTime(driveStart + (physicsTime - 3.0));
                }
                if (step <= pre) return;
                if (step == pre + 1) {
                    std::printf("--drive: respawn at step %u\n", step);
                    // On the physics thread already: the lambda's body.
                    physics::goToSpawnPosition(physicsSession->car(), "PIT", physicsSession->spawnSet("PIT").at(0));
                }
                driveDriver->apply(physicsSession->car(), static_cast<std::int32_t>(opt.driveRespawnPacket + (step - pre - 1)));
            };
        }
        startingLights.emplace(guiTextures, mainRng);
        raceControl.restartCurrentSession = [&] { raceManager->restartCurrentSession(); };
        raceControl.skipCurrentSession = [&] { raceManager->skipCurrentSession(); };
        raceControl.shutdown = [&] { isClosing = true; };
        // Sim::Sim builds the ESC menu and adds it to the GUI; at its end
        // (0x140194b03) the menu is shown when no replay is loaded and
        // DISABLE_SHOW_MODE is 0 (the start camera, eStart, is not ported).
        app::EscMenu::Inputs menuIn;
        menuIn.screenWidth = video.width;
        menuIn.screenHeight = video.height;
        menuIn.fixedSetup = fixedSetup;
        menuIn.raceControl = &raceControl;
        menuIn.shutdown = raceControl.shutdown;
        menuIn.startGame = [&] {
            app::StartGameCalls calls;
            calls.unlockCar0 = [&] {
                if (physicsSession) carAvatar.setControlsLock(false);
            };
            // ACCameraManager::loadPreviousSessionUserCamera (0x1400337e0):
            // mode = persistanceCameraMode.lastCameraMode — the ctor's
            // eCockpit, then Documents' cfg/camera_manager.ini [LAST_CAMERA]
            // MODE (and DRIVABLE_MODE for the chase cameras). eCar sets the
            // scene camera's nearPlane 0.05f (0x3d4ccccd). Only eCar is
            // ported: another mode is reported and eCar stands in for it.
            calls.loadPreviousSessionUserCamera = [&] {
                int mode = 0, drivableMode = 0; // the ctor's {eCockpit, eChase}
                if (const auto cm = config::Ini::load((documents / "cfg" / "camera_manager.ini").string())) {
                    mode = cm->getInt("LAST_CAMERA", "MODE").value_or(0);
                    drivableMode = cm->getInt("LAST_CAMERA", "DRIVABLE_MODE").value_or(0);
                }
                // CameraDrivableManager::setCurrentCamera(lastDrivableCameraMode),
                // then the mode with setMode's per-mode work. eCockpit,
                // eDrivable and eCar are ported; another mode is reported
                // and eCar stands in for it.
                if (drivableCamera) drivableCamera->setCurrentCamera(drivableMode);
                if (mode == static_cast<int>(app::CameraMode::Cockpit) && onBoardCamera) {
                    cameraMode = app::CameraMode::Cockpit;
                    lastDrivingMode = app::CameraMode::Cockpit;
                    return;
                }
                if (mode == static_cast<int>(app::CameraMode::Drivable) && drivableCamera) {
                    cameraMode = app::CameraMode::Drivable;
                    lastDrivingMode = app::CameraMode::Drivable;
                    return;
                }
                if (mode != static_cast<int>(app::CameraMode::Car))
                    std::printf("WARNING: camera mode %d (camera_manager.ini LAST_CAMERA) is not ported; the car cameras (F6) stand in\n",
                                mode);
                cameraMode = app::CameraMode::Car;
                sceneNearPlane = 0.0500000007f;
            };
            app::startGame(escMenu->setupState, *cameraFade, *raceManager, *escMenu, &*raceManager, calls);
        };
        menuIn.escMenuFadeMS = escMenuFadeMS;
        escMenu = new app::EscMenu(&gui, menuIn);
        gui.addControl(escMenu);
        escMenu->setVisible(!bench && disableShowMode == 0.0f);
        // Sim::Sim's end (the call at 0x140195213): PhysicsAvatar::
        // startPhysics — the physics thread runs from here.
        if (physicsAvatar) physicsAvatar->startPhysics();
        // Sim::onPostLoad (0x14019e020): unless the game is closing,
        // initStaticCubemap — its model is loaded here (log.txt's LOADING
        // MODEL before TIME TO INIT); its six faces are drawn at the first
        // scene frame (ours draws only inside a frame), from what the
        // original has at this point: the scene camera's matrix is still
        // Camera's ctor identity — measured (tools/ac_camera_probe
        // --watch, captures/camwatch: the identity from the camera's
        // creation until the first update after loading) — and the lighting
        // before any frame's update (kept here).
        if (sceneCube && !isClosing) {
            if (auto m = app::loadStaticCubemapModel(opt.root, track, *screen.graphics())) staticCubemapModel.emplace(std::move(*m));
            postLoadLighting = screen.graphics()->lightingSettings;
        }
        splash.onLoaded();
        initDoneMs = nowMS();
        std::printf("TIME TO INIT: %f\n", initDoneMs - t0);
        return true;
    };

    const bool interactive = opt.screenshot.empty();
    std::vector<gfx::DrawItem> items;
    // Game's GameTime (its ctor: cappedFPS = video.ini FPS_CAP_MS).
    app::GameTime gameTime;
    gameTime.cappedFPS = video.fpsCapMS;
    gameTime.startTime = nowMS();
    int exitCode = 0;
    // Game::run: one onIdle per pass while the window lives.
    while (device->pumpEvents()) {
        // Game::run: closing → evOnShutdownRequested, and the loop ends.
        if (isClosing) break;
        // Game::onIdle: GameTime::update first; its deltaT (at most 0.2 s —
        // the frame after the load included) is the frame's dt.
        gameTime.update([] { return nowMS(); });
        const float dt = gameTime.deltaT;

        // The window's mouse into the GUI (RenderWindow's events → GUI). Our
        // debug camera looks with the mouse only while the ESC menu is
        // hidden; with it shown the cursor is the GUI's.
        const bool menuOpen = escMenu != nullptr && escMenu->isVisible();
        if (session) device->setRelativeMouse(interactive && !bench && !menuOpen);
        // The Sim's game objects' update: the SunAnimator, paused while
        // sim->pauseMenu is visible (0x1401adc35: Sim +0x110 → Control
        // +0x150) — the in-race PauseMenu, not the ESCMenu shown after
        // loading; PauseMenu is not ported (hidden), so never paused here.
        if (sunAnimator) sunAnimator->update(*screen.graphics(), dt, false, skyBox.get());
        // TrackAvatar::update (a game object; its place among the others is
        // not read): the dynamic objects move.
        if (trackAvatar && session) trackAvatar->update(dt);
        // Sim::update: the functions the physics thread queued for this one.
        sim.runMainThreadFunctions();
        // PhysicsAvatar::update: car 0's physicsState from the last step
        // (the physics runs on its own thread), and CarAvatar's body node at
        // the car's body matrix.
        if (physicsSession && physicsAvatar) {
            physicsAvatar->update(dt, {&carAvatar});
            session->carNode->matrix = carAvatar.bodyMatrix();
            // CarAvatar::update (car_avatar.h). ACCameraManager::
            // isCameraOnBoard (0x1400336f0): the focused car in eCockpit, or
            // eDrivable's eDash.
            app::CarAvatarFrame cf;
            cf.dt = dt;
            cf.cameraMode = cameraMode;
            cf.dash = cameraMode == app::CameraMode::Drivable && drivableCamera &&
                      drivableCamera->currentMode == app::DrivableCamera::Dash;
            cf.onBoard = cameraMode == app::CameraMode::Cockpit || cf.dash;
            cf.worldMatrix = carAvatar.physicsState.worldMatrix;
            cf.sceneCamera = sceneCameraMatrix;
            carAvatar.update(cf);
            // SuspensionAvatar::update (a game object of the CarAvatar).
            if (suspensionAvatar) suspensionAvatar->update(carAvatar.physicsState);
        }
        // --key-script: the events due by now (from TIME TO INIT); a click
        // goes to the GUI as a press and release at that client point.
        if (keyScript && initDoneMs > 0.0) {
            for (const auto& e : keyScript->advance(nowMS() - initDoneMs)) {
                std::printf("KEYSCRIPT %.0f ms: %s 0x%x (step %u)\n", e.ms,
                            e.kind == app::KeyScriptEvent::Kind::Down ? "down" : e.kind == app::KeyScriptEvent::Kind::Up ? "up" : "click",
                            static_cast<unsigned>(e.vk), physicsAvatar ? physicsAvatar->stateStepCounter : 0u);
                if (e.kind != app::KeyScriptEvent::Kind::Click) continue;
                const float fx = static_cast<float>(e.x), fy = static_cast<float>(e.y);
                if (const auto d = app::toKglMouse({app::WindowMouseKind::Down, fx, fy, 1}, 1.0f, 1.0f, true)) gui.onMouseDown(*d);
                if (const auto u = app::toKglMouse({app::WindowMouseKind::Up, fx, fy, 1}, 1.0f, 1.0f, true)) gui.onMouseUp(*u);
            }
        }
        // The keys the physics thread's GetAsyncKeyState sees until the next
        // frame: the key script's, else SDL's (not with --drive / a shot).
        if (keyScript) {
            asyncKeys.update([&](int vk) { return keyScript->isDown(vk); });
        } else if (opt.driveCapture.empty() && opt.screenshot.empty()) {
            asyncKeys.update([&](int vk) {
                const SDL_Scancode sc = app::scancodeFromVirtualKey(vk);
                return sc != SDL_SCANCODE_UNKNOWN && device->isKeyDown(sc);
            });
        }
        // ESCMenu::render (0x1400fe420) step 1, each frame it is shown: car
        // 0's setControlsLock(true).
        if (menuOpen && physicsSession) carAvatar.setControlsLock(true);
        // Sim::onKeyDown (0x14019a940) case 0x75 (VK_F6): in eCar
        // CameraCarManager::nextCamera; otherwise lambda 53d05fae on the
        // camera manager's fade (sender the Sim) → setMode(eCar), and
        // fadeIn({colour, 0, cameraFadeTime}). What guards the key switch
        // (the menu, the window's focus) is not read.
        {
            const bool f6 = keyScript ? keyScript->isDown(0x75) : (interactive && device->isKeyDown(SDL_SCANCODE_F6));
            if (f6 && !f6WasDown && physicsSession && cameraFade && raceManager) {
                if (cameraMode == app::CameraMode::Car) {
                    cameraCar.nextCamera(carCameras);
                } else {
                    cameraFade->registerToFadeInEvent(
                        [&](bool) {
                            cameraMode = app::CameraMode::Car;
                            sceneNearPlane = 0.0500000007f; // setMode(eCar): nearPlane 0x3d4ccccd
                        },
                        &*raceManager);
                    cameraFade->fadeIn({app::FadeMode::Color, 0.0f, cameraFadeTime, &*raceManager});
                }
            }
            f6WasDown = f6;
        }
        // ACCameraManager::update (0x1400345e0): only the mode's object is
        // active. eCar: CameraCarManager::update on the CarAvatar's
        // bodyTransform matrix.
        // Sim::onKeyDown case 0x70 (VK_F1): setMode(eCockpit) at once
        // (ACCameraManager::setMode 0x1400340d0): from eCockpit → eDrivable;
        // from eDrivable → CameraDrivableManager::nextMode, back to eCockpit
        // when it wraps past eDash; from anything else → lastDrivingMode.
        // Then eCockpit / eDrivable become lastDrivingMode.
        {
            const bool f1 = keyScript ? keyScript->isDown(0x70) : (interactive && device->isKeyDown(SDL_SCANCODE_F1));
            if (f1 && !f1WasDown && onBoardCamera && drivableCamera) {
                if (cameraMode == app::CameraMode::Cockpit) cameraMode = app::CameraMode::Drivable;
                else if (cameraMode == app::CameraMode::Drivable)
                    cameraMode = drivableCamera->nextMode() ? app::CameraMode::Cockpit : app::CameraMode::Drivable;
                else cameraMode = lastDrivingMode;
                if (cameraMode == app::CameraMode::Cockpit || cameraMode == app::CameraMode::Drivable) lastDrivingMode = cameraMode;
            }
            f1WasDown = f1;
        }
        // The glances: the controls provider's getAction
        // (physicsState.actionsState's bits 0, 1, 9).
        const physics::CarPhysicsState& ps = carAvatar.physicsState;
        const bool lookingLeft = (ps.actionsState & (1 << 0)) != 0;
        const bool lookingRight = (ps.actionsState & (1 << 1)) != 0;
        const bool lookingBack = (ps.actionsState & (1 << 9)) != 0;
        // eDrivable: CameraDrivableManager::update on car 0.
        if (cameraMode == app::CameraMode::Drivable && physicsSession && drivableCamera && onBoardCamera) {
            app::DrivableCar dc;
            dc.world = ps.worldMatrix;
            dc.bodyMatrix = session->carNode->matrix;
            dc.rearSuspension[0] = ps.suspensionMatrix[2];
            dc.rearSuspension[1] = ps.suspensionMatrix[3];
            dc.accG = ps.accG;
            dc.speed = ps.speed;
            dc.lookingLeft = lookingLeft;
            dc.lookingRight = lookingRight;
            dc.lookingBack = lookingBack;
            drivableOut = drivableCamera->update(dt, dc, drivableCam, onBoardCamera->onBoardFov, onBoardCamera->farPlane);
        }
        // eCockpit: CameraOnBoard::update on car 0 (the glances from the
        // controls provider's getAction — physicsState.actionsState's bits).
        if (cameraMode == app::CameraMode::Cockpit && physicsSession && onBoardCamera) {
            app::OnBoardCar oc;
            oc.bodyMatrix = session->carNode->matrix;
            oc.driverEyesPosition = physicsSession->driverEyesPosition();
            oc.accG = ps.accG;
            oc.speed = ps.speed;
            oc.lookingLeft = lookingLeft;
            oc.lookingRight = lookingRight;
            oc.lookingBack = lookingBack;
            onBoardCamera->update(dt, oc, onBoardCam, mainRng);
        }
        if (cameraMode == app::CameraMode::Car && physicsSession)
            carCameraOut = cameraCar.update(carCameras, session->carNode->matrix, hdrMinExposure, hdrMaxExposure);
        // eStart: the start camera.
        if (cameraMode == app::CameraMode::Start && startCamera && physicsSession) {
            app::StartCameraCar sc;
            for (int i = 0; i < 4; ++i) sc.contact[i] = ps.tyreContactPoint[i];
            sc.worldMatrix = ps.worldMatrix;
            sc.driverEyesPosition = physicsSession->driverEyesPosition();
            sc.pitPosition = physicsSession->pitPosition();
            startCameraOut = startCamera->updateCar(dt, sc, mainRng);
        }
        // CarAvatar::update (0x1400dbbf2): car 0's door open while the
        // camera manager is in eStart (the start camera), closed otherwise;
        // then CarAnimations::update. Their order within a frame (two
        // game objects) is not read.
        if (carAnimations) {
            carAnimations->setDoorOpen(startCamera.has_value() && cameraMode == app::CameraMode::Start);
            // physicsState / physicsInfo: car 0's state this frame
            // (CarAvatar::setNewPhysicsState once per frame).
            carAnimations->update(dt, ps.steer, carAvatar.physicsInfo.steerLock);
        }
        // CarBrakeLights::update (a game object after CarAnimations).
        if (brakeLights && physicsSession) {
            app::CarLightsInput in;
            in.brake = ps.brake;
            in.lightsOn = (ps.statusBytes & 1u) != 0;
            in.flashAction = (ps.actionsState & (1 << 10)) != 0;
            in.kersIsCharging = ps.kersIsCharging;
            // CarAvatar::updateInPitlaneState: each tyre's copied
            // tyreSurfaceDef (kept from the last step that had a surface).
            for (int i = 0; i < 4; ++i) tyrePitlane[i] = ps.tyreSurfaceDef[i].isPitlane;
            in.inPitlane = tyrePitlane[0] || tyrePitlane[1] || tyrePitlane[2] || tyrePitlane[3];
            brakeLights->update(dt, in);
        }
        // DrivingAssistManager::update (0x1400fcb20): the ideal line's
        // isActive = the assist, every frame.
        if (idealLine) idealLine->isActive = assistIdealLine;
        // PitStop::update (a Sim game object; its order against the cars'
        // objects is not read).
        if (pitStop && raceManager) {
            app::PitStopInput in;
            in.sessionType = raceManager->currentSession.sessionType;
            // pauseMenu: the in-race pause menu, not ported (hidden);
            // isRaceOver: not ported (false before a race ends).
            in.escMenuVisible = menuOpen;
            in.carInPitlane = tyrePitlane[0] || tyrePitlane[1] || tyrePitlane[2] || tyrePitlane[3];
            const core::mat44f& b = session->carNode->matrix; // CarAvatar::bodyMatrix
            in.carPosition = {b.M41, b.M42, b.M43};
            pitStop->update(dt, in);
        }
        {
            int ww = 0, wh = 0;
            device->windowSize(ww, wh);
            const float sx = ww > 0 ? static_cast<float>(video.width) / static_cast<float>(ww) : 1.0f;
            const float sy = wh > 0 ? static_cast<float>(video.height) / static_cast<float>(wh) : 1.0f;
            for (const gfx::Device::MouseEvent& m : device->takeMouseEvents()) {
                const app::WindowMouseKind kind = m.kind == gfx::Device::MouseEvent::Kind::Down ? app::WindowMouseKind::Down
                                                  : m.kind == gfx::Device::MouseEvent::Kind::Up ? app::WindowMouseKind::Up
                                                                                                : app::WindowMouseKind::Move;
                const auto e = app::toKglMouse({kind, m.x, m.y, m.button}, sx, sy, device->cursorVisible());
                if (!e) continue;
                if (kind == app::WindowMouseKind::Down) gui.onMouseDown(*e);
                else if (kind == app::WindowMouseKind::Up) gui.onMouseUp(*e);
                else gui.onMouseMove(*e);
            }
        }
        // Game::onIdle after the window's messages: GameTime::update (now =
        // ksGetTime()), then the tree's update (RaceManager::update) when
        // deltaT > 0; the race control reads the session against the clock.
        gameNow = nowMS();
        // CarAvatar::update → updateFromChannels (0x1400dd390): the queued
        // laps (→ RaceManager::onLapCompleted, lambda 12a6a1fd), then the
        // splits (→ RaceTimingServices::onSectorSplit, lambda f13f7862).
        // Where CarAvatar stands among the tree's game objects against
        // RaceManager is not read: before it here.
        if (raceManager && physicsSession && dt > 0.0f) {
            const auto laps = physicsSession->takeLaps();
            const auto splits = physicsSession->takeSplits();
            for (const auto& e : laps) raceManager->onLapCompleted(e);
            for (const auto& e : splits)
                if (raceManager->rts) raceManager->rts->onSectorSplit(e);
            // updateFromChannels' third channel: the tyre compounds.
            carAvatar.updateTyreCompoundChannel();
            // The page's lap fields after them (an instrument line).
            if (raceManager->rts && (!laps.empty() || !splits.empty())) {
                const auto f = app::pageLapFields(*raceManager->rts, 0);
                std::printf("RACE step %u: %zu lap(s), %zu split(s) — completedLaps %d currentSectorIndex %d lastSectorTime %u "
                            "iLastTime %u iBestTime %u position %d\n",
                            physicsAvatar->stateStepCounter, laps.size(), splits.size(), f.completedLaps, f.currentSectorIndex,
                            f.lastSectorTime, ps.lastLap, ps.bestLap, raceManager->getCarLeaderboardPosition(0));
            }
        }
        if (raceManager && dt > 0.0f) raceManager->update(dt);
        if (raceManager) {
            raceControl.sessions = raceManager->sessions;
            // The current session's own copy (its start time, overtime).
            if (!raceControl.sessions.empty()) raceControl.sessions[static_cast<std::size_t>(raceManager->currentSessionIndex)] = raceManager->currentSession;
            raceControl.currentSessionIndex = raceManager->currentSessionIndex;
            raceControl.timeToSessionStart = raceManager->getTimeToSessionStart();
            raceControl.sessionTimeLeft = raceManager->getSessionTimeLeft();
        }

        auto frame = device->beginFrame();
        if (!frame) continue;
        if (session) {
            float mdx = 0, mdy = 0;
            device->takeMouseDelta(mdx, mdy);
            if (menuOpen) mdx = mdy = 0.0f;
            yaw += mdx * 0.003f;
            pitch = std::fmax(-1.5f, std::fmin(1.5f, pitch - mdy * 0.003f));
            const core::vec3f fwd{std::sin(yaw) * std::cos(pitch), std::sin(pitch), std::cos(yaw) * std::cos(pitch)};
            const core::vec3f right{std::cos(yaw), 0.0f, -std::sin(yaw)};
            const float speed = (device->isKeyDown(SDL_SCANCODE_LSHIFT) ? 60.0f : 12.0f) * dt;
            auto move = [&](core::vec3f d, float s) { eye = {eye.x + d.x * s, eye.y + d.y * s, eye.z + d.z * s}; };
            if (device->isKeyDown(SDL_SCANCODE_W)) move(fwd, speed);
            if (device->isKeyDown(SDL_SCANCODE_S)) move(fwd, -speed);
            if (device->isKeyDown(SDL_SCANCODE_D)) move(right, speed);
            if (device->isKeyDown(SDL_SCANCODE_A)) move(right, -speed);
            if (device->isKeyDown(SDL_SCANCODE_E)) move({0, 1, 0}, speed);
            if (device->isKeyDown(SDL_SCANCODE_Q)) move({0, 1, 0}, -speed);

            const float aspect = static_cast<float>(frame->width) / static_cast<float>(frame->height);
            gfx::Mat4 viewProj;
            if (bench) {
                if (interactive) clock.advance(dt, bench->replay.recordIntervalMS, recordedFrames);
                const app::BenchmarkPose pose =
                    app::benchmarkPose(*bench, clock.currentFrame, clock.blend(bench->replay.recordIntervalMS));
                // The original's matrices are row-vector (clip = p · V · P); the
                // shader's column-major clip = M · p takes the same 16 floats.
                const core::mat44f vp = core::mul(pose.camera.getViewMatrix(), pose.camera.getPerspectiveMatrix(aspect));
                const float* s = &vp.M11;
                for (int k = 0; k < 16; ++k) viewProj[static_cast<std::size_t>(k)] = s[k];
                items.clear();
                items.push_back({0, session->trackIndexCount, {}});
                for (std::size_t i = 0; i < pose.cars.size(); ++i) {
                    const app::BenchmarkCarPose& cp = pose.cars[i];
                    if (cp.lod < 0) continue;
                    const app::LodGeometry& g = session->modelLods[bench->carModel[i]][static_cast<std::size_t>(cp.lod)];
                    items.push_back({g.parts[0].firstIndex, g.parts[0].indexCount, cp.body});
                    const gfx::DrawItem& cockpit = g.parts[cp.cockpitHR ? 1 : 2];
                    items.push_back({cockpit.firstIndex, cockpit.indexCount, cp.body});
                    if (cp.cockpitHR) {
                        // CarAvatar::update (0x1400db830): STEER_HR's matrix =
                        // Rz(steerDeg · 0.017453292) · orgSteerMatrix. Its
                        // vertices were flattened at the original matrix W, so
                        // the turn is W⁻¹ · Rz · W in the car's frame.
                        core::mat44f m = cp.body;
                        if (g.hasSteerHR) {
                            const core::mat44f rz = gfx::createFromAxisAngle({0, 0, 1}, cp.steerDeg * 0.017453292f);
                            m = core::mul(core::mul(core::mul(gfx::inverseRigid(g.steerHR), rz), g.steerHR), cp.body);
                        }
                        items.push_back({g.parts[3].firstIndex, g.parts[3].indexCount, m});
                    } else {
                        items.push_back({g.parts[4].firstIndex, g.parts[4].indexCount, cp.body});
                    }
                }
            } else if (opt.top) {
                // Looking down -Y with +Z up the screen.
                const core::vec3f c{(lo.x + hi.x) * 0.5f, hi.y + 10.0f, (lo.z + hi.z) * 0.5f};
                const float w = std::fmax(hi.x - lo.x, (hi.z - lo.z) * aspect) * 1.05f;
                viewProj = gfx::multiply(gfx::orthoLH(w, w / aspect, 1.0f, hi.y - lo.y + 20.0f),
                                         gfx::lookAtLH(c, {c.x, c.y - 1.0f, c.z}, {0, 0, 1}));
            } else {
                viewProj = gfx::multiply(gfx::perspectiveLH(1.0f, aspect, 0.1f, 5000.0f),
                                         gfx::lookAtLH(eye, {eye.x + fwd.x, eye.y + fwd.y, eye.z + fwd.z}, {0, 1, 0}));
            }
            if (session->scene) {
                // KunosSim's main pass. Sim::renderScene traverses the world
                // matrices each frame, then the camera's renderPass. The
                // camera is CameraModeStart's (the mode after loading); with
                // --free-camera, or without car 0's physics, our free camera
                // (a viewing aid: its fov, near and far are not the
                // original's). The black clear is ours.
                gfx::Camera cam;
                cam.fov = 57.29578f;
                cam.nearPlane = 0.1f;
                cam.farPlane = 5000.0f;
                cam.matrix = gfx::inverseRigid(gfx::createLookAt(eye, {eye.x + fwd.x, eye.y + fwd.y, eye.z + fwd.z}, {0, 1, 0}));
                float splits[4] = {0, 0, 0, 0};
                const bool cockpitCam = cameraMode == app::CameraMode::Cockpit && onBoardCamera && !opt.freeCamera && !fixedCamera;
                const bool drivableCamOn =
                    cameraMode == app::CameraMode::Drivable && drivableCamera && !opt.freeCamera && !fixedCamera;
                const bool carCam = !cockpitCam && !drivableCamOn && cameraMode == app::CameraMode::Car && carCameraOut &&
                                    !opt.freeCamera && !fixedCamera;
                const bool startCam = (startCameraOut && !opt.freeCamera && !carCam && !cockpitCam && !drivableCamOn) || fixedCamera;
                if (drivableCamOn) {
                    // eDrivable: CameraDrivableManager::update's camera and splits.
                    cam.matrix = drivableCam.matrix;
                    cam.fov = drivableOut.fov;
                    cam.nearPlane = drivableOut.nearPlane;
                    cam.farPlane = drivableOut.farPlane;
                    for (int i = 0; i < 4; ++i) splits[i] = drivableOut.splits[i];
                } else if (cockpitCam) {
                    // eCockpit: CameraOnBoard::update's camera,
                    // setShadowMapsSplits(1.3, 80, 250, 500).
                    cam.matrix = onBoardCam.matrix;
                    cam.fov = onBoardCam.fov;
                    cam.nearPlane = onBoardCam.nearPlane;
                    cam.farPlane = onBoardCam.farPlane;
                    const float s[4] = {1.29999995f, 80.0f, 250.0f, 500.0f};
                    for (int i = 0; i < 4; ++i) splits[i] = s[i];
                } else if (carCam) {
                    // eCar: CameraCarManager::update's matrix and fov; the
                    // nearPlane setMode left (0.05f); farPlane as the start
                    // camera left it (15000).
                    cam.matrix = carCameraOut->matrix;
                    cam.fov = carCameraOut->fov;
                    cam.nearPlane = sceneNearPlane;
                    cam.farPlane = startCameraOut ? startCameraOut->farPlane : 15000.0f;
                    for (int i = 0; i < 4; ++i) splits[i] = carCameraOut->splits[i];
                } else if (fixedCamera) {
                    // --camera: the original's camera of a shot.
                    cam.matrix = fixedCamera->matrix;
                    cam.fov = fixedCamera->fov;
                    cam.nearPlane = fixedCamera->nearPlane;
                    cam.farPlane = fixedCamera->farPlane;
                    for (int i = 0; i < 4; ++i) splits[i] = fixedCamera->splits[i];
                } else if (startCam) {
                    cam.matrix = startCameraOut->matrix;
                    cam.fov = startCameraOut->fov;
                    cam.nearPlane = startCameraOut->nearPlane;
                    cam.farPlane = startCameraOut->farPlane;
                    for (int i = 0; i < 4; ++i) splits[i] = startCameraOut->splits[i];
                }
                const core::vec3f camPos{cam.matrix.M41, cam.matrix.M42, cam.matrix.M43};
                const bool modeSplits = startCam || carCam || cockpitCam || drivableCamOn;
                // CarLodManager::updateLodVisibility against the scene
                // camera of this frame (its caller — an Event<float> handler
                // the ctor registers — and its place in the frame are not read).
                sceneCameraMatrix = cam.matrix;
                if (session->carLods && session->carNode)
                    carAvatar.isDriverHR = session->carLods->updateLodVisibility({cam.matrix.M41, cam.matrix.M42, cam.matrix.M43}, cam.fov,
                                                                       session->carNode->matrix,
                                                                       cameraMode == app::CameraMode::Track);
                screen.setScene([&, cam, aspect, modeSplits, splits, camPos](render::GraphicsManager& gm) {
                    render::traverseWorldMatrices(*session->scene);
                    render::PassCamera pass;
                    pass.matrix = cam.matrix;
                    pass.proj = cam.getPerspectiveMatrix(aspect);
                    pass.view = cam.getViewMatrix();
                    pass.lod = {camPos, cam.fov, 1.0f, nullptr};
                    pass.clearMode = render::CameraClearMode::ColorAndDepth;
                    pass.clearColor[3] = 1.0f;
                    pass.maxLayer = 1.0e9f;
                    pass.nearPlane = cam.nearPlane;
                    pass.farPlane = cam.farPlane;
                    // CameraShadowMapped::render (0x14020cec0): the shadow
                    // maps, the screen's targets back, the main pass. The
                    // viewport back to the screen is ours (the shadow pass
                    // leaves the map's; who restores it in the original —
                    // CameraForward::render — is not read).
                    if (!shadowMaps) shadowMaps = std::make_unique<render::ShadowMaps>(gm, gm.videoSettings.shadowMapSize);
                    // The mode's setShadowMapsSplits (CameraModeStart::
                    // updateCar's, CameraCarManager::update's).
                    if (modeSplits) shadowMaps->setShadowMapsSplits(splits[0], splits[1], splits[2], splits[3]);
                    // The scene camera's skyBox (Camera +0x98).
                    if (skyBox) pass.skyBox = [&](const render::RenderContext& ctx) { skyBox->render(ctx); };
                    // Sim::initStaticCubemap's draw, at the first scene frame
                    // (see loadSim); the model deleted after it.
                    if (sceneCube && staticCubemapModel && staticCubemapModel->root) {
                        const render::LightingSettings frameLighting = gm.lightingSettings;
                        if (postLoadLighting) {
                            gm.lightingSettings = *postLoadLighting;
                            gm.updateLightingSetttings();
                        }
                        app::renderStaticCubemap(*sceneCube, *staticCubemapModel->root, core::mat44f{}, pass.skyBox);
                        gm.lightingSettings = frameLighting;
                        gm.updateLightingSetttings();
                        staticCubemapModel.reset();
                    }
                    shadowMaps->shadowMapPass(pass, cam.matrix, cam.nearPlane, *session->scene);
                    // CameraForward::render (0x14021fc40): after the shadow
                    // maps, CubeMapRenderer::render(cubeMap, blurredNode, this).
                    if (sceneCube) sceneCube->renderer.render(*sceneCube->cubeMap, *session->blurredNode, cam.matrix, pass.skyBox);
                    kgl::kglSetRenderTargets(kgl::kglGetScreenRenderTarget(), kgl::kglGetScreenDepthTarget());
                    gm.setViewport(0, 0, gm.videoSettings.width, gm.videoSettings.height);
                    std::vector<kgl::KGLRenderTarget*> shadowRT;
                    for (const auto& rt : shadowMaps->targets()) shadowRT.push_back(rt.kidDepth);
                    render::renderPass(gm, pass, *session->scene, &shadowRT);                });
            } else if (bench) {
                view.draw(*device, *frame, viewProj, items);
            } else {
                view.draw(*device, *frame, viewProj);
            }
            // The GUI, and the splash over the Sim until its fade-out ends.
            drawSplash(*frame, dt, false);
        } else {
            drawSplash(*frame, dt, true);
        }

        // A screenshot is of the session, the splash's fade-out and the
        // camera's fade from black (4 s, ACCameraManager's ctor) both over
        // (`--frames` counts the frames after that).
        const bool fadesOver = !splash.isActive() && (!cameraFade || cameraFade->finished());
        const bool shotDue =
            opt.shotAtStep >= 0 ? physicsAvatar && static_cast<long>(physicsAvatar->stateStepCounter) >= opt.shotAtStep
            : opt.shotAfter >= 0.0 ? initDoneMs > 0.0 && nowMS() - initDoneMs >= opt.shotAfter * 1000.0
                                   : fadesOver && --opt.frames <= 0;
        if (!interactive && session && shotDue) {
            if (!device->submitAndSave(*frame, opt.screenshot.c_str(), &error)) {
                std::printf("ERROR: %s\n", error.c_str());
                exitCode = 1;
            } else {
                std::printf("saved %s\n", opt.screenshot.c_str());
                if (physicsAvatar) {
                    // The shot's physics step and car 0's body world matrix (the
                    // frame's snapshot), in ac_camera_probe's `# step` /
                    // `# shotWorldMatrix` form.
                    std::printf("# step %u\n# shotWorldMatrix", physicsAvatar->stateStepCounter);
                    const core::mat44f w = carAvatar.physicsState.worldMatrix;
                    for (const float* p = &w.M11; p <= &w.M44; ++p) std::printf(" %.9g", static_cast<double>(*p));
                    std::printf("\n# lightingSettings");
                    const render::LightingSettings& l = screen.graphics()->lightingSettings;
                    static_assert(sizeof(render::LightingSettings) == 0xb4);
                    float lf[45];
                    std::memcpy(lf, &l, sizeof lf);
                    for (float v : lf) std::printf(" %.9g", static_cast<double>(v));
                    std::printf("\n");
                }
            }
            break;
        }
        device->submit(*frame);
        if (sleepTime > 0) SDL_Delay(static_cast<Uint32>(sleepTime)); // ksSleep(sleepTime) unless −1

        // evOnEndFrame → SplashScreen::postRender.
        if (splash.wantsLoad() && !loadSim()) {
            exitCode = 1;
            break;
        }
        if (!interactive && opt.shotAfter < 0.0 && opt.shotAtStep < 0 && splash.loadedSim() &&
            (splash.isActive() || (cameraFade && !cameraFade->finished()))) {
            // A screenshot does not wait for wall time: the fades run out
            // in 100 ms steps (a viewing aid, ours).
            gameTime.now = nowMS() - 100.0;
        }
    }
    // 15. The shutdown.
    std::printf("CLEAN EXIT\n");
    return exitCode;
}
