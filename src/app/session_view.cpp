#include "session_view.h"

#include "config/ini.h"
#include "core/file.h"
#include "model/kn5.h"
#include "vfs/car_data.h"

#include <cstdio>
#include <fstream>
#include <iterator>
#include <string_view>

namespace fs = std::filesystem;

namespace oac::app {
namespace {

void deactivateAcNodes(render::Node& n) {
    if (n.name.rfind("AC_", 0) == 0) n.isActive = false;
    for (auto& c : n.nodes) deactivateAcNodes(*c);
}

// A kn5 parsed, with its bytes (the scene's textures are read from them).
std::vector<std::uint8_t> lastBytes;

// `print`: KN5IO::load's two lines (LOADING MODEL, VERSION=) — off when
// the scene is built from it (buildKn5Scene prints them).
std::optional<model::Kn5File> loadKn5(const fs::path& root, const std::string& relative, const std::set<std::int32_t>& dlcKeys,
                                      bool print = true) {
    // KN5IO::load prints this line for every model (log.txt), with the path
    // relative to the install as the original opens it.
    if (print) std::printf("LOADING MODEL %s\n", relative.c_str());
    auto read = core::readFile(root / relative);
    if (!read) {
        std::printf("ERROR: cannot open %s\n", relative.c_str());
        return std::nullopt;
    }
    lastBytes = std::move(*read);
    auto result = model::parseKn5(lastBytes);
    if (!result.file) {
        std::printf("ERROR: %s: %s\n", relative.c_str(), result.error.c_str());
        return std::nullopt;
    }
    if (print) std::printf("VERSION=%d\n", result.file->version);
    // KN5IO::load returns no model for a non-zero key not registered by
    // SteamInit (KN5IO::addDLCKey); registered = installed per the manifest.
    if (result.file->dlcKey && *result.file->dlcKey != 0 && dlcKeys.count(*result.file->dlcKey) == 0) {
        std::printf("ERROR: %s needs DLC key %d, which is not registered (DLC not installed)\n", relative.c_str(),
                    *result.file->dlcKey);
        return std::nullopt;
    }
    return std::move(result.file);
}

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
    std::optional<TrackAvatar> ownTrack;
    TrackAvatar* track = r.trackAvatar;
    if (!track) track = &ownTrack.emplace(r.root, r.track, r.layout);
    // The track's models (TrackAvatar::init3D's rule: models.ini, or
    // models_<layout>.ini, or the lone <track>.kn5).
    const auto models = track->modelDefs();
    if (!models) return std::nullopt;
    // TrackAvatar::init3D (0x1401c8740): one KN5IO for every model; its
    // skin folders from system/cfg/track_skins.ini, [FOLDER_n] NAME for n =
    // 0.. while the section exists → content/tracks/<track>/skins/<NAME>
    // ("ADDED TRACK SKIN OVERRIDE: %S"); then Model::load per model into the
    // track's one Model.
    std::unique_ptr<render::Model> trackModel;
    std::unique_ptr<render::Node> carRootOwned; // car 0's CARNODE until the graph is built
    std::vector<std::string> trackFolders;
    if (r.graphics != nullptr) {
        trackModel = std::make_unique<render::Model>("TRACK");
        if (const auto skins = config::Ini::load((r.root / "system" / "cfg" / "track_skins.ini").string())) {
            for (int n = 0; skins->hasSection("FOLDER_" + std::to_string(n)); ++n) {
                const std::string name = skins->getString("FOLDER_" + std::to_string(n), "NAME");
                trackFolders.push_back("content/tracks/" + r.track + "/skins/" + name);
                std::printf("ADDED TRACK SKIN OVERRIDE: %s\n", name.c_str());
            }
        }
    }
    for (const physics::TrackModelDef& def : *models) {
        const std::string& kn5 = def.file;
        const auto file = loadKn5(r.root, kn5, r.dlcKeys, r.graphics == nullptr);
        if (!file) return std::nullopt;
        if (trackModel) {
            render::loadModel(*trackModel, *file, lastBytes, *r.graphics, kn5, trackFolders);
            // The model's last child takes POSITION / ROTATION (init3D reads
            // the children's back() whether or not this load added one).
            if (!trackModel->nodes.empty()) TrackAvatar::applyModelTransform(*trackModel->nodes.back(), def);
        }
        // The debug view's flat geometry only when there is no scene.
        if (!trackModel) {
            model::FlattenOptions trackOptions;
            trackOptions.skipAlphaBlended = r.bench != nullptr;
            model::flattenKn5(*file, core::mat44f{}, s.geometry, s.stats, trackOptions);
        }
        // AC_PIT_0 is where the debug view puts the car — the engine's spawn
        // rule is not reversed (log.txt even says "NO POSITION DATA FOUND").
        if (!s.haveSpawn) s.haveSpawn = model::findNodeWorld(*file, "AC_PIT_0", s.spawn);
    }
    s.trackIndexCount = static_cast<std::uint32_t>(s.geometry.indices.size());
    // TrackAvatar::initPhysics → processPhysicsNode (0x1401cc5e0), over the
    // track's model: every node whose name starts with "AC_" (find(L"AC_")
    // == 0) is made inactive — the spawn points' boxes, the time lines.
    if (trackModel) deactivateAcNodes(*trackModel);
    // TrackAvatar::initDynamicObjects after initPhysics: each drawn object's
    // kn5 (KN5IO::load, GraphicsManager::compile) a child of the model.
    if (trackModel) {
        track->loadDynamicObjects(*trackModel, [&](const std::string& kn5) -> std::unique_ptr<render::Node> {
            // A file that does not open (drift's models.ini names 11.kn5 and
            // 12.kn5, absent from the install): KN5IO::load (0x1402151a0)
            // reads its failed ifstream anyway — VERSION stays the initial 1,
            // loadMaterialsBinary reads 0 textures and 0 materials,
            // loadBinaryV1 makes one Node (type 0, empty name, no children)
            // under the "KN5: <file>" root, and that child is returned: an
            // empty node, moved by updateDynamicObjects, drawing nothing.
            std::error_code ec;
            if (!fs::is_regular_file(r.root / kn5, ec)) {
                std::printf("LOADING MODEL %s\nVERSION=1\nLoading 0 textures\n", kn5.c_str());
                return std::make_unique<render::Node>("");
            }
            const auto file = loadKn5(r.root, kn5, r.dlcKeys, false);
            if (!file) return nullptr;
            auto scene = render::buildKn5Scene(*file, lastBytes, *r.graphics, kn5);
            return std::move(scene.root);
        });
    }
    // The ctor's data/data.ini position and data/sections.ini.
    track->readTrackData();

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
        const std::string carKn5 = "content/cars/" + r.car + "/" + r.car + ".kn5";
        const auto carFile = loadKn5(r.root, carKn5, r.dlcKeys, r.graphics == nullptr);
        if (!carFile) return std::nullopt;
        if (r.graphics == nullptr) model::flattenKn5(*carFile, s.spawn, s.geometry, s.stats);
        if (r.graphics != nullptr) {
            // CarLodManager::loadLod (0x1400e4370): a KN5IO with the skin
            // folder content/cars/<car>/skins/<CarAvatar::getCurrentSkin>.
            // The skin: [CAR_0] SKIN when its folder exists; else the
            // original picks one at random ("Skin %S not available,
            // selecting random skin", RaceManager::initOffline) — the choice
            // (isSkinAvailable, getModelSkins, ksRand) is not ported, so no
            // skin folder.
            std::vector<std::string> carFolders;
            const std::string skinDir = "content/cars/" + r.car + "/skins/" + r.skin;
            std::error_code ec;
            if (!r.skin.empty() && fs::is_directory(r.root / skinDir, ec)) {
                carFolders.push_back(skinDir);
            } else {
                std::printf("Skin %s not available, selecting random skin\n", r.skin.c_str());
                std::printf("WARNING: the random skin choice is not ported; the car keeps its kn5 textures\n");
            }
            render::Kn5Scene carScene = render::buildKn5Scene(*carFile, lastBytes, *r.graphics, carKn5, carFolders);
            // CarAvatar's nodes (the ctor 0x1400cddc0: "CARNODE" (a
            // NodeBoundingSphere, identity), "BODYTR" its child — the body
            // matrix each frame; init3D's "STEER_TRANSFORM" (0x1400d3b90..:
            // a Node added to BODYTR before BODYTR goes under CARNODE), then
            // CarLodManager's LOD models under BODYTR, BODYTR still the
            // identity (the getWorldMatrix of STEER_HR is the car's own).
            // Until the physics' first frame the body sits at AC_PIT_0. The
            // wheels are SuspensionAvatar's, under CARNODE (suspension_avatar.h).
            auto carRoot = std::make_unique<render::Node>("CARNODE");
            auto body = std::make_unique<render::Node>("BODYTR");
            const auto carData = vfs::CarData::open(r.root / "content" / "cars" / r.car, r.dlcKeys);
            auto carIni = [&](const char* name) -> std::optional<config::Ini> {
                if (const auto b = carData.read(name)) return config::Ini::parse(std::string(b->begin(), b->end()), name);
                return std::nullopt;
            };
            // CarAvatar::initDriver (0x1400d7380), in init3D before
            // STEER_TRANSFORM: when data/driver3d.ini exists (Path::
            // fileExists — data.acd's copy read here), DriverModel(isHR
            // true) then (false), each root under BODYTR.
            {
                const auto driver3d = carIni("driver3d.ini");
                const auto drivetrain = carIni("drivetrain.ini");
                const auto acIni = config::Ini::load((r.root / "system" / "cfg" / "assetto_corsa.ini").string());
                DriverModelFiles df;
                df.root = r.root;
                df.unixName = r.car;
                df.driver3d = driver3d ? &*driver3d : nullptr;
                df.drivetrain = drivetrain ? &*drivetrain : nullptr;
                df.acIni = acIni ? &*acIni : nullptr;
                df.documents = r.documents;
                df.skin = r.skin;
                df.car0 = true;
                for (const bool hr : {true, false}) {
                    if (!driver3d) break;
                    const auto path = DriverModel::modelPath(df, hr);
                    if (!path) {
                        std::printf("WARNING: no driver_base_pos.knh: the older driver system is not ported\n");
                        break;
                    }
                    std::printf("USING DEFAULT DRIVER SYSTEM\n");
                    const auto f = loadKn5(r.root, *path, r.dlcKeys, false);
                    if (!f) break;
                    render::Kn5Scene ds = render::buildKn5Scene(*f, lastBytes, *r.graphics, *path, driverSkinFolders(df));
                    if (!ds.root) break;
                    (hr ? s.driverHR : s.driverLR) = std::make_unique<DriverModel>(df, hr, std::move(ds.root), *body);
                }
            }
            auto steer = std::make_unique<render::Node>("STEER_TRANSFORM");
            s.steerTransform = steer.get();
            body->addChild(std::move(steer));
            // CarLodManager (0x1400e2f80) on data/lods.ini; LOD 0 is the
            // model loaded above (lods.ini's FILE for LOD_0 is the car's
            // kn5 in the install — its FILE is used for the others).
            const auto lodsIni = carIni("lods.ini");
            s.carLods = std::make_unique<CarLodManager>(lodsIni ? &*lodsIni : nullptr);
            if (s.carLods->lods.empty()) {
                // No lods.ini: one LOD, the car's kn5, always shown.
                CarLodDef d;
                d.filename = r.car + ".kn5";
                s.carLods->lods.push_back(d);
            }
            for (CarLodDef& def : s.carLods->lods) {
                std::unique_ptr<render::Node> model;
                const std::string path = "content/cars/" + r.car + "/" + def.filename;
                if (path == carKn5 && carScene.root) {
                    model = std::move(carScene.root);
                } else {
                    const auto f = loadKn5(r.root, path, r.dlcKeys, false);
                    if (!f) return std::nullopt;
                    render::Kn5Scene lod = render::buildKn5Scene(*f, lastBytes, *r.graphics, path, carFolders);
                    model = std::move(lod.root);
                }
                if (model) s.carLods->loadLod(def, std::move(model), *body, *s.steerTransform, s.orgSteerMatrix, path);
            }
            body->matrix = s.spawn;
            s.carNode = body.get();
            carRoot->addChild(std::move(body));
            s.carRootNode = carRoot.get();
            carRootOwned = std::move(carRoot);
        }
    }
    if (trackModel) {
        // Sim::initSceneGraph (0x140199d70): ROOT → BLURRED (TRACK,
        // SKIDMARKS, CAR_SHADOWS — a NodeEvent) and UNBLURRED
        // (BEFORE_CARS_NODE — a NodeEvent, CARS — a CarNodeSorter here a
        // plain Node, PARTICLES_NODE, RENDER FINISHED — a NodeEvent), each
        // added in that order. Every mesh draws during the traversal
        // (Mesh::render), so this order is the draw order. The track's Model
        // goes under TRACK (TrackAvatar), the car's CARNODE under CARS.
        auto root = std::make_unique<render::Node>("ROOT");
        auto blurred = std::make_unique<render::Node>("BLURRED");
        auto unblurred = std::make_unique<render::Node>("UNBLURRED");
        auto trackNode = std::make_unique<render::Node>("TRACK");
        auto skid = std::make_unique<render::Node>("SKIDMARKS");
        auto shadows = std::make_unique<render::NodeEvent>("CAR_SHADOWS");
        auto cars = std::make_unique<render::Node>("CARS");
        auto beforeCars = std::make_unique<render::NodeEvent>("BEFORE_CARS_NODE");
        auto particles = std::make_unique<render::Node>("PARTICLES_NODE");
        auto finished = std::make_unique<render::NodeEvent>("RENDER FINISHED");
        s.blurredNode = blurred.get();
        s.trackNode = trackNode.get();
        s.carFakeShadowsNode = shadows.get();
        s.carsNode = cars.get();
        s.beforeCarsNode = beforeCars.get();
        s.particlesNode = particles.get();
        trackNode->addChild(std::move(trackModel));
        if (carRootOwned) cars->addChild(std::move(carRootOwned));
        blurred->addChild(std::move(trackNode));
        blurred->addChild(std::move(skid));
        blurred->addChild(std::move(shadows));
        unblurred->addChild(std::move(beforeCars));
        unblurred->addChild(std::move(cars));
        unblurred->addChild(std::move(particles));
        unblurred->addChild(std::move(finished));
        root->addChild(std::move(blurred));
        root->addChild(std::move(unblurred));
        s.scene = std::move(root);
        if (!s.haveSpawn) std::printf("WARNING: no AC_PIT_0 node; the car is at the origin\n");
        return s;
    }

    std::printf("debug view: %zu meshes drawn, %zu inactive, %zu invisible, %zu skinned skipped; %zu vertices, %zu triangles\n",
                s.stats.meshesDrawn, s.stats.meshesSkippedInactive, s.stats.meshesSkippedInvisible, s.stats.skinnedSkipped,
                s.geometry.vertices.size(), s.geometry.indices.size() / 3);
    if (!s.haveSpawn) std::printf("WARNING: no AC_PIT_0 node; the car is at the origin\n");
    return s;
}

} // namespace oac::app
