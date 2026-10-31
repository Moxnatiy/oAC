#include "session_view.h"

#include "config/ini.h"
#include "model/kn5.h"
#include "vfs/car_data.h"

#include <cstdio>
#include <fstream>
#include <iterator>
#include <string_view>

namespace fs = std::filesystem;

namespace oac::app {
namespace {

std::optional<model::Kn5File> loadKn5(const fs::path& root, const std::string& relative, const std::set<std::int32_t>& dlcKeys) {
    // KN5IO::load prints this line for every model (log.txt), with the path
    // relative to the install as the original opens it.
    std::printf("LOADING MODEL %s\n", relative.c_str());
    std::ifstream in(root / relative, std::ios::binary);
    if (!in) {
        std::printf("ERROR: cannot open %s\n", relative.c_str());
        return std::nullopt;
    }
    const std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(in), {}};
    auto result = model::parseKn5(bytes);
    if (!result.file) {
        std::printf("ERROR: %s: %s\n", relative.c_str(), result.error.c_str());
        return std::nullopt;
    }
    std::printf("VERSION=%d\n", result.file->version);
    // KN5IO::load returns no model for a non-zero key not registered by
    // SteamInit (KN5IO::addDLCKey); registered = installed per the manifest.
    if (result.file->dlcKey && *result.file->dlcKey != 0 && dlcKeys.count(*result.file->dlcKey) == 0) {
        std::printf("ERROR: %s needs DLC key %d, which is not registered (DLC not installed)\n", relative.c_str(),
                    *result.file->dlcKey);
        return std::nullopt;
    }
    return std::move(result.file);
}

bool isZero(const std::optional<core::vec3f>& v) { return !v || (v->x == 0 && v->y == 0 && v->z == 0); }

} // namespace

std::string carGuiName(const fs::path& root, const std::string& car, const std::set<std::int32_t>& dlcKeys) {
    const auto data = vfs::CarData::open(root / "content" / "cars" / car, dlcKeys);
    const auto bytes = data.read("car.ini");
    if (!bytes) return car;
    const auto ini = config::Ini::parse(std::string_view(reinterpret_cast<const char*>(bytes->data()), bytes->size()), "car.ini");
    return ini.hasSection("INFO") ? ini.getString("INFO", "SCREEN_NAME") : car;
}

std::optional<SessionView> loadSessionView(const SessionRequest& r) {
    SessionView s;
    const auto message = [&](const std::string& m) {
        if (r.splashMessage) r.splashMessage(m);
    };

    // TrackAvatar::TrackAvatar (0x1401c5513 / 0x1401c5596).
    message(r.layout.empty() ? "loading track " + r.track : "loading track " + r.track + " [" + r.layout + "]");
    if (!r.layout.empty()) {
        std::printf("ERROR: track layouts are not supported yet (which models ini a layout uses is not reversed)\n");
        return std::nullopt;
    }
    // The track: every [MODEL_n] FILE of content/tracks/<track>/models.ini.
    const std::string trackDir = "content/tracks/" + r.track + "/";
    const auto models = config::Ini::load((r.root / trackDir / "models.ini").string());
    if (!models) {
        std::printf("ERROR: no models.ini in %s\n", trackDir.c_str());
        return std::nullopt;
    }
    for (int n = 0; models->hasSection("MODEL_" + std::to_string(n)); ++n) {
        const std::string section = "MODEL_" + std::to_string(n);
        if (!isZero(models->getVector3(section, "POSITION")) || !isZero(models->getVector3(section, "ROTATION"))) {
            std::printf("WARNING: %s has a POSITION/ROTATION; how it is applied is not reversed — ignored\n", section.c_str());
        }
        const auto file = loadKn5(r.root, trackDir + models->getString(section, "FILE"), r.dlcKeys);
        if (!file) return std::nullopt;
        model::FlattenOptions trackOptions;
        trackOptions.skipAlphaBlended = r.bench != nullptr;
        model::flattenKn5(*file, core::mat44f{}, s.geometry, s.stats, trackOptions);
        // AC_PIT_0 is where the debug view puts the car — the engine's spawn
        // rule is not reversed (log.txt even says "NO POSITION DATA FOUND").
        if (!s.haveSpawn) s.haveSpawn = model::findNodeWorld(*file, "AC_PIT_0", s.spawn);
    }
    s.trackIndexCount = static_cast<std::uint32_t>(s.geometry.indices.size());

    // The cars. CarAvatar::initCommon's message per car, guid + 1 in load order.
    // With a replay: every model's LOD kn5s (CarLodManager::loadLod
    // 0x1400e4370 hangs one under CarAvatar::bodyTransform) in the car's own
    // frame, split into the parts drawn apart — the body, COCKPIT_HR,
    // COCKPIT_LR, STEER_HR, STEER_LR — and drawn per car under its body
    // matrix each frame. The wheels and suspensions stay where the kn5 puts
    // them (the replay's suspension/tyre transforms are not applied yet); the
    // driver (driver.kn5) is not drawn.
    static const char* const kParts[4] = {"COCKPIT_HR", "COCKPIT_LR", "STEER_HR", "STEER_LR"};
    if (r.bench) {
        s.modelLods.resize(r.bench->models.size());
        std::vector<bool> loaded(r.bench->models.size(), false);
        for (std::size_t c = 0; c < r.bench->carModel.size(); ++c) {
            const std::size_t mi = r.bench->carModel[c];
            const BenchmarkModel& m = r.bench->models[mi];
            message("Loading Car " + std::to_string(c + 1) + ": " + carGuiName(r.root, m.name, r.dlcKeys));
            if (loaded[mi]) continue;
            loaded[mi] = true;
            auto& lods = s.modelLods[mi];
            for (const auto& lod : m.lods) {
                const auto file = loadKn5(r.root, lod.kn5, r.dlcKeys);
                if (!file) return std::nullopt;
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
                    const auto first = static_cast<std::uint32_t>(s.geometry.indices.size());
                    model::flattenKn5(*file, core::mat44f{}, s.geometry, s.stats, o);
                    g.parts[p] = {first, static_cast<std::uint32_t>(s.geometry.indices.size()) - first, {}};
                }
                g.hasSteerHR = model::findNodeWorld(*file, "STEER_HR", g.steerHR);
                lods.push_back(g);
            }
        }
    } else {
        message("Loading Car 1: " + carGuiName(r.root, r.car, r.dlcKeys));
        // content/cars/<model>/<model>.kn5 — the path log.txt shows the
        // original loading first for the car.
        const auto carFile = loadKn5(r.root, "content/cars/" + r.car + "/" + r.car + ".kn5", r.dlcKeys);
        if (!carFile) return std::nullopt;
        model::flattenKn5(*carFile, s.spawn, s.geometry, s.stats);
    }

    std::printf("debug view: %zu meshes drawn, %zu inactive, %zu invisible, %zu skinned skipped; %zu vertices, %zu triangles\n",
                s.stats.meshesDrawn, s.stats.meshesSkippedInactive, s.stats.meshesSkippedInvisible, s.stats.skinnedSkipped,
                s.geometry.vertices.size(), s.geometry.indices.size() / 3);
    if (!s.haveSpawn) std::printf("WARNING: no AC_PIT_0 node; the car is at the origin\n");
    return s;
}

} // namespace oac::app
