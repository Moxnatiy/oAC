// TrackSurfaces on a synthetic track (docs/functions/ksPhysicsAC.md, "The
// track's physics surfaces"): the built-in WALL, the system file overridden
// by the track's, KEY matching, which meshes become physics meshes, and the
// tyre ray against a 16-bit-index trimesh.

#include "check.h"
#include "physics/track_surfaces.h"

#include <cmath>

using namespace oac;
using namespace oac::physics;

namespace {

model::Kn5Node quad(const std::string& name, float x0, float size) {
    model::Kn5Node n;
    n.nodeClass = model::Kn5NodeClass::eMesh;
    n.name = name;
    const float x[4] = {x0 - size, x0 - size, x0 + size, x0 + size};
    const float z[4] = {-size, size, size, -size};
    for (int i = 0; i < 4; ++i) {
        model::Kn5Vertex v{};
        v.pos = {x[i], 0.0f, z[i]};
        n.vertices.push_back(v);
    }
    // Wound so ODE's face normal ((v1 - v0) x (v2 - v0)) points up: the ray is
    // backface-culled.
    n.indices = {0, 1, 2, 0, 2, 3};
    return n;
}

} // namespace

int main() {
    const auto system = ks::INIReader::fromText("[SURFACE_0]\nKEY=ROAD\nFRICTION=0.99\n[SURFACE_1]\nKEY=GRASS\nFRICTION=0.6\n");
    const auto track = ks::INIReader::fromText("[SURFACE_0]\nKEY=ROAD\nFRICTION=0.97\n[SURFACE_1]\nKEY=KERB\nFRICTION=0.92\n");

    PhysicsCore core;
    TrackSurfaces s(core, system, track);

    // The built-in WALL: category 2, grip 1.
    const SurfaceDef* wall = s.getSurface("1WALL");
    CHECK(wall && wall->collisionCategory == 2 && wall->gripMod == 1.0f && wall->vibrationLength == 1.5f);
    // The track's ROAD replaced the system's; GRASS kept from the system file.
    const SurfaceDef* road = s.getSurface("1ROAD");
    CHECK(road && road->gripMod == 0.97f && road->collisionCategory == 1);
    const SurfaceDef* grass = s.getSurface("12GRASS003");
    CHECK(grass && grass->gripMod == 0.6f);
    // None, or several keys: no surface.
    CHECK(s.getSurface("1SAND") == nullptr);
    CHECK(s.getSurface("1ROADKERB") == nullptr);

    // Only meshes whose name starts with a non-zero number are physics meshes.
    model::Kn5File file;
    file.root.name = "root";
    file.root.children.push_back(quad("1ROAD", 0.0f, 10.0f));
    file.root.children.push_back(quad("ROAD_VISUAL", 0.0f, 10.0f));
    file.root.children.push_back(quad("0ROAD", 0.0f, 10.0f));
    file.root.children.push_back(quad("2WALL", 100.0f, 5.0f));
    s.addModel(file);
    CHECK(s.meshCount() == 2);
    CHECK(s.unmatched() == 0);

    // The ray down onto the road: the hit, its normal and its surface.
    const RayHit hit = s.rayCast({1.0f, 2.0f, -3.0f}, {0.0f, -1.0f, 0.0f}, 3.0f);
    CHECK(hit.hasContact);
    CHECK(std::fabs(hit.pos.y) < 1e-6f && hit.pos.x == 1.0f && hit.pos.z == -3.0f);
    CHECK(std::fabs(hit.normal.y - 1.0f) < 1e-6f);
    CHECK(hit.surface && hit.surface->gripMod == 0.97f);
    // Too short a ray, or one from below (backface-culled): no contact.
    CHECK(!s.rayCast({1.0f, 2.0f, -3.0f}, {0.0f, -1.0f, 0.0f}, 1.0f).hasContact);
    CHECK(!s.rayCast({1.0f, -1.0f, -3.0f}, {0.0f, 1.0f, 0.0f}, 3.0f).hasContact);

    return CHECK_RESULT();
}
