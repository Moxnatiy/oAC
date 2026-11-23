#pragma once

// The physics of a session as the original builds it — the track's
// surfaces, car 0 from its data, its collider mesh — in pieces the callers
// (tools/rest_probe, the app) put together in the original's order
// (docs/functions/acs.md "The session's entry", docs/functions/
// ksPhysicsAC.md "Who calls it"). Each piece is what rest_probe did inline
// before (moved, not rewritten); the spawn sequence and the stepping stay
// the callers'.

#include "config/ini.h"
#include "model/kn5.h"
#include "physics/car.h"
#include "physics/core.h"
#include "physics/engine.h"
#include "physics/track_surfaces.h"
#include "vfs/car_data.h"

#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace oac::physics {

// A kn5 read whole and parsed; empty when it cannot be.
std::optional<model::Kn5File> loadKn5File(const std::filesystem::path& path);

// The track's physics: system/data/surfaces.ini and the track's
// data/surfaces.ini, then every kn5 of models.ini into TrackSurfaces
// (prints "track: %zu physics meshes (%zu without a surface)").
struct TrackPhysics {
    TrackSurfaces surfaces;
    std::vector<model::Kn5File> models;
    TrackPhysics(PhysicsCore& core, const config::Ini& systemSurfaces, const config::Ini& trackSurfaces)
        : surfaces(core, systemSurfaces, trackSurfaces) {}
    std::vector<const model::Kn5File*> modelPointers() const;
    // TrackAvatar::initRespawnPositionSet (track_surfaces.h).
    std::vector<core::mat44f> spawnSet(const std::string& name) const;
};
std::unique_ptr<TrackPhysics> loadTrackPhysics(PhysicsCore& core, const std::filesystem::path& root, const std::string& track,
                                               std::string* error);

// Track::initAISpline (0x1402782a0) as far as the physics reads it:
// AISplineRecorder::load's best-lap spline (`<trackDir>/ai/fast_lane.ai`,
// "LOOKING FOR: %S", "LOADING SPLINE: %S"; a version below 7 is saved back
// as 7 by the original — not done here) into engine.trackAI, then
// initStartingBounds over `<trackDir>/data/starting_bounds.ini`.
void initTrackAI(PhysicsEngine& engine, const std::filesystem::path& trackDir);

// The car's files: data.acd (or data/) read with the engine's readers.
struct CarFilesOwned {
    explicit CarFilesOwned(vfs::CarData d) : data(std::move(d)) {}
    vfs::CarData data;
    std::optional<config::Ini> car, suspensions, tyres, drivetrain, brakes, engine, setup, aero, electronics, colliders;
    CurveReader curves;
    // CarFiles over these (setup/aero/electronics/colliders null when absent).
    CarFiles files(core::CrtRandom* mainRandom, const std::string& unixName) const;
};
std::unique_ptr<CarFilesOwned> loadCarFiles(const std::filesystem::path& root, const std::string& car, std::string* error);

// CarAvatar::initPhysics: content/cars/<car>/collider.kn5 when it exists
// ("LOADING COLLIDER MESH FILE: %S"), its root->children[0]->children[0]
// and makeBodyMatrix(identity, GRAPHICS_OFFSET, GRAPHICS_PITCH_ROTATION ·
// 0.017453) → Car::initColliderMesh.
void loadColliderMesh(Car& car, const std::filesystem::path& root, const std::string& carName, const config::Ini& carIni);

// goToSpawnPosition(set) as CarAvatar::forcePosition's physics-thread
// lambda does it: prints "goToSpawnPosition %s", forceRotation(−row 3 of
// the spawn), forcePosition(its translation, invalidating the lap).
// `shift` moves x and z (rest_probe's --shift test; 0 otherwise).
void goToSpawnPosition(Car& car, const std::string& set, const core::mat44f& spawn, float shift = 0.0f);

} // namespace oac::physics
