#include "physics/track_surfaces.h"

#include <cctype>
#include <cerrno>
#include <climits>
#include <cstdio>
#include <cstdlib>

namespace oac::physics {
namespace {

// NKUtils::getSectorID: std::stoi of the name (wcstol base 10). A name with
// no leading number throws in the original; that the exception is caught
// and the mesh skipped follows from the game loading such tracks — the
// handler itself is not read yet.
int sectorID(const std::string& name) {
    const char* begin = name.c_str();
    char* end = nullptr;
    errno = 0;
    const long v = std::strtol(begin, &end, 10);
    if (end == begin || errno == ERANGE || v < INT_MIN || v > INT_MAX) return 0;
    return static_cast<int>(v);
}

std::string upper(std::string s) {
    for (auto& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return s;
}

struct RayBest {
    float depth = -1.0f;
    dContactGeom contact{};
};

// rayNearCallback (0x1402cd210).
void rayNear(void* data, dGeomID g1, dGeomID g2) {
    if (dGeomIsSpace(g1) || dGeomIsSpace(g2)) {
        dSpaceCollide2(g1, g2, data, rayNear);
        return;
    }
    if (dGeomGetBody(g1) != nullptr || dGeomGetBody(g2) != nullptr) return;
    dContactGeom contacts[1];
    const int n = dCollide(g1, g2, 1, contacts, sizeof(dContactGeom));
    auto* best = static_cast<RayBest*>(data);
    for (int i = 0; i < n; ++i) {
        if (best->depth < 0.0f || (contacts[i].depth <= best->depth && best->depth != contacts[i].depth)) {
            best->depth = contacts[i].depth;
            best->contact = contacts[i];
        }
    }
}

} // namespace

TrackSurfaces::TrackSurfaces(PhysicsCore& core, const ks::INIReader& systemSurfacesIni, const ks::INIReader& trackSurfacesIni)
    : core_(core) {
    // The built-in WALL (SurfacesManager::SurfacesManager, 0x1401ae9b0): its
    // SurfaceDef is built on the stack before the files are read — no wav,
    // gripMod 1.0f (0x3f800000), collisionCategory 2, isValidTrack true,
    // vibrationLength 1.5f (0x3fc00000), everything else 0.
    SurfaceDef wall;
    wall.key = "WALL";
    wall.gripMod = 1.0f;
    wall.collisionCategory = 2;
    wall.isValidTrack = true;
    wall.vibrationLength = 1.5f;
    surfaces_["WALL"] = wall;
    loadSurfaceDefinitions(systemSurfacesIni);
    loadSurfaceDefinitions(trackSurfacesIni);
    ray_ = dCreateRay(nullptr, 3.0f);
    dGeomRaySetFirstContact(ray_, 1);
    dGeomRaySetBackfaceCull(ray_, 1);
}

void TrackSurfaces::loadSurfaceDefinitions(const ks::INIReader& ini) {
    // [SURFACE_n] from 0 while present; each replaces the whole entry of its
    // KEY (`surfaces[key] = def`).
    for (int n = 0; ini.hasSection("SURFACE_" + std::to_string(n)); ++n) {
        const std::string s = "SURFACE_" + std::to_string(n);
        SurfaceDef d;
        d.key = ini.getString(s, "KEY");
        d.dirtAdditiveK = ini.getFloat(s, "DIRT_ADDITIVE");
        // WAV (getString, copied into wavString) and WAV_PITCH (getFloat)
        // (0x1401afad0).
        d.wavString = ini.getString(ks::widen(s), u"WAV");
        d.wavPitchSpeed = ini.getFloat(s, "WAV_PITCH");
        d.gripMod = ini.getFloat(s, "FRICTION");
        d.blackFlagTime = ini.getFloat(s, "BLACK_FLAG_TIME");
        d.isValidTrack = ini.getInt(s, "IS_VALID_TRACK") != 0;
        d.sinHeight = ini.getFloat(s, "SIN_HEIGHT");
        d.sinLength = ini.getFloat(s, "SIN_LENGTH");
        d.isPitlane = ini.getInt(s, "IS_PITLANE") != 0;
        d.damping = ini.getFloat(s, "DAMPING");
        d.vibrationGain = ini.getFloat(s, "VIBRATION_GAIN");
        d.vibrationLength = ini.getFloat(s, "VIBRATION_LENGTH");
        surfaces_[d.key] = d;
    }
}

TrackSurfaces::~TrackSurfaces() {
    if (ray_) dGeomDestroy(ray_);
    for (auto& m : meshes_) {
        if (m->geom) dGeomDestroy(m->geom);
        if (m->data) dGeomTriMeshDataDestroy(m->data);
    }
    for (auto& [index, space] : subSpaces_) dSpaceDestroy(space);
}

const SurfaceDef* TrackSurfaces::getSurface(const std::string& name) const {
    const SurfaceDef* found = nullptr;
    int count = 0;
    for (const auto& [key, s] : surfaces_) {
        if (!s.key.empty() && name.find(s.key) != std::string::npos) {
            found = &s;
            ++count;
        }
    }
    if (count == 1) return found;
    std::printf("ERROR: SURFACE NOT FOUND FOR OBJECT:%s%s\n", name.c_str(), count > 1 ? " (several keys match)" : "");
    return nullptr;
}

dSpaceID TrackSurfaces::staticSubSpace(unsigned index) {
    // PhysicsCore::getStaticSubSpace (0x1402ccac0).
    if (index == 0) return core_.staticSpace();
    auto it = subSpaces_.find(index);
    if (it != subSpaces_.end()) return it->second;
    std::printf("CREATING STATIC SUBSPACE AT INDEX:%u\n", index);
    const dSpaceID s = dSimpleSpaceCreate(core_.staticSpace());
    subSpaces_.emplace(index, s);
    return s;
}

void TrackSurfaces::addModel(const model::Kn5File& file) { addNode(file.root); }

void TrackSurfaces::addNode(const model::Kn5Node& node) {
    if (node.nodeClass == model::Kn5NodeClass::eMesh) {
        const int sector = sectorID(node.name);
        if (sector != 0 && !node.vertices.empty()) {
            // TrackAvatar::addPhysicsMesh (0x1401c78e0): positions as stored,
            // u16 indices; the surface from TrackAvatar::
            // getSurfaceDescFromMeshName (0x1401c8300: the upper-cased name
            // through SurfacesManager::getSurface, the sector id read with
            // wcstol and its ERANGE check); collisionCategory 2 → subspace
            // + 10000; then Track::addSurface.
            auto m = std::make_unique<Mesh>();
            m->vertices.reserve(node.vertices.size() * 3);
            for (const auto& v : node.vertices) {
                m->vertices.push_back(v.pos.x);
                m->vertices.push_back(v.pos.y);
                m->vertices.push_back(v.pos.z);
            }
            m->indices = node.indices;
            m->surface = getSurface(upper(node.name));
            if (!m->surface) ++unmatched_;
            const unsigned category = m->surface ? m->surface->collisionCategory : 0;
            unsigned sub = static_cast<unsigned>(sector);
            if (category == 2) sub += 10000;
            m->data = dGeomTriMeshDataCreate();
            dGeomTriMeshDataBuildSingle(m->data, m->vertices.data(), 12, static_cast<int>(node.vertices.size()), m->indices.data(),
                                        static_cast<int>(m->indices.size()), 6);
            m->geom = dCreateTriMesh(staticSubSpace(sub), m->data, nullptr, nullptr, nullptr);
            dGeomSetData(m->geom, static_cast<ICollisionObject*>(m.get()));
            dGeomSetCategoryBits(m->geom, category);
            dGeomSetCollideBits(m->geom, 0x14);
            meshes_.push_back(std::move(m));
        }
    }
    for (const auto& c : node.children) addNode(c);
}

RayHit TrackSurfaces::rayCast(const core::vec3f& from, const core::vec3f& dir, float length) const {
    // PhysicsCore::rayCast (0x1402cd070) with the tyre's RayCaster ray.
    dGeomRaySetLength(ray_, length);
    dGeomRaySet(ray_, from.x, from.y, from.z, dir.x, dir.y, dir.z);
    RayBest best;
    dSpaceCollide2(ray_, reinterpret_cast<dGeomID>(core_.staticSpace()), &best, rayNear);
    RayHit hit;
    const Mesh* m = nullptr;
    if (0.0f <= best.depth) {
        hit.hasContact = true;
        hit.pos = {best.contact.pos[0], best.contact.pos[1], best.contact.pos[2]};
        hit.normal = {best.contact.normal[0], best.contact.normal[1], best.contact.normal[2]};
        // The mesh is whichever geom of the pair is not the ray.
        const dGeomID g = best.contact.g1 == ray_ ? best.contact.g2 : best.contact.g1;
        m = static_cast<const Mesh*>(collisionObjectOf(dGeomGetData(g)));
        hit.surface = m ? m->surface : nullptr;
    }
    if (rayHook) rayHook(from, dir, length, hit, m ? &m->vertices : nullptr, m ? &m->indices : nullptr);
    return hit;
}

} // namespace oac::physics

namespace oac::physics {
namespace {

const model::Kn5Node* findNode(const model::Kn5Node& n, const std::string& name) {
    if (n.name == name) return &n;
    for (const auto& c : n.children) {
        if (const auto* f = findNode(c, name)) return f;
    }
    return nullptr;
}

} // namespace

std::vector<core::mat44f> spawnPositionSet(const TrackSurfaces& track, const std::vector<const model::Kn5File*>& models,
                                           const std::string& set) {
    std::vector<core::mat44f> out;
    for (unsigned n = 0;; ++n) {
        const std::string name = "AC_" + set + "_" + std::to_string(n);
        const model::Kn5Node* node = nullptr;
        for (const auto* m : models) {
            if ((node = findNode(m->root, name))) break;
        }
        if (!node) break;
        core::mat44f m = node->matrix;
        // From 10 m above (0x41200000), (0, -1, 0), length 100 (0x42c80000).
        const RayHit hit = track.rayCast({m.M41, m.M42 + 10.0f, m.M43}, {0.0f, -1.0f, 0.0f}, 100.0f);
        if (hit.hasContact) {
            m.M41 = hit.pos.x;
            m.M42 = hit.pos.y;
            m.M43 = hit.pos.z;
        }
        out.push_back(m);
    }
    return out;
}

void initTimeLines(TrackTiming& timing, const AISpline& bestLap, const std::vector<const model::Kn5File*>& models) {
    auto find = [&](const std::string& name) -> const model::Kn5Node* {
        for (const auto* m : models) {
            if (const auto* n = findNode(m->root, name)) return n;
        }
        return nullptr;
    };
    auto pos = [](const model::Kn5Node* n) { return core::vec3f{n->matrix.M41, n->matrix.M42, n->matrix.M43}; };
    for (int n = 0;; ++n) {
        const auto* l = find("AC_TIME_" + std::to_string(n) + "_L");
        const auto* r = find("AC_TIME_" + std::to_string(n) + "_R");
        if (!l || !r) break;
        timing.addTimeLine(pos(l), pos(r), TimeLineType::Default, bestLap);
    }
    const auto* sl = find("AC_AB_START_L");
    const auto* sr = find("AC_AB_START_R");
    const auto* fl = find("AC_AB_FINISH_L");
    const auto* fr = find("AC_AB_FINISH_R");
    if (sl && sr && fl && fr) {
        std::printf("TRACK IS AN OPENTRACK\n");
        timing.addTimeLine(pos(sl), pos(sr), TimeLineType::ABStart, bestLap);
        timing.addTimeLine(pos(fl), pos(fr), TimeLineType::ABFinish, bestLap);
    }
    const auto* ol = find("AC_OPEN_FINISH_L");
    const auto* orr = find("AC_OPEN_FINISH_R");
    if (ol && orr) timing.addTimeLine(pos(ol), pos(orr), TimeLineType::Default, bestLap);
}

} // namespace oac::physics
