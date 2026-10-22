// openasetto: the entry point. Arguments, loading the session, the frame loop.
//
// What runs today: the session from race.ini (TRACK, MODEL), the track's kn5
// files from its models.ini, the car's main kn5, all through the engine's own
// readers; drawn by the debug geometry view (gfx/debug_view.h — not the
// original's renderer). No physics yet.
//
//   openasetto [--root <install>] [--race-ini <race.ini>]
//              [--top] [--screenshot <out.bmp> [--frames N]]
//
// Controls: mouse looks, W/A/S/D move, Q/E down/up, Shift faster, Esc quits.

#include "benchmark.h"
#include "config/ini.h"
#include "gfx/debug_view.h"
#include "gfx/device.h"
#include "model/kn5.h"
#include "model/kn5_flatten.h"
#include "vfs/dlc.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using namespace oac;

namespace {

struct Options {
    fs::path root = "Game Files";
    fs::path raceIni;
    bool top = false;
    std::string screenshot;
    int frames = 3;
    // --benchmark <acr> --replay-frame k: a replay played from frame k, seen
    // from the cockpit camera of its car 0 (docs/research/04-benchmark.md);
    // with --screenshot, frame k itself;
    // --onboard-ini: the user's cfg/camera_onboard.ini; --size W H the window.
    fs::path benchmark;
    int replayFrame = 0;
    fs::path onboardIni;
    int width = 1600, height = 900;
};

std::optional<model::Kn5File> loadKn5(const fs::path& path, const std::set<std::int32_t>& dlcKeys) {
    // KN5IO::load prints this line for every model (log.txt).
    std::printf("LOADING MODEL %s\n", path.string().c_str());
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        std::printf("ERROR: cannot open %s\n", path.string().c_str());
        return std::nullopt;
    }
    const std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(in), {}};
    auto result = model::parseKn5(bytes);
    if (!result.file) {
        std::printf("ERROR: %s: %s\n", path.string().c_str(), result.error.c_str());
        return std::nullopt;
    }
    std::printf("VERSION=%d\n", result.file->version);
    // KN5IO::load returns no model for a non-zero key not registered by
    // SteamInit (KN5IO::addDLCKey); registered = installed per the manifest.
    if (result.file->dlcKey && *result.file->dlcKey != 0 && dlcKeys.count(*result.file->dlcKey) == 0) {
        std::printf("ERROR: %s needs DLC key %d, which is not registered (DLC not installed)\n", path.string().c_str(),
                    *result.file->dlcKey);
        return std::nullopt;
    }
    return std::move(result.file);
}

bool isZero(const std::optional<core::vec3f>& v) { return !v || (v->x == 0 && v->y == 0 && v->z == 0); }

} // namespace

int main(int argc, char** argv) {
    Options opt;
    if (const char* home = std::getenv("HOME")) {
        opt.raceIni = fs::path(home) / "Documents" / "Assetto Corsa" / "cfg" / "race.ini";
    }
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--root" && i + 1 < argc) opt.root = argv[++i];
        else if (a == "--race-ini" && i + 1 < argc) opt.raceIni = argv[++i];
        else if (a == "--top") opt.top = true;
        else if (a == "--screenshot" && i + 1 < argc) opt.screenshot = argv[++i];
        else if (a == "--frames" && i + 1 < argc) opt.frames = std::atoi(argv[++i]);
        else if (a == "--benchmark" && i + 1 < argc) opt.benchmark = argv[++i];
        else if (a == "--replay-frame" && i + 1 < argc) opt.replayFrame = std::atoi(argv[++i]);
        else if (a == "--onboard-ini" && i + 1 < argc) opt.onboardIni = argv[++i];
        else if (a == "--size" && i + 2 < argc) {
            opt.width = std::atoi(argv[++i]);
            opt.height = std::atoi(argv[++i]);
        } else {
            std::fprintf(stderr, "unknown argument: %s\n", a.c_str());
            return 2;
        }
    }

    // SteamInit's DLC registration, from the Steam client's manifest.
    const auto dlcKeys = vfs::installedDlcKeys(vfs::appManifestFor(opt.root));
    std::printf("DLC keys registered: %zu of %zu\n", dlcKeys.size(), vfs::dlcTable().size());

    std::string track, layout, car;
    std::optional<app::BenchmarkView> bench;
    if (!opt.benchmark.empty()) {
        std::string error;
        bench = app::loadBenchmarkView(opt.root, opt.benchmark, opt.onboardIni, dlcKeys, &error);
        if (!bench) {
            std::fprintf(stderr, "ERROR: %s\n", error.c_str());
            return 1;
        }
        track = bench->replay.track;
        layout = bench->replay.trackLayout;
    } else {
        const auto race = config::Ini::load(opt.raceIni.string());
        if (!race) {
            std::fprintf(stderr, "ERROR: cannot open %s\n", opt.raceIni.string().c_str());
            return 1;
        }
        track = race->getString("RACE", "TRACK");
        layout = race->getString("RACE", "CONFIG_TRACK");
        car = race->getString("RACE", "MODEL");
    }
    std::printf("SESSION: track '%s' layout '%s' car '%s'\n", track.c_str(), layout.c_str(), car.c_str());
    if (!layout.empty()) {
        std::fprintf(stderr, "ERROR: track layouts are not supported yet (which models ini a layout uses is not reversed)\n");
        return 1;
    }

    model::FlatGeometry geometry;
    model::FlattenStats stats;
    core::mat44f spawn;
    bool haveSpawn = false;

    // The track: every [MODEL_n] FILE of content/tracks/<track>/models.ini.
    const fs::path trackDir = opt.root / "content" / "tracks" / track;
    const auto models = config::Ini::load((trackDir / "models.ini").string());
    if (!models) {
        std::fprintf(stderr, "ERROR: no models.ini in %s\n", trackDir.string().c_str());
        return 1;
    }
    for (int n = 0; models->hasSection("MODEL_" + std::to_string(n)); ++n) {
        const std::string section = "MODEL_" + std::to_string(n);
        if (!isZero(models->getVector3(section, "POSITION")) || !isZero(models->getVector3(section, "ROTATION"))) {
            std::printf("WARNING: %s has a POSITION/ROTATION; how it is applied is not reversed — ignored\n", section.c_str());
        }
        const auto file = loadKn5(trackDir / models->getString(section, "FILE"), dlcKeys);
        if (!file) return 1;
        model::FlattenOptions trackOptions;
        trackOptions.skipAlphaBlended = bench.has_value();
        model::flattenKn5(*file, core::mat44f{}, geometry, stats, trackOptions);
        // AC_PIT_0 is where the debug view puts the car — the engine's spawn
        // rule is not reversed (log.txt even says "NO POSITION DATA FOUND").
        if (!haveSpawn) haveSpawn = model::findNodeWorld(*file, "AC_PIT_0", spawn);
    }

    const auto trackIndexCount = static_cast<Uint32>(geometry.indices.size());

    // The car: content/cars/<model>/<model>.kn5 — the path log.txt shows the
    // original loading first for the car.
    // With a replay: every model's LOD kn5s (CarLodManager::loadLod
    // 0x1400e4370 hangs one under CarAvatar::bodyTransform) in the car's own
    // frame, split into the parts drawn apart — the body, COCKPIT_HR,
    // COCKPIT_LR, STEER_HR, STEER_LR — and drawn per car under its body
    // matrix each frame. The wheels and suspensions stay where the kn5 puts
    // them (the replay's suspension/tyre transforms are not applied yet); the
    // driver (driver.kn5) is not drawn.
    static const char* const kParts[4] = {"COCKPIT_HR", "COCKPIT_LR", "STEER_HR", "STEER_LR"};
    struct LodGeometry {
        gfx::DrawItem parts[5]; // body, then kParts in order
        core::mat44f steerHR;   // STEER_HR's world in the car's frame
        bool hasSteerHR = false;
    };
    std::vector<std::vector<LodGeometry>> modelLods; // bench->models × LODs
    if (bench) {
        for (const auto& m : bench->models) {
            auto& lods = modelLods.emplace_back();
            for (const auto& lod : m.lods) {
                const auto file = loadKn5(opt.root / lod.kn5, dlcKeys);
                if (!file) return 1;
                LodGeometry g;
                for (int p = 0; p < 5; ++p) {
                    std::set<std::string> hidden;
                    for (int q = 0; q < 4; ++q) {
                        if (q + 1 != p) hidden.insert(kParts[q]);
                    }
                    const std::string part = p > 0 ? kParts[p - 1] : "";
                    model::FlattenOptions o;
                    o.hidden = &hidden;
                    o.skipAlphaBlended = true;
                    if (p > 0) o.only = &part;
                    const auto first = static_cast<Uint32>(geometry.indices.size());
                    model::flattenKn5(*file, core::mat44f{}, geometry, stats, o);
                    g.parts[p] = {first, static_cast<Uint32>(geometry.indices.size()) - first, {}};
                }
                g.hasSteerHR = model::findNodeWorld(*file, "STEER_HR", g.steerHR);
                lods.push_back(g);
            }
        }
    } else {
        const auto carFile = loadKn5(opt.root / "content" / "cars" / car / (car + ".kn5"), dlcKeys);
        if (!carFile) return 1;
        model::flattenKn5(*carFile, spawn, geometry, stats);
    }

    std::printf("debug view: %zu meshes drawn, %zu inactive, %zu invisible, %zu skinned skipped; %zu vertices, %zu triangles\n",
                stats.meshesDrawn, stats.meshesSkippedInactive, stats.meshesSkippedInvisible, stats.skinnedSkipped,
                geometry.vertices.size(), geometry.indices.size() / 3);
    if (!haveSpawn) std::printf("WARNING: no AC_PIT_0 node; the car is at the origin\n");

    std::string error;
    auto device = gfx::Device::create({"OpenAsetto — debug view", opt.width, opt.height, !bench, false}, &error);
    if (!device) {
        std::fprintf(stderr, "ERROR: %s\n", error.c_str());
        return 1;
    }
    std::printf("GPU: %s\n", std::string(device->driver()).c_str());
    gfx::DebugView view;
    if (!view.init(*device, geometry, &error)) {
        std::fprintf(stderr, "ERROR: %s\n", error.c_str());
        return 1;
    }

    // Camera: behind the car, along its +Z (the third row of its matrix).
    const core::vec3f carPos{spawn.M41, spawn.M42, spawn.M43};
    const core::vec3f carFwd{spawn.M31, spawn.M32, spawn.M33};
    core::vec3f eye{carPos.x - carFwd.x * 7.0f, carPos.y + 2.5f, carPos.z - carFwd.z * 7.0f};
    float yaw = std::atan2(carFwd.x, carFwd.z);
    float pitch = -0.15f;

    // Bounds for the top view.
    core::vec3f lo{1e30f, 1e30f, 1e30f}, hi{-1e30f, -1e30f, -1e30f};
    for (const auto& v : geometry.vertices) {
        lo = {std::fmin(lo.x, v.pos.x), std::fmin(lo.y, v.pos.y), std::fmin(lo.z, v.pos.z)};
        hi = {std::fmax(hi.x, v.pos.x), std::fmax(hi.y, v.pos.y), std::fmax(hi.z, v.pos.z)};
    }

    const bool interactive = opt.screenshot.empty();
    device->setRelativeMouse(interactive && !bench);
    // The replay's clock: from --replay-frame, advanced by wall time while
    // the window is open (a screenshot shows that frame at blend 0).
    app::ReplayClock clock;
    clock.currentFrame = opt.replayFrame;
    int recordedFrames = 0;
    if (bench) {
        // ReplayManager::recordedFrames: taken as the cars' common frame count.
        recordedFrames = static_cast<int>(bench->replay.cars[0].frames.size());
        for (const auto& c : bench->replay.cars) recordedFrames = std::min(recordedFrames, static_cast<int>(c.frames.size()));
        if (opt.replayFrame < 0 || opt.replayFrame >= recordedFrames) {
            std::fprintf(stderr, "ERROR: --replay-frame outside 0..%d\n", recordedFrames - 1);
            return 1;
        }
    }
    std::vector<gfx::DrawItem> items;
    auto last = std::chrono::steady_clock::now();
    for (int frameNo = 0; device->pumpEvents(); ++frameNo) {
        const auto now = std::chrono::steady_clock::now();
        const float dt = std::chrono::duration<float>(now - last).count();
        last = now;

        float mdx = 0, mdy = 0;
        device->takeMouseDelta(mdx, mdy);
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

        auto frame = device->beginFrame();
        if (!frame) continue;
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
            items.push_back({0, trackIndexCount, {}});
            for (std::size_t i = 0; i < pose.cars.size(); ++i) {
                const app::BenchmarkCarPose& cp = pose.cars[i];
                if (cp.lod < 0) continue;
                const LodGeometry& g = modelLods[bench->carModel[i]][static_cast<std::size_t>(cp.lod)];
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
        if (bench) view.draw(*device, *frame, viewProj, items);
        else view.draw(*device, *frame, viewProj);
        if (!interactive && frameNo + 1 >= opt.frames) {
            if (!device->submitAndSave(*frame, opt.screenshot.c_str(), &error)) {
                std::fprintf(stderr, "ERROR: %s\n", error.c_str());
                return 1;
            }
            std::printf("saved %s\n", opt.screenshot.c_str());
            break;
        }
        device->submit(*frame);
    }
    return 0;
}
