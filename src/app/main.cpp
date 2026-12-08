// openasetto: the entry point — wWinMain's order (acs.exe 0x1400c29c0,
// docs/functions/acs.md "The program's entry"), Game::run's frame loop, the
// splash screen while the session loads.
//
// What the session is today: race.ini's track and car loaded by the ported
// Sim, driven by the ported physics, drawn by KunosSim's renderer (the
// benchmark keeps the debug view), heard through the user's FMOD.
//
//   openasetto [--root <install>] [--race-ini <race.ini>]
//              [--top] [--screenshot <out.bmp> [--frames N]] [--splash-screenshot <out.bmp>]
//              [--benchmark <acr> [--replay-frame k] [--onboard-ini <ini>]]
//              [--size W H] [--free-camera] [--camera <ac_camera_probe file>] [--shot-after <s> | --shot-at-step <n>]
//              [--fmod <dir with the FMOD Studio API libraries>]
//
// Controls: with the ESC menu shown the mouse is the GUI's (clicks, roll-over);
// with it hidden the mouse looks. W/A/S/D move, Q/E down/up, Shift faster,
// Esc quits.
// Everything printed goes to the terminal and to
// Documents/Assetto Corsa/logs/openasetto_log.txt (app/debug_log.h).

#include "app_options.h"
#include "audio/audio_engine.h"
#include "benchmark.h"
#include "car_hints.h"
#include "kscommon/folder_encrypter.h"
#include "kscommon/ini_reader.h"
#include "kscommon/ks_timer.h"
#include "debug_log.h"
#include "documents.h"
#include "init_localization.h"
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
#include "game_object_proxy.h"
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

using app::FixedCamera;
using app::loadFixedCamera;
using app::loadMeasuredClouds;
using app::nowMS;
using app::Options;

namespace {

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
    const auto ini = ks::INIReader::open((root / "redirect.ini").string());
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
        else if (a == "--fmod" && i + 1 < argc) opt.fmodDirectory = argv[++i];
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
    ks::FolderEncrypter::keys.assign(dlcKeys.begin(), dlcKeys.end());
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
    std::optional<ks::INIReader> raceIniData; // for initLighting, inside the Sim's load
    bool fixedSetup = false; // RaceManager::initOffline: [RACE] FIXED_SETUP > 0
    app::RaceControlState raceControl;
    std::vector<app::Session> raceSessions;
    std::optional<app::BenchmarkView> bench;
    if (!opt.benchmark.empty()) {
        std::string error;
        bench = app::loadBenchmarkView(opt.root, opt.benchmark, opt.onboardIni, &error);
        if (!bench) {
            std::printf("ERROR: %s\n", error.c_str());
            return 1;
        }
        track = bench->replay.track;
        layout = bench->replay.trackLayout;
    } else {
        const auto race = ks::INIReader::open(opt.raceIni.string());
        std::string error;
        // A race.ini that does not open: what checkRaceINI returns then is
        // not read; ours stops with RaceManager::loadSessions' message.
        bool ok = false;
        if (!race) error = "race.ini not found";
        else ok = app::checkRaceIni(opt.root, *race, error);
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
        fixedSetup = race->getInt("RACE", "FIXED_SETUP") > 0;
        // What the race control screen reads (docs/functions/acs.md, "The
        // race control screen"): initOffline's sessions (the RaceManager is
        // made with the Sim); initLighting's sun angle when [LIGHTING]
        // exists.
        raceSessions = app::readSessions(*race);
        if (race->hasSection("LIGHTING")) raceControl.sunAngle = race->getFloat("LIGHTING", "SUN_ANGLE");
        // Grip, temperatures and wind keep PhysicsAvatar's constructor values
        // (grip 1, {26, 32}, wind zero): their later writers are not ported.
    }
    std::printf("SESSION: track '%s' layout '%s' car '%s'\n", track.c_str(), layout.c_str(), car.c_str());
    // 11. initLocalization (init_localization.h): dblocales written, the
    // locale from launcher.ini.
    app::initLocalization(documents, (opt.root / "").string());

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
    // Game::Game's ksInitTimer (after the window and the input devices,
    // before GraphicsManager): the engine's clock (nowMS = ksGetTime) and
    // log.txt's "QueryPerformanceFrequency: %f".
    ks::ksInitTimer();
    // GraphicsManager::initRenderFlags (0x140202f60), before kglInit:
    // system/cfg/graphics.ini [DX11], verbose (getInt / getFloat print a
    // non-empty value).
    render::RendererFlags renderFlags;
    if (auto gfxIni = ks::INIReader::open((opt.root / "system" / "cfg" / "graphics.ini").string())) {
        gfxIni->setVerboseMode(true);
        renderFlags.maxFrameLatency = gfxIni->getInt("DX11", "MAXIMUM_FRAME_LATENCY");
        renderFlags.mipLodBias = gfxIni->getFloat("DX11", "MIP_LOD_BIAS");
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
    if (const auto acIni = ks::INIReader::open((opt.root / "system" / "cfg" / "assetto_corsa.ini").string())) {
        // wWinMain's reader in verbose mode.
        ks::INIReader verbose = *acIni;
        verbose.setVerboseMode(true);
        sleepTime = verbose.getInt("ASSETTO_CORSA", "SLEEP_TIME");
        verbose.getInt("ASSETTO_CORSA", "WARNINGS_AS_ERRORS");
        // [TIMER] FORCE_TGT → ksTimerForceTGT: how wWinMain passes the value
        // is not read; the key is read for its log line only.
        if (acIni->hasSection("TIMER")) verbose.getInt("TIMER", "FORCE_TGT");
        // OptionsManager's [OPTIONS] (its reader is not read; log.txt prints
        // the keys as a verbose getFloat): DISABLE_SHOW_MODE decides the
        // ESC menu after loading (Sim::Sim, 0x140194b03).
        disableShowMode = acIni->getFloat("OPTIONS", "DISABLE_SHOW_MODE");
        std::printf("[OPTIONS] DISABLE_SHOW_MODE: %f\n", static_cast<double>(disableShowMode));
        // RaceManager::RaceManager (0x140132db0): [RACE] OVER_TIME_MULT when
        // the section exists (else the ctor's 1.5).
        if (acIni->hasSection("RACE")) overTimeMult = acIni->getFloat("RACE", "OVER_TIME_MULT");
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
    if (const auto fades = ks::INIReader::open((opt.root / "system" / "cfg" / "fades.ini").string())) {
        splashInit.haveFades = true;
        splashInit.fadeOutLoadingMS = fades->getFloat("FADE_OUT_LOADING", "MS");
        escMenuFadeMS = fades->getFloat("ESC_MENU_FADE", "MS");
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
        splashInit.hints = app::loadCarHints(opt.root, car, documents / "cfg" / "assists.ini");
    }
    app::SplashScreen splash(splashInit);
    // Game::Game's root (src/ksgame) and wWinMain's first child of it, the
    // splash screen (its proxy: it has no update; its renderHUD is
    // drawSplashHUD's, below).
    ksgame::Game gameTree;
    auto* splashNode = gameTree.root->addGameObject(new app::GameObjectProxy(u"splash", &gameTree, nullptr));
    // Game::isClosing (+0x270): Game::shutdown and the window's close
    // (Game::Game's lambda 0af82e1d on evOnClose) set it; Game::run leaves
    // its loop.
    bool& isClosing = gameTree.isClosing;

    // Game::Game's ksgui::GUI (the skin, its textures through Screen2D).
    ScreenTextures guiTextures(opt.root, screen);
    ui::GUI gui(opt.root, guiTextures);
    // Game::Game, after the GUI (0x140241880): system/cfg/audio_engine.ini
    // (not found → "ERROR: system/cfg/audio_engine.ini not found");
    // [SETTINGS] ENABLE_AUDIO ≠ 0, or the file missing → new AudioEngine.
    // Then cfg/audio.ini [LEVELS] MASTER clamped to [0, 1] (1 without the
    // file) → masterVolume; setVolume(masterVolume). ksgui::GUI::
    // setAudioEngine (the GUI's sounds) is not ported (docs/not-ported.md).
    std::unique_ptr<audio::AudioEngine> audioEngine;
    // Game::~Game (0x140241eb0) deletes the object tree before the
    // AudioEngine: this guard, destroyed before audioEngine, does it first.
    struct DeleteTreeFirst {
        ksgame::Game& game;
        ~DeleteTreeFirst() { game.deleteTree(); }
    } deleteTreeFirst{gameTree};
    float masterVolume = 1.0f;
    {
        const auto audioIni = ks::INIReader::open((opt.root / "system" / "cfg" / "audio_engine.ini").string());
        if (!audioIni) std::printf("ERROR: system/cfg/audio_engine.ini not found\n");
        // On Windows the install's own fmod64.dll / fmodstudio64.dll (the
        // original's 1.08.12) when --fmod is not given (rule 15a).
#if defined(_WIN32)
        if (opt.fmodDirectory.empty()) opt.fmodDirectory = opt.root.string();
#endif
        if (!audioIni || audioIni->getInt("SETTINGS", "ENABLE_AUDIO") != 0)
            audioEngine = std::make_unique<audio::AudioEngine>(opt.root, documents, opt.fmodDirectory);
        if (const auto levels = ks::INIReader::open((documents / "cfg" / "audio.ini").string())) {
            const float v = levels->getFloat("LEVELS", "MASTER");
            masterVolume = v <= 1.0f ? (0.0f <= v ? v : 0.0f) : 1.0f;
        }
        // With ENABLE_AUDIO=0 the original calls setVolume on a null
        // engine; ours skips it.
        if (audioEngine) audioEngine->setVolume(masterVolume);
        gameTree.audioEngine = audioEngine.get();
    }
    // Game::Game's KeyboardManager (0x14024195d). ksgui::GUI::GUI adds the
    // GUI as its first listener (0x140252132): GUI::onKeyDown / onKeyChar
    // (0x140254230 / 0x1402541e0) forward to every control's, not ported —
    // so the Sim is its only listener here.
    ksgame::KeyboardManager keyboard;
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

    // GetAsyncKeyState for the physics thread: before the Sim, so it outlives
    // the physics thread the Sim joins.
    app::AsyncKeyState asyncKeys;
    // The Sim (sim.h): its state; the names below are main()'s references to
    // its fields while its code moves into sim.cpp.
    app::Sim sim;
    auto& cameraFade = sim.cameraFade;
    // The main thread's CRT rand; game->gameTime.now.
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

    // SplashScreen::renderHUD (0x1401a0f90): the splash's draws onto the
    // screen — the tree's renderHUD reaches it (the root's first child),
    // and setCurrentMessage calls it alone.
    // SplashScreen::masterVolume (+0x80): postRender keeps the engine's
    // target volume there before the Sim is built.
    float splashMasterVolume = 1.0f;
    auto drawSplashHUD = [&](float dt) {
        const std::vector<app::SplashDraw> draws = splash.renderHUD(dt);
        // renderHUD's tail once loaded (0x1401a0f90): setVolume((1 −
        // clamp(fade, 0, 1)) · masterVolume) — the sound fades in as the
        // splash fades out.
        if (splash.loadedSim() && audioEngine) audioEngine->setVolume(splash.volumeFactor() * splashMasterVolume);
        for (const app::SplashDraw& d : draws) {
            if (d.kind == app::SplashDraw::Kind::Quad) {
                screen.quad(d.x, d.y, d.w, d.h, d.image, d.r, d.g, d.b, d.a);
            } else {
                const gfx::Align align = d.align == app::TextAlign::Left     ? gfx::Align::Left
                                         : d.align == app::TextAlign::Center ? gfx::Align::Center
                                                                             : gfx::Align::Right;
                screen.text(d.text, d.x, d.y, d.size, align, d.r, d.g, d.b, d.a);
            }
        }
    };
    splashNode->onRenderHUD = drawSplashHUD;
    // setCurrentMessage's frame (acs.md, "SplashScreen"): renderHUD(1.0f) of
    // the splash alone and GraphicsManager::endScene.
    auto presentSplash = [&](float dt) {
        device->pumpEvents();
        auto frame = device->beginFrame();
        if (!frame) return;
        screen.begin();
        drawSplashHUD(dt);
        screen.end(*frame, true);
        if (opt.splashScreenshot.empty()) device->submit(*frame);
        else if (!device->submitAndSave(*frame, opt.splashScreenshot.c_str(), &error)) std::printf("ERROR: %s\n", error.c_str());
    };

    auto& session = sim.session;
    std::optional<FixedCamera> fixedCamera;
    double initDoneMs = 0.0; // when TIME TO INIT was printed (--shot-after)
    if (!opt.cameraFile.empty()) {
        fixedCamera = loadFixedCamera(opt.cameraFile);
        if (!fixedCamera) {
            std::fprintf(stderr, "ERROR: cannot read the camera file %s\n", opt.cameraFile.string().c_str());
            return 2;
        }
    }
    auto& physicsAvatar = sim.physicsAvatar;
    auto& carAvatar = sim.carAvatar;
    std::optional<app::KeyScript> keyScript; // --key-script
    if (!opt.keyScript.empty()) {
        std::string err;
        keyScript = app::KeyScript::load(opt.keyScript, &err);
        if (!keyScript) {
            std::fprintf(stderr, "ERROR: --key-script: %s\n", err.c_str());
            return 2;
        }
    }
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
        // postRender (0x1401a0e50), before `new Sim`: masterVolume =
        // getVolume(true); setVolume(0) — silent while loading.
        if (audioEngine) {
            splashMasterVolume = audioEngine->getVolume(true);
            audioEngine->setVolume(0.0f);
        }
        app::SimContext ctx{opt,          track,         layout,          car,           skin,       documents,
                            bench,        raceIniData,   dlcKeys,         raceSessions,  video,      fixedSetup,
                            overTimeMult, escMenuFadeMS, disableShowMode, keyScript.has_value(),     *device,
                            screen,       gui,           guiTextures,     splash,        presentSplash,
                            mainRng,      asyncKeys,     gameNow,         raceControl,   isClosing,  escMenu,
                            view,         eye,           lo,              hi,            yaw,        recordedFrames,
                            initDoneMs,   error};
        if (!sim.load(ctx)) return false;
        // SplashScreen::postRender: the Sim added to the root after Sim::Sim
        // returns (its own children were added inside it); its update is
        // Sim::update (0x14019ef90).
        auto* simNode = gameTree.root->addGameObject(
            new app::GameObjectProxy(u"ACS_SIM", &gameTree, [&sim](float dt) { sim.update(dt); }));
        static_cast<app::GameObjectProxy*>(simNode)->onShutdown = [&sim] { sim.shutdown(); };
        sim.addGameObjects(gameTree, *simNode, track, car, documents);
        // Sim::Sim's game->keyboard->addGodListener(this) (0x1401944df).
        keyboard.addGodListener(&sim);
        return true;
    };

    const bool interactive = opt.screenshot.empty();
    std::vector<gfx::DrawItem> items;
    // Game's GameTime (its ctor: cappedFPS = video.ini FPS_CAP_MS).
    app::GameTime gameTime;
    gameTime.cappedFPS = video.fpsCapMS;
    gameTime.startTime = nowMS();
    int exitCode = 0;
    // evOnEndFrame, at onIdle's end whether or not the frame was drawn:
    // SplashScreen::postRender (the Sim built after the first frame); false
    // when the load failed.
    auto endFrame = [&]() -> bool {
        if (splash.wantsLoad() && !loadSim()) {
            exitCode = 1;
            return false;
        }
        if (!interactive && opt.shotAfter < 0.0 && opt.shotAtStep < 0 && splash.loadedSim() &&
            (splash.isActive() || (cameraFade && !cameraFade->finished()))) {
            // A screenshot does not wait for wall time: the fades run out
            // in 100 ms steps (a viewing aid, ours).
            gameTime.now = nowMS() - 100.0;
        }
        return true;
    };
    // Game::run: one onIdle per pass while the window lives.
    for (;;) {
        // RenderWindow::step's messages: the window's close (SDL's quit) is
        // WM_CLOSE → evOnClose → Game::Game's lambda 0af82e1d (isClosing =
        // true); the loop goes on to the test below.
        if (!device->pumpEvents()) isClosing = true;
        // Game::run: closing → evOnShutdownRequested (no handler ported),
        // and the loop ends.
        if (isClosing) break;

        // RenderWindow::step's messages, before onIdle: the keys and the
        // mouse into the GUI and Sim::onKeyDown. Our debug camera looks with
        // the mouse only while the ESC menu is hidden; with it shown the
        // cursor is the GUI's.
        const bool menuOpen = escMenu != nullptr && escMenu->isVisible();
        if (session) device->setRelativeMouse(interactive && !bench && !menuOpen);
        app::SimFrame simFrame;
        simFrame.menuOpen = menuOpen;
        simFrame.graphics = screen.graphics();
        simFrame.mainRng = &mainRng;
        simFrame.gameNow = &gameNow;
        simFrame.raceControl = &raceControl;
        sim.frame = &simFrame;
        // --key-script: the events due by now (from TIME TO INIT); a click
        // goes to the GUI as a press and release at that client point.
        if (keyScript && initDoneMs > 0.0) {
            for (const auto& e : keyScript->advance(nowMS() - initDoneMs)) {
                std::printf("KEYSCRIPT %.0f ms: %s 0x%x (step %u)\n", e.ms,
                            e.kind == app::KeyScriptEvent::Kind::Down ? "down" : e.kind == app::KeyScriptEvent::Kind::Up ? "up" : "click",
                            static_cast<unsigned>(e.vk), physicsAvatar ? physicsAvatar->stateStepCounter : 0u);
                // SendInput's key-down is one WM_KEYDOWN: the KeyboardManager's.
                if (e.kind == app::KeyScriptEvent::Kind::Down)
                    keyboard.onKeyDownEvent({static_cast<unsigned int>(e.vk)});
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
                // VK_LBUTTON (1), VK_RBUTTON (2): the mouse's buttons
                // (CameraMouseControlBase::mouseLook's).
                if (vk == 1) return device->isMouseButtonDown(1);
                if (vk == 2) return device->isMouseButtonDown(3);
                const SDL_Scancode sc = app::scancodeFromVirtualKey(vk);
                return sc != SDL_SCANCODE_UNKNOWN && device->isKeyDown(sc);
            });
        }
        // The window's WM_KEYDOWNs (WndProc 0x140030940 → onKeyDown
        // 0x1401fda30 → evOnKeyDown → KeyboardManager::onKeyDownEvent), in
        // order, repeats included; with a key script the script's only.
        for (const SDL_Scancode sc : device->takeKeyDowns()) {
            if (keyScript || !interactive) continue;
            if (const int vk = app::virtualKeyFromScancode(sc)) keyboard.onKeyDownEvent({static_cast<unsigned int>(vk)});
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

        // Game::onIdle (0x140242730): GameTime::update first — its deltaT
        // (at most 0.2 s, the frame after the load included) is the frame's
        // dt, its now the game clock RaceManager reads; then, when deltaT >
        // 0, Game::update over the tree (src/ksgame; the Sim's objects in
        // the original's order, sim.cpp addGameObjects).
        gameTime.update([] { return nowMS(); });
        const float dt = gameTime.deltaT;
        simFrame.dt = dt;
        gameNow = gameTime.now;
        // The whole of update and render is inside onIdle's deltaT > 0;
        // without it only evOnEndFrame runs.
        if (dt <= 0.0f) {
            if (!endFrame()) break;
            continue;
        }
        // The splash's GameObject +0x30 is SplashScreen's own isActive.
        splashNode->isActive = splash.isActive();
        // GameStats' clocks (Game::onIdle, ksGetQPTTime): t0 before update.
        const double statsT0 = ks::ksGetQPTTime();
        gameTree.update(gameTree.root, dt);
        const double statsT1 = ks::ksGetQPTTime();
        gameTree.stats.updateTime = statsT1 - statsT0;

        // GraphicsManager::beginScene.
        auto frame = device->beginFrame();
        if (!frame) {
            if (!endFrame()) break;
            continue;
        }
        screen.begin();
        simFrame.screenWidth = static_cast<float>(video.width);
        simFrame.drawHUD = drawList;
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
            gfx::Mat4 viewProj{};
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
            // SIM_SCREEN's render: Sim::renderScene; the benchmark's and the
            // scene-less session's debug view are ours.
            simFrame.renderSimScreen = [&, aspect, viewProj, fwd](float) {
                if (session->scene) {
                    sim.renderScene(screen, aspect, opt.freeCamera, fixedCamera ? &*fixedCamera : nullptr, eye, fwd);
                } else if (bench) {
                    view.draw(*device, *frame, viewProj, items);
                } else {
                    view.draw(*device, *frame, viewProj);
                }
            };
        }
        // Game::render(root).
        gameTree.render(gameTree.root, dt);
        const double statsT2 = ks::ksGetQPTTime();
        gameTree.stats.renderTime = statsT2 - statsT1;
        // setScreenSpaceMode and evOnPreGUI are drawn in screen.end(). Then,
        // with isRenderingGui (Game::Game: true; its other writers not
        // searched), GUI::render — its ESCMenu::render sets the controls
        // lock (afterUpdate) — and Game::renderHUD(root): the splash, then
        // the Sim's STARTING_LIGHTS.
        {
            ui::DrawList guiDraws;
            gui.render(dt, guiDraws);
            drawList(guiDraws);
        }
        sim.afterUpdate(simFrame);
        gameTree.renderHUD(gameTree.root, dt);
        // evOnPostGui: ACCameraManager's fade over all of it.
        if (cameraFade) {
            ui::DrawList fade;
            cameraFade->onPostGui(dt, static_cast<float>(video.width), static_cast<float>(video.height), fade);
            drawList(fade);
        }
        {
            const double statsT3 = ks::ksGetQPTTime();
            gameTree.stats.cpuTime = statsT3 - statsT0;
            gameTree.stats.renderHUDTime = statsT3 - statsT2;
        }
        // Game::onIdle: renderAudio over the tree (no node renders audio
        // yet: CarAudioFMOD, TrackAudio not ported), then
        // AudioEngine::update(deltaT) (0x140242730).
        const double statsT4 = ks::ksGetQPTTime();
        gameTree.renderAudio(gameTree.root, dt);
        if (audioEngine) audioEngine->update(dt);
        // (double)(float)(t5 − t4): CVTSD2SS, CVTSS2SD (0x140242a12).
        gameTree.stats.renderAudioTime = static_cast<double>(static_cast<float>(ks::ksGetQPTTime() - statsT4));
        // The recorded 2D over the scene, or over black before the Sim.
        screen.end(*frame, !session);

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
        if (!endFrame()) break;
    }
    // Game::run's tail (0x140242eb0): AudioEngine::stop, isClosing = true,
    // shutdownObject for each of the root's children, the root's own
    // shutdown (vtable +0x28).
    if (audioEngine) audioEngine->stop();
    isClosing = true;
    for (ksgame::GameObject* child : gameTree.root->gameObjects) gameTree.shutdownObject(child);
    gameTree.root->shutdown();
    // 15. The shutdown.
    std::printf("CLEAN EXIT\n");
    return exitCode;
}
