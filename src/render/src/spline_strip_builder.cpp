#include "render/spline_strip_builder.h"

#include <cmath>

namespace oac::render {

void SplineStripBuilder::addPoint(const core::vec3f& p, const core::vec3f& n, const core::vec3f& color, float alpha) {
    if (!hasFirstVertex) {
        firstPoint = true;
        hasFirstVertex = true;
        lastPoint = p;
        return;
    }
    float dx = p.x - lastPoint.x, dy = p.y - lastPoint.y, dz = p.z - lastPoint.z;
    const float l2 = (dx * dx + dy * dy) + dz * dz;
    // UCOMISS l2, 0; JZ (a NaN too) → 0, else SQRTSS (0x14021b731).
    const float dist = (l2 == 0.0f || std::isnan(l2)) ? 0.0f : std::sqrt(l2);
    const float u = dist / textureStep + currentTexU;
    const float len = std::sqrt(l2);
    if (!(len == 0.0f || std::isnan(len))) {
        const float inv = 1.0f / len;
        dx = dx * inv;
        dy = dy * inv;
        dz = dz * inv;
    }
    // cross(d, n) (0x14021b779..0x14021b7d2).
    const float sx = n.z * dy - n.y * dz;
    const float sy = n.x * dz - n.z * dx;
    const float sz = n.y * dx - n.x * dy;
    points[0] = points[2];
    points[1] = points[3];
    // (side·width)·0.5 (0.5 0x1414196ec), added to / taken from p.
    const float hx = (sx * width) * 0.5f, hy = (sy * width) * 0.5f, hz = (sz * width) * 0.5f;
    points[2] = {hx + p.x, hy + p.y, hz + p.z};
    points[3] = {p.x - hx, p.y - hy, p.z - hz};
    if (firstPoint) {
        points[0] = points[2];
        points[1] = points[3];
        firstPoint = false;
    }
    addVertex(points[0], color, 0.0f, currentTexU, alpha);
    addVertex(points[2], color, 0.0f, u, alpha);
    addVertex(points[1], color, 1.0f, currentTexU, alpha);
    addVertex(points[1], color, 1.0f, currentTexU, alpha);
    addVertex(points[2], color, 0.0f, u, alpha);
    addVertex(points[3], color, 1.0f, u, alpha);
    currentTexU = u;
    lastPoint = p;
}

void SplineStripBuilder::addVertex(const core::vec3f& pos, const core::vec3f& color, float uvx, float uvy, float alpha) {
    Mesh::Vertex v{};
    v.pos[0] = pos.x;
    v.pos[1] = pos.y;
    v.pos[2] = pos.z;
    v.normal[0] = color.x;
    v.normal[1] = color.y;
    v.normal[2] = color.z;
    v.uv[0] = uvx;
    v.uv[1] = uvy;
    v.tangent[0] = alpha;
    v.tangent[1] = 0.0f;
    v.tangent[2] = 0.0f;
    vertices.push_back(v);
    indices.push_back(static_cast<std::uint16_t>(vertices.size() - 1));
}

std::unique_ptr<Mesh> SplineStripBuilder::buildMesh() const {
    auto m = std::make_unique<Mesh>("NONAME");
    m->vertices = vertices;
    m->indices = indices;
    return m;
}

} // namespace oac::render
