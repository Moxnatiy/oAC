#include "physics/session.h"

#include "core/file.h"
#include "core/transform.h"
#include "vfs/dlc.h"

#include <cstdio>

namespace oac::physics {

namespace fs = std::filesystem;

namespace {

std::optional<config::Ini> carIni(const vfs::CarData& d, const char* name) {
    const auto b = d.read(name);
    if (!b) return std::nullopt;
    return config::Ini::parse(std::string(b->begin(), b->end()), name);
}

} // namespace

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
    const auto bounds = config::Ini::load((trackDir / "data" / "starting_bounds.ini").string());
    initStartingBounds(engine.trackAI, bounds ? &*bounds : nullptr);
}

std::unique_ptr<TrackPhysics> loadTrackPhysics(PhysicsCore& core, const fs::path& root, const std::string& track,
                                               std::string* error) {
    const fs::path trackDir = root / "content" / "tracks" / track;
    const auto systemSurfaces = config::Ini::load((root / "system" / "data" / "surfaces.ini").string());
    const auto surfaces = config::Ini::load((trackDir / "data" / "surfaces.ini").string());
    const auto models = config::Ini::load((trackDir / "models.ini").string());
    if (!systemSurfaces || !surfaces || !models) {
        if (error) *error = "no system surfaces.ini, or no surfaces.ini / models.ini in " + trackDir.string();
        return nullptr;
    }
    auto t = std::make_unique<TrackPhysics>(core, *systemSurfaces, *surfaces);
    for (int n = 0; models->hasSection("MODEL_" + std::to_string(n)); ++n) {
        auto file = loadKn5File(trackDir / models->getString("MODEL_" + std::to_string(n), "FILE"));
        if (!file) {
            if (error) *error = "cannot read a kn5 of " + trackDir.string();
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
    auto f = std::make_unique<CarFilesOwned>(vfs::CarData::open(root / "content" / "cars" / car, keys));
    f->car = carIni(f->data, "car.ini");
    f->suspensions = carIni(f->data, "suspensions.ini");
    f->tyres = carIni(f->data, "tyres.ini");
    f->drivetrain = carIni(f->data, "drivetrain.ini");
    f->brakes = carIni(f->data, "brakes.ini");
    f->engine = carIni(f->data, "engine.ini");
    f->setup = carIni(f->data, "setup.ini");
    f->aero = carIni(f->data, "aero.ini");
    f->electronics = carIni(f->data, "electronics.ini");
    f->colliders = carIni(f->data, "colliders.ini");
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

void loadColliderMesh(Car& c, const fs::path& root, const std::string& carName, const config::Ini& ci) {
    if (const auto col = loadKn5File(root / "content" / "cars" / carName / "collider.kn5");
        col && !col->root.children.empty() && !col->root.children[0].children.empty()) {
        std::printf("LOADING COLLIDER MESH FILE: content/cars/%s/collider.kn5\n", carName.c_str());
        const core::mat44f m = core::makeBodyMatrix(
            core::mat44f{}, ci.getVector3("BASIC", "GRAPHICS_OFFSET").value_or(core::vec3f{}),
            // degrees · 0.017453f (CarAvatar::initCommon 0x1400d5c5e; 0x1414196dc).
            ci.getFloat("BASIC", "GRAPHICS_PITCH_ROTATION").value_or(0.0f) * 0.017453f);
        c.initColliderMesh(col->root.children[0].children[0], m);
    }
}

void goToSpawnPosition(Car& c, const std::string& set, const core::mat44f& s, float shift) {
    std::printf("goToSpawnPosition %s\n", set.c_str());
    c.forceRotation({-s.M31, -s.M32, -s.M33});
    c.forcePosition({s.M41 + shift, s.M42, s.M43 + shift}, true);
}

} // namespace oac::physics
