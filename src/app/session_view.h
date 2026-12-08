#pragma once

// What `new Sim` loads that ours can draw today: the track's kn5 files and
// the cars' kn5 files, flattened for the debug geometry view (not the
// original's renderer; no physics yet). It runs inside SplashScreen's
// postRender, as Sim::Sim does (docs/functions/acs.md), and reports the
// splash messages the original sets on the way: TrackAvatar's `loading
// track <track>` and CarAvatar::initCommon's `Loading Car <n>: <name>`.

#include "benchmark.h"
#include "car_lod_manager.h"
#include "car_node_sorter.h"
#include "driver_model.h"
#include "gfx/debug_view.h"
#include "model/kn5_flatten.h"
#include "render/scene_kn5.h"
#include "track_avatar.h"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace oac::app {

// One LOD of a replay car, split into the parts drawn apart.
struct LodGeometry {
    gfx::DrawItem parts[5]; // body, COCKPIT_HR, COCKPIT_LR, STEER_HR, STEER_LR
    core::mat44f steerHR;   // STEER_HR's world in the car's frame
    bool hasSteerHR = false;
};

struct SessionView {
    // KunosSim's scene (render/scene_kn5.h), when the request has a
    // GraphicsManager: the track's Model (TrackAvatar::init3D) and the car
    // (CarLodManager::loadLod's LOD A) under a node at the spawn (the debug
    // placement: the physics' isn't wired to the renderer yet).
    std::unique_ptr<render::Node> scene;   // Sim::rootNode ("ROOT")
    render::Node* blurredNode = nullptr;   // Sim::blurredNode ("BLURRED")
    render::Node* trackNode = nullptr;     // Sim::trackNode ("TRACK"): the track's Model, the ideal line, the pit indicator
    render::NodeEvent* carFakeShadowsNode = nullptr; // Sim::carFakeShadowsNode ("CAR_SHADOWS")
    CarNodeSorter* carsNode = nullptr;     // Sim::carsNode ("CARS")
    render::NodeEvent* beforeCarsNode = nullptr; // Sim::beforeCarsNode ("BEFORE_CARS_NODE")
    render::Node* particlesNode = nullptr;       // Sim::particlesNode ("PARTICLES_NODE")
    render::Node* carNode = nullptr; // CarAvatar's body node in `scene` (BODYTR; its matrix: the body matrix)
    render::Node* carRootNode = nullptr; // CarAvatar::carNode ("CARNODE", identity): BODYTR's parent
    render::Node* steerTransform = nullptr; // CarAvatar::steerTransformHR ("STEER_TRANSFORM", under BODYTR)
    core::mat44f orgSteerMatrix;           // CarAvatar::orgSteerMatrix (STEER_HR's world matrix at load)
    std::unique_ptr<CarLodManager> carLods; // CarAvatar's CarLodManager
    std::unique_ptr<DriverModel> driverHR, driverLR; // CarAvatar::driverModel_HR / _LR
    model::FlatGeometry geometry;
    model::FlattenStats stats;
    std::uint32_t trackIndexCount = 0;
    core::mat44f spawn;
    bool haveSpawn = false;
    std::vector<std::vector<LodGeometry>> modelLods; // bench->models × LODs
};

struct SessionRequest {
    std::filesystem::path root;
    std::string track, layout, car;            // car: the offline session's [RACE] MODEL
    std::string skin;                          // [CAR_0] SKIN
    std::filesystem::path documents;           // Documents/Assetto Corsa (the driver's skin)
    render::GraphicsManager* graphics = nullptr; // set: build KunosSim's scene too
    const BenchmarkView* bench = nullptr;      // set: the replay's cars instead of `car`
    std::set<std::int32_t> dlcKeys;
    std::function<void(const std::string&)> splashMessage;
    // The session's TrackAvatar (its models' rule, its dynamic objects);
    // null: one is made here for the track and layout.
    TrackAvatar* trackAvatar = nullptr;
    // The car's CarAvatar, registered with CARS (CarNodeSorter::addCar).
    const CarAvatar* carAvatar = nullptr;
};

// nullopt after printing the error (the original would stop at a critical error).
std::optional<SessionView> loadSessionView(const SessionRequest& request);

// CarAvatar's guiName (CarAvatar::initCommon 0x1400d56e0): the folder name,
// replaced by data/car.ini [INFO] SCREEN_NAME when [INFO] exists.
std::string carGuiName(const std::filesystem::path& root, const std::string& car);

} // namespace oac::app
