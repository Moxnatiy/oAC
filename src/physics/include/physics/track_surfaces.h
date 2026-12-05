#pragma once

// The track's physics surfaces and the tyres' ray: TrackAvatar::
// processPhysicsNode / addPhysicsMesh, SurfacesManager, Track::addSurface,
// CollisionMeshODE, RayCaster / PhysicsCore::rayCast / rayNearCallback
// (acs.exe 1.16.4; docs/functions/ksPhysicsAC.md, "The track's physics
// surfaces").

#include "kscommon/ini_reader.h"
#include "core/math.h"
#include "model/kn5.h"
#include "physics/core.h"
#include "physics/time_line.h"

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace oac::physics {

// SurfaceDef (acs.pdb, 0xc8). `key` is ours (the map's key); `userPointer`
// (0x88) is not used yet.
struct SurfaceDef {
    std::string key;
    // 0x0 wchar_t[64]: WAV, copied with an unbounded wcscpy (a name of 64
    // characters or more overruns the field in the original; ours keeps it).
    ks::wstring wavString;
    float wavPitchSpeed = 0.0f;    // 0x80: WAV_PITCH (not used by the physics)
    float gripMod = 1.0f;          // FRICTION
    int sectorID = 0;
    float dirtAdditiveK = 0.0f;    // DIRT_ADDITIVE
    unsigned collisionCategory = 1; // set by loadSurfaceDefinitions
    bool isValidTrack = false;     // IS_VALID_TRACK
    float blackFlagTime = 0.0f;
    float sinHeight = 0.0f, sinLength = 0.0f;
    bool isPitlane = false;
    float damping = 0.0f;
    float granularity = 0.0f;      // set to 0 by the loader
    float vibrationGain = 0.0f, vibrationLength = 1.5f;
};

struct RayHit {
    bool hasContact = false;
    core::vec3f pos, normal;
    const SurfaceDef* surface = nullptr;
};

class TrackSurfaces;

// TrackAvatar::initRespawnPositionSet (0x1401cb8c0): the nodes AC_<set>_0,
// AC_<set>_1, … of the track's models (searched in models.ini order, each
// tree depth-first — the order Model's name lookup uses is not read; the
// names are unique in the tracks seen) until one is missing; each node's
// **local** matrix with its translation moved to where a ray from 10 m above
// it, straight down, length 100, hits the track (when it hits).
// getSpawnPosition (0x1401c8200) returns entry `index`.
std::vector<core::mat44f> spawnPositionSet(const TrackSurfaces& track, const std::vector<const model::Kn5File*>& models,
                                           const std::string& set);

// TrackAvatar::initTimeLines (0x1401cbc90, from TrackAvatar::TrackAvatar),
// over the same trees (Node::findChildByName(name, true), 0x14020de40:
// children in order, depth first, pre-order): for n = 0, 1, … while both
// AC_TIME_<n>_L and AC_TIME_<n>_R exist, Track::addTimeLine(L, R, Default)
// with each node's local translation (Node::matrix M41..M43, +0x38..+0x40);
// then, when AC_AB_START_L/R and AC_AB_FINISH_L/R all exist, "TRACK IS AN
// OPENTRACK", addTimeLine(START_L, START_R, ABStart) and (FINISH_L,
// FINISH_R, ABFinish); then AC_OPEN_FINISH_L/R → addTimeLine(…, Default).
void initTimeLines(TrackTiming& timing, const AISpline& bestLapSpline, const std::vector<const model::Kn5File*>& models);

class TrackSurfaces {
public:
    // SurfacesManager::SurfacesManager (0x1401ae9b0): the built-in WALL, then
    // loadSurfaceDefinitions over system/data/surfaces.ini, then over the
    // track's (layout's) data/surfaces.ini — a later KEY replaces an earlier.
    TrackSurfaces(PhysicsCore& core, const ks::INIReader& systemSurfacesIni, const ks::INIReader& trackSurfacesIni);
    ~TrackSurfaces();
    TrackSurfaces(const TrackSurfaces&) = delete;
    TrackSurfaces& operator=(const TrackSurfaces&) = delete;

    // processPhysicsNode over a track kn5's tree.
    void addModel(const model::Kn5File& file);

    // SurfacesManager::getSurface: exactly one KEY found in the upper-cased
    // name; nullptr otherwise (the original prints an error).
    const SurfaceDef* getSurface(const std::string& upperName) const;

    // A tyre's ray: PhysicsCore::rayCast with a ray of `length`.
    RayHit rayCast(const core::vec3f& from, const core::vec3f& dir, float length) const;

    // An instrument, not behaviour (tools/ode_oracle op 8): every rayCast
    // with its result and the hit mesh's vertices and indices (null when
    // nothing was hit).
    static inline std::function<void(const core::vec3f& from, const core::vec3f& dir, float length, const RayHit& hit,
                                     const std::vector<float>* vertices, const std::vector<std::uint16_t>* indices)>
        rayHook;

    std::size_t meshCount() const { return meshes_.size(); }
    // SurfacesManager::surfaces, in key order (Sim::loadTrack walks it).
    const std::map<std::string, SurfaceDef>& surfaces() const { return surfaces_; }
    // An instrument (tools/ode_oracle op 10): the vertices and indices of the
    // mesh behind a track geom; false for any other geom.
    bool meshData(dGeomID g, const std::vector<float>*& vertices, const std::vector<std::uint16_t>*& indices) const {
        for (const auto& m : meshes_)
            if (m->geom == g) {
                vertices = &m->vertices;
                indices = &m->indices;
                return true;
            }
        return false;
    }
    std::size_t unmatched() const { return unmatched_; }

private:
    // A static mesh: CollisionMeshODE's part (its geom data, an
    // ICollisionObject) and the surface (its userPointer).
    struct Mesh : ICollisionObject {
        // CollisionMeshODE::getGroup (0x1402ced70): dGeomGetCategoryBits(trimesh).
        std::uint32_t getGroup() const override { return static_cast<std::uint32_t>(dGeomGetCategoryBits(geom)); }
        std::vector<float> vertices;
        std::vector<std::uint16_t> indices;
        dTriMeshDataID data = nullptr;
        dGeomID geom = nullptr;
        const SurfaceDef* surface = nullptr;
    };
    void loadSurfaceDefinitions(const ks::INIReader& ini); // 0x1401afad0
    void addNode(const model::Kn5Node& node);
    dSpaceID staticSubSpace(unsigned index);

    PhysicsCore& core_;
    // SurfacesManager::surfaces: std::map<std::wstring, SurfaceDef> by KEY.
    std::map<std::string, SurfaceDef> surfaces_;
    std::vector<std::unique_ptr<Mesh>> meshes_;
    std::map<unsigned, dSpaceID> subSpaces_;
    std::size_t unmatched_ = 0;
    mutable dGeomID ray_ = nullptr;
};

} // namespace oac::physics
