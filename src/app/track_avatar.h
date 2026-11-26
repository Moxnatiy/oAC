#pragma once

// TrackAvatar (acs.exe 1.16.4, TrackAvatar.obj; acs.pdb 0x308): the track
// in the session — its models, its dynamic objects, its sections and
// position, the spawn sets. docs/functions/acs.md, "TrackAvatar".
//
// Where its pieces live: the physics side (Track::Track, initPhysics'
// processPhysicsNode / addPhysicsMesh / getSurfaceDescFromMeshName,
// initRespawnPositionSet, initTimeLines, the AI spline) is in
// physics/session.h and physics/track_surfaces.h, built by PhysicsSession;
// the ideal line in ideal_line.h; data/lighting.ini in sun_animator.h;
// init3D's model loading in session_view.cpp through modelDefs /
// applyModelTransform here. Not ported: the pit crews (initPitCrew,
// LollipopCrew, PitCrew — phase 2), TrackObject (AC_POBJECT), the
// DynamicTrackManager (setDynamicGrooveVisibility), TrackAudio,
// CameraFacing, the online branches (ACClient).

#include "kscommon/ini_reader.h"
#include "core/math.h"
#include "core/random.h"
#include "physics/session.h"
#include "render/scene.h"

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace oac::app {

// acs.pdb DynamicTrackObject (0x38).
struct DynamicTrackObject {
    render::Node* node = nullptr; // 0x0: the kn5's node, a child of the track's model
    core::vec3f pos{};            // 0x8
    core::vec3f pos_range{};      // 0x14
    core::vec3f vel{};            // 0x20
    core::vec3f org_pos{};        // 0x2c
    std::string file;             // ours: the kn5 (FILE), loaded after the draws
};

// acs.pdb SunPosition::Location (0x20).
struct TrackLocation {
    double longitude = 0.0, latitude = 0.0;
    int gmt = 0;
    double nordOffset = 0.0;
};

class TrackAvatar {
public:
    // acs.pdb TrackAvatar::SectorDescription (0x28).
    struct SectorDescription {
        float in = 0.0f, out = 0.0f;
        std::string text;
    };

    TrackAvatar(std::filesystem::path root, std::string unixName, std::string config);

    // init3D (0x1401c8740)'s rule: the models to load (physics::
    // trackModelDefs), and after each Model::load the model's last child's
    // transform — ROTATION (degrees) · 0.017453f (0x3c8ef998); when any
    // component is non-zero, matrix = XMMatrixMultiply(createFromEuler(rot,
    // 0), matrix) (the euler matrix the left operand, 0x1401c961f); then
    // M41..M43 = POSITION.
    std::optional<std::vector<physics::TrackModelDef>> modelDefs() const;
    static void applyModelTransform(render::Node& child, const physics::TrackModelDef& def);

    // initDynamicObjects (0x1401c9840), its draws: the models ini's
    // [DYNAMIC_OBJECT_n] while present, on the main thread's rand —
    // called where Sim::loadTrack builds the TrackAvatar.
    void drawDynamicObjects(core::CrtRandom& rand);
    // The rest of initDynamicObjects: each object's FILE loaded (KN5IO),
    // compiled and added to the track's model; `load` returns the node.
    template <class Load>
    void loadDynamicObjects(render::Node& model, Load&& load) {
        for (DynamicTrackObject& o : dynamicObjects) {
            std::unique_ptr<render::Node> n = load(o.file);
            if (!n) continue;
            o.node = n.get();
            model.addChild(std::move(n));
        }
    }

    // The ctor's data/data.ini [POSITION] and data/sections.ini.
    void readTrackData();
    // The ctor's end: TRACK LENGTH from the best-lap spline's length.
    void setTrackLength(float length);

    // update(dt) (0x1401cca10): the online lollipop crews (not ported), then
    // updateDynamicObjects.
    void update(float dt) { updateDynamicObjects(dt); }
    // updateDynamicObjects (0x1401ccb30): pos = dt · vel + pos per
    // component, into the node's M41..M43.
    void updateDynamicObjects(float dt);

    // getSectorDescription(npos) (0x1401c80c0): the first section with in <
    // npos < out, its text; "" when none.
    std::string getSectorDescription(float npos) const;
    // getConfig (0x1401c8020).
    const std::string& getConfig() const { return config; }
    // getDataFolder (0x1401c8060): Track::getDataFolder.
    std::string getDataFolder() const { return physics::trackDataFolder(unixName, config); }
    // getMaxSlotsAvailable(set) (0x1401c8090): spawnPositions[set]'s size.
    int getMaxSlotsAvailable(const physics::TrackPhysics& physicsTrack, const std::string& set) const {
        return static_cast<int>(physicsTrack.spawnSet(set).size());
    }

    // acs.pdb fields (the ones ported).
    float infoLength = 0.0f;                          // 0x78 info.length
    std::string unixName;                             // 0x80
    std::string config;                               // 0xa0
    int playerPitPosition = 0;                        // 0xc0: not used yet
    TrackLocation trackLocation;                      // 0xc8
    std::vector<DynamicTrackObject> dynamicObjects;   // 0x2d0
    std::vector<SectorDescription> sectorDescriptions; // 0x2f0

private:
    std::filesystem::path root_;
};

// ksRandVec3f(range) (0x1401cc4e0): each component in [−r, r] —
// ((float)rand() · 3.0518509e-05f) · (r − (−r)) + (−r), drawn z, y, x.
core::vec3f ksRandVec3f(const core::vec3f& range, core::CrtRandom& rand);

} // namespace oac::app
