#pragma once

// Op 10 (oracle_case.h): a box geom on a body against a track mesh, through
// dCollide, run with whichever ODE the function table points at: acs.exe's
// in ode_oracle.exe, ours in ode_oracle_cmp. The case is what our
// PhysicsCore::nearCallback (acs.exe 0x1402ccc70) collided at one step — a
// car's box collider (CarColliderManager, colliders.ini) against the track.
//
// The box is rebuilt the way the car holds it: a body at the body's
// position and rotation (dBodySetPosition, dBodySetRotation — acs.exe has no
// dGeomSetPosition or dBodySetQuaternion), the box set on it with its offset
// (dGeomSetOffsetPosition, dGeomSetOffsetRotation). Both sides run their own
// setters on the same numbers, so the comparison is of dCollide (and the
// setters); the pose may differ from the simulation's by the setters'
// rounding.
//
//   arrays: [0] f32 vertices, [1] i32 indices (triangles near the box),
//           [2] f32[33] body pos 3, body R 12, offset pos 3, offset R 12,
//               box lengths 3, [3] i32[2] maxContacts, box first (1: g1 is
//               the box, as in the simulation's call; 0: the mesh)
//   out:    i32 count, f32 count × 7 (pos 3, normal 3, depth)

#include "oracle_case.h"
#include "raycast_case.h"

#include <cstdint>
#include <cstring>
#include <vector>

namespace oac::oracle {

constexpr std::uint32_t kOpCollideBox = 10;

struct CollideApi {
    void* (*dataCreate)();
    void (*buildSingle)(void* data, const void* vertices, int vstride, int vcount, const void* indices, int icount, int istride);
    void* (*createTriMesh)(void* space, void* data, void* cb, void* arrcb, void* raycb);
    void* (*worldCreate)();
    void* (*bodyCreate)(void* world);
    void (*bodySetPosition)(void* body, float x, float y, float z);
    void (*bodySetRotation)(void* body, const float* R);
    void* (*createBox)(void* space, float lx, float ly, float lz);
    void (*geomSetBody)(void* geom, void* body);
    void (*geomSetOffsetPosition)(void* geom, float x, float y, float z);
    void (*geomSetOffsetRotation)(void* geom, const float* R);
    int (*collide)(void* o1, void* o2, int flags, void* contacts, int skip);
};

inline Blob runCollideBox(const Blob& in, const CollideApi& api) {
    const Array& v = in.arrays.at(0);
    const Array& ix = in.arrays.at(1);
    const float* p = reinterpret_cast<const float*>(in.arrays.at(2).raw.data());
    const std::int32_t* k = reinterpret_cast<const std::int32_t*>(in.arrays.at(3).raw.data());
    static std::vector<float> vertices;
    static std::vector<std::uint16_t> indices;
    vertices.assign(reinterpret_cast<const float*>(v.raw.data()), reinterpret_cast<const float*>(v.raw.data()) + v.raw.size());
    indices.clear();
    for (std::uint32_t w : ix.raw) indices.push_back(static_cast<std::uint16_t>(w));
    void* data = api.dataCreate();
    api.buildSingle(data, vertices.data(), 12, static_cast<int>(vertices.size() / 3), indices.data(), static_cast<int>(indices.size()), 6);
    void* mesh = api.createTriMesh(nullptr, data, nullptr, nullptr, nullptr);
    void* world = api.worldCreate();
    void* body = api.bodyCreate(world);
    api.bodySetPosition(body, p[0], p[1], p[2]);
    api.bodySetRotation(body, p + 3);
    void* box = api.createBox(nullptr, p[30], p[31], p[32]);
    api.geomSetBody(box, body);
    api.geomSetOffsetPosition(box, p[15], p[16], p[17]);
    api.geomSetOffsetRotation(box, p + 18);
    std::vector<unsigned char> contacts(static_cast<std::size_t>(k[0] > 0 ? k[0] : 1) * kContactGeomSize);
    const int n = k[1] ? api.collide(box, mesh, k[0], contacts.data(), kContactGeomSize)
                       : api.collide(mesh, box, k[0], contacts.data(), kContactGeomSize);
    Blob out;
    out.op = kOpCollideBox;
    out.arrays.push_back(Array::scalar(n));
    std::vector<float> c;
    for (int i = 0; i < n; ++i) {
        float r[7];
        std::memcpy(r, &contacts[i * kContactGeomSize], 12);
        std::memcpy(r + 3, &contacts[i * kContactGeomSize + 16], 12);
        std::memcpy(r + 6, &contacts[i * kContactGeomSize + 32], 4);
        c.insert(c.end(), r, r + 7);
    }
    out.arrays.push_back(Array::f32(c.data(), c.size()));
    return out;
}

} // namespace oac::oracle
