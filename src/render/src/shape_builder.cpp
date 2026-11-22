#include "render/shape_builder.h"

#include "core/crt.h"
#include "core/transform.h"

#include <cmath>
#include <cstdint>
#include <cstring>

namespace oac::render {

namespace {

constexpr float kDeg = 0.0174529999f; // 0x3c8ef998

// v · 1000, floored as the inlined floorf does, · 0.001.
float floorMilli(float c) {
    const float v = c * 1000.0f;
    float r = v;
    // CVTTSS2SI gives 0x80000000 for a NaN or out of range: v kept.
    if (v > -2147483648.0f && v < 2147483648.0f) {
        const int i = static_cast<int>(v);
        if (static_cast<float>(i) != v) {
            std::uint32_t bits;
            std::memcpy(&bits, &v, 4);
            r = static_cast<float>(i - static_cast<int>(bits >> 31));
        }
    }
    return r * 0.00100000005f;
}

} // namespace

core::vec3f getSpherePos(float a, float b) {
    const core::mat44f m1 = core::createFromAxisAngle({0.0f, 1.0f, 0.0f}, a * kDeg);
    // (0, 0, −1) through m1: ((y·M2k + x·M1k) + z·M3k) + M4k, zeros multiplied.
    const float zero = 0.0f;
    const core::vec3f p{m1.M21 * zero + m1.M11 * zero + m1.M31 * -1.0f + m1.M41,
                        m1.M22 * zero + m1.M12 * zero + m1.M32 * -1.0f + m1.M42,
                        m1.M23 * zero + m1.M13 * zero + m1.M33 * -1.0f + m1.M43};
    // p × (0, −1, 0) as the instructions compute it.
    const core::vec3f axis{p.y * zero - p.z * -1.0f, p.z * zero - p.x * zero, p.x * -1.0f - p.y * zero};
    const core::mat44f m2 = core::createFromAxisAngle(axis, -(b * kDeg));
    core::vec3f q{p.x * m2.M11 + p.y * m2.M21 + p.z * m2.M31 + m2.M41, p.x * m2.M12 + p.y * m2.M22 + p.z * m2.M32 + m2.M42,
                  p.x * m2.M13 + p.y * m2.M23 + p.z * m2.M33 + m2.M43};
    const float len = std::sqrt(q.y * q.y + q.x * q.x + q.z * q.z);
    if (len < 0.0f || len > 0.0f) { // UCOMISS + JZ: 0 or a NaN skips
        const float inv = 1.0f / len;
        q = {inv * q.x, q.y * inv, q.z * inv};
    }
    return {floorMilli(q.x), floorMilli(q.y), floorMilli(q.z)};
}

void addQuadIndicesToMesh(Mesh& mesh, unsigned a, unsigned b, unsigned c, unsigned d) {
    for (unsigned i : {a, c, b, a, d, c}) mesh.indices.push_back(static_cast<std::uint16_t>(i));
}

std::unique_ptr<Mesh> buildHemiSphere(float radius, int n) {
    auto mesh = std::make_unique<Mesh>("HemiSphere");
    const float inv = 1.0f / static_cast<float>(n);
    const float v = inv * 180.0f; // 0x141419714
    const float h = inv * 360.0f; // 0x1404b8654
    constexpr float kInvPi = 0.318309844f; // 0x3ea2f982
    const int half = n / 2;
    unsigned next = 0;
    for (int i = -1; i < n; ++i) {
        unsigned quad = next;
        for (int j = -1; j < half; ++j) {
            const float a0 = static_cast<float>(i) * h, a1 = static_cast<float>(i + 1) * h;
            const float b0 = static_cast<float>(j) * v, b1 = static_cast<float>(j + 1) * v;
            const core::vec3f pts[4] = {getSpherePos(a0, b0), getSpherePos(a1, b0), getSpherePos(a1, b1), getSpherePos(a0, b1)};
            for (const core::vec3f& p : pts) {
                Mesh::Vertex vx{};
                vx.pos[0] = p.x * radius;
                vx.pos[1] = p.y * radius;
                vx.pos[2] = p.z * radius;
                vx.normal[0] = p.x;
                vx.normal[1] = p.y;
                vx.normal[2] = p.z;
                mesh->vertices.push_back(vx);
            }
            auto& vs = mesh->vertices;
            const std::size_t c = vs.size();
            for (std::size_t k = 1; k <= 4; ++k) {
                Mesh::Vertex& vx = vs[c - k];
                vx.uv[0] = crt::asinf(vx.normal[1]) * kInvPi + 0.5f;
                vx.uv[1] = (crt::atan2f(vx.normal[2], vx.normal[0]) * kInvPi + 1.0f) * 0.5f;
            }
            Mesh::Vertex &v1 = vs[c - 1], &v2 = vs[c - 2], &v3 = vs[c - 3], &v4 = vs[c - 4];
            if (std::fabs(v3.uv[1] - v4.uv[1]) > 0.100000001f || std::fabs(v1.uv[1] - v2.uv[1]) > 0.100000001f) {
                v2.uv[1] = v2.uv[1] - 1.0f;
                v3.uv[1] = v3.uv[1] - 1.0f;
            }
            if (std::fabs(v1.uv[0] - 1.0f) < 0.00100000005f && std::fabs(v2.uv[0] - 1.0f) < 0.00100000005f) {
                v1.uv[1] = (v4.uv[1] + v3.uv[1]) * 0.5f;
                v2.uv[1] = (v4.uv[1] + v3.uv[1]) * 0.5f;
            }
            const unsigned base = quad * 4 + 2;
            addQuadIndicesToMesh(*mesh, base - 2, base - 1, base, base + 1);
            ++quad;
        }
        next = next + 1 + static_cast<unsigned>(half);
    }
    return mesh;
}

} // namespace oac::render
