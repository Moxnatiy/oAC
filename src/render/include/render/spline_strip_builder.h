#pragma once

// SplineStripBuilder (acs.pdb 0x80; docs/functions/KunosSim.md,
// "SplineStripBuilder"): a strip of quads along points, built into a Mesh.
// The vertex's normal carries the colour, its tangent.x the alpha.

#include "core/math.h"
#include "render/scene.h"

#include <cstdint>
#include <memory>
#include <vector>

namespace oac::render {

class SplineStripBuilder {
public:
    // addPoint(p, normal, color, alpha) (0x14021b6b0).
    void addPoint(const core::vec3f& p, const core::vec3f& normal, const core::vec3f& color, float alpha);
    // buildMesh (0x14021bb20): a Mesh "NONAME" with the vertices and
    // indices (not compiled).
    std::unique_ptr<Mesh> buildMesh() const;

    float width = 1.0f;          // 0x0 (the ctor's 1)
    float textureStep = 0.1f;    // 0x4 (the ctor's 0x3dcccccd)
    core::vec3f lastPoint;       // 0x8
    std::vector<Mesh::Vertex> vertices; // 0x18
    std::vector<std::uint16_t> indices; // 0x30
    bool firstPoint = false;     // 0x48
    bool hasFirstVertex = false; // 0x49
    core::vec3f points[4];       // 0x4c
    float currentTexU = 0.0f;    // 0x7c

private:
    // addVertex(pos, color, uv, alpha) (0x14021b9f0).
    void addVertex(const core::vec3f& pos, const core::vec3f& color, float uvx, float uvy, float alpha);
};

} // namespace oac::render
