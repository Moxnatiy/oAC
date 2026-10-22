#pragma once

// Op 8 (oracle_case.h), run with whichever ODE the function table points
// at: acs.exe's in ode_oracle.exe, ours in ode_oracle_cmp.

#include "oracle_case.h"

#include <cstdint>
#include <cstring>
#include <vector>

namespace oac::oracle {

struct RayApi {
    void* (*dataCreate)();
    void (*buildSingle)(void* data, const void* vertices, int vstride, int vcount, const void* indices, int icount, int istride);
    void* (*createTriMesh)(void* space, void* data, void* cb, void* arrcb, void* raycb);
    void* (*createRay)(void* space, float length);
    void (*setFirstContact)(void* ray, int on);
    void (*setBackfaceCull)(void* ray, int on);
    void (*setLength)(void* ray, float length);
    void (*set)(void* ray, float px, float py, float pz, float dx, float dy, float dz);
    int (*collide)(void* o1, void* o2, int flags, void* contacts, int skip);
};

// dContactGeom (ODE 0.13.1, single precision): pos[4], normal[4], depth,
// g1, g2, side1, side2 — 64 bytes on x86-64 and arm64.
constexpr int kContactGeomSize = 64;

inline Blob runRaycast(const Blob& in, const RayApi& api) {
    const Array& v = in.arrays.at(0);
    const Array& ix = in.arrays.at(1);
    const float* r = reinterpret_cast<const float*>(in.arrays.at(2).raw.data());
    // The vertices and u16 indices must outlive the mesh: kept here.
    static std::vector<float> vertices;
    static std::vector<std::uint16_t> indices;
    vertices.assign(reinterpret_cast<const float*>(v.raw.data()), reinterpret_cast<const float*>(v.raw.data()) + v.raw.size());
    indices.clear();
    for (std::uint32_t w : ix.raw) indices.push_back(static_cast<std::uint16_t>(w));
    void* data = api.dataCreate();
    api.buildSingle(data, vertices.data(), 12, static_cast<int>(vertices.size() / 3), indices.data(), static_cast<int>(indices.size()), 6);
    void* mesh = api.createTriMesh(nullptr, data, nullptr, nullptr, nullptr);
    void* ray = api.createRay(nullptr, r[6]);
    api.setFirstContact(ray, 1);
    api.setBackfaceCull(ray, 1);
    api.setLength(ray, r[6]);
    api.set(ray, r[0], r[1], r[2], r[3], r[4], r[5]);
    Blob out;
    out.op = kOpRaycast;
    for (int order = 0; order < 2; ++order) {
        unsigned char contact[kContactGeomSize] = {};
        const int n = order == 0 ? api.collide(mesh, ray, 1, contact, kContactGeomSize)
                                 : api.collide(ray, mesh, 1, contact, kContactGeomSize);
        out.arrays.push_back(Array::scalar(n));
        float c[7];
        std::memcpy(c, contact, 12);          // pos
        std::memcpy(c + 3, contact + 16, 12); // normal
        std::memcpy(c + 6, contact + 32, 4);  // depth
        out.arrays.push_back(Array::f32(c, 7));
    }
    return out;
}

} // namespace oac::oracle
