#include "physics/session.h"

#include "core/file.h"
#include "core/transform.h"
#include "kscommon/folder_encrypter.h"
#include "vfs/dlc.h"

#include <cstdio>

namespace oac::physics {

namespace fs = std::filesystem;

std::optional<ks::INIReader> carDataIni(const fs::path& carDir, const std::string& name) {
    return ks::INIReader::open((carDir / "data" / name).string());
}

std::optional<model::Kn5File> loadKn5File(const fs::path& p) {
    const auto bytes = core::readFile(p);
    if (!bytes) return std::nullopt;
    auto r = model::parseKn5(*bytes);
    return std::move(r.file);
}

std::vector<const model::Kn5File*> TrackPhysics::modelPointers() const {
    std::vector<const model::Kn5File*> out;
    for (const auto& m : models) out.push_back(&m);
    return out;
}

std::vector<core::mat44f> TrackPhysics::spawnSet(const std::string& name) const {
    return spawnPositionSet(surfaces, modelPointers(), name);
}

void initTrackAI(PhysicsEngine& engine, const fs::path& trackDir) {
    const fs::path fast = trackDir / "ai" / "fast_lane.ai";
    std::printf("LOOKING FOR: %s\n", fast.string().c_str());
    std::error_code ec;
    if (fs::is_regular_file(fast, ec)) {
        std::printf("LOADING SPLINE: %s\n", fast.string().c_str());
        engine.trackAI.bestLapSpline.loadFast(fast, fast.string());
    }
    const ks::INIReader bounds((trackDir / "data" / "starting_bounds.ini").string());
    initStartingBounds(engine.trackAI, bounds.ready ? &bounds : nullptr);
}

std::string trackDataFolder(const std::string& track, const std::string& config) {
    return config.empty() ? "content/tracks/" + track : "content/tracks/" + track + "/" + config;
}

std::string trackModelsIni(const std::string& track, const std::string& config) {
    return config.empty() ? "content/tracks/" + track + "/models.ini" : "content/tracks/" + track + "/models_" + config + ".ini";
}

std::optional<std::vector<TrackModelDef>> trackModelDefs(const fs::path& root, const std::string& track,
                                                         const std::string& config) {
    std::vector<TrackModelDef> defs;
    const std::string iniPath = trackModelsIni(track, config);
    const ks::INIReader models((root / iniPath).string());
    if (!models.ready) {
        if (!config.empty()) {
            std::printf("Kunos Simulazioni: CRITICAL ERROR\nERROR, models_[config].ini file is required and not found in:%s\n",
                        iniPath.c_str());
            return std::nullopt;
        }
        defs.push_back({"content/tracks/" + track + "/" + track + ".kn5", {}, {}});
        return defs;
    }
    for (int n = 0; models.hasSection("MODEL_" + std::to_string(n)); ++n) {
        const std::string s = "MODEL_" + std::to_string(n);
        TrackModelDef d;
        d.file = "content/tracks/" + track + "/" + models.getString(s, "FILE");
        d.position = models.getFloat3(s, "POSITION");
        d.rotationDeg = models.getFloat3(s, "ROTATION");
        defs.push_back(std::move(d));
    }
    return defs;
}

std::unique_ptr<TrackPhysics> loadTrackPhysics(PhysicsCore& core, const fs::path& root, const std::string& track,
                                               std::string* error, const std::string& config) {
    std::printf("Creating physics track: %s [%s]\n", track.c_str(), config.c_str());
    const fs::path dataFolder = root / trackDataFolder(track, config);
    const ks::INIReader systemSurfaces((root / "system" / "data" / "surfaces.ini").string());
    const ks::INIReader surfaces((dataFolder / "data" / "surfaces.ini").string());
    const auto models = trackModelDefs(root, track, config);
    if (!systemSurfaces.ready || !surfaces.ready || !models) {
        if (error) *error = "no system surfaces.ini, or no surfaces.ini / models ini for " + dataFolder.string();
        return nullptr;
    }
    auto t = std::make_unique<TrackPhysics>(core, systemSurfaces, surfaces);
    for (const TrackModelDef& d : *models) {
        // TrackAvatar::initPhysics → processPhysicsNode over the model:
        // the meshes' vertices as stored — the models.ini POSITION /
        // ROTATION on the model's node are not seen by the physics.
        auto file = loadKn5File(root / d.file);
        if (!file) {
            if (error) *error = "cannot read " + d.file;
            return nullptr;
        }
        t->surfaces.addModel(*file);
        t->models.push_back(std::move(*file));
    }
    std::printf("track: %zu physics meshes (%zu without a surface)\n", t->surfaces.meshCount(), t->surfaces.unmatched());
    return t;
}

CarFiles CarFilesOwned::files(core::CrtRandom* mainRandom, const std::string& unixName) const {
    return {&*car,
            &*suspensions,
            &*tyres,
            &*drivetrain,
            &*brakes,
            setup ? &*setup : nullptr,
            &*engine,
            curves,
            aero ? &*aero : nullptr,
            electronics ? &*electronics : nullptr,
            colliders ? &*colliders : nullptr,
            mainRandom,
            nullptr,
            unixName};
}

std::unique_ptr<CarFilesOwned> loadCarFiles(const fs::path& root, const std::string& car, std::string* error) {
    const auto keys = vfs::installedDlcKeys(vfs::appManifestFor(root));
    // SteamInit (0x1401a7950) pushes the installed DLCs' keys into
    // FolderEncrypter::keys; ours fills them where it reads the manifest.
    ks::FolderEncrypter::keys.assign(keys.begin(), keys.end());
    const fs::path carDir = root / "content" / "cars" / car;
    auto f = std::make_unique<CarFilesOwned>(vfs::CarData::open(carDir, keys));
    f->car = carDataIni(carDir, "car.ini");
    f->suspensions = carDataIni(carDir, "suspensions.ini");
    f->tyres = carDataIni(carDir, "tyres.ini");
    f->drivetrain = carDataIni(carDir, "drivetrain.ini");
    f->brakes = carDataIni(carDir, "brakes.ini");
    f->engine = carDataIni(carDir, "engine.ini");
    f->setup = carDataIni(carDir, "setup.ini");
    f->aero = carDataIni(carDir, "aero.ini");
    f->electronics = carDataIni(carDir, "electronics.ini");
    f->colliders = carDataIni(carDir, "colliders.ini");
    if (!f->car || !f->suspensions || !f->tyres || !f->drivetrain || !f->brakes || !f->engine) {
        if (error) *error = "car data missing";
        return nullptr;
    }
    // A .lut of the car: Curve::loadEncrypted's text from data.acd, or a plain file.
    const vfs::CarData* data = &f->data;
    f->curves = [data](const std::string& name) -> std::optional<config::Curve> {
        const auto b = data->read(name);
        if (!b) return std::nullopt;
        const std::string text(b->begin(), b->end());
        return data->fromArchive() ? config::Curve::parseDecrypted(text) : config::Curve::parseFile(text);
    };
    return f;
}

void loadColliderMesh(Car& c, const fs::path& root, const std::string& carName, const ks::INIReader& ci) {
    if (const auto col = loadKn5File(root / "content" / "cars" / carName / "collider.kn5");
        col && !col->root.children.empty() && !col->root.children[0].children.empty()) {
        std::printf("LOADING COLLIDER MESH FILE: content/cars/%s/collider.kn5\n", carName.c_str());
        const core::mat44f m = core::makeBodyMatrix(
            core::mat44f{}, ci.getFloat3("BASIC", "GRAPHICS_OFFSET"),
            // degrees · 0.017453f (CarAvatar::initCommon 0x1400d5c5e; 0x1414196dc).
            ci.getFloat("BASIC", "GRAPHICS_PITCH_ROTATION") * 0.017453f);
        c.initColliderMesh(col->root.children[0].children[0], m);
    }
}

void forceSpawnPosition(Car& c, const core::mat44f& s, float shift) {
    // CarAvatar::forcePosition's lambda 08739c0c (0x1400d0440):
    // forceRotation(−row 3), forcePosition(row 4, true); then
    // setDamageLevel(0) (0x140275b20) and resetSuspensionDamageLevel
    // (0x140275970).
    c.forceRotation({-s.M31, -s.M32, -s.M33});
    c.forcePosition({s.M41 + shift, s.M42, s.M43 + shift}, true);
    c.setDamageLevel(0.0f);
    c.resetSuspensionDamageLevel();
}

void goToSpawnPosition(Car& c, const std::string& set, const core::mat44f& s, float shift) {
    std::printf("goToSpawnPosition %s\n", set.c_str());
    forceSpawnPosition(c, s, shift);
}

} // namespace oac::physics
