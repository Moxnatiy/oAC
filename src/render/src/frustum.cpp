#include "render/frustum.h"

#include "core/xm_inverse.h"
#include "render/graphics_manager.h"

#include <cmath>

namespace oac::render {

namespace {

// UCOMISS followed by JZ: taken when equal or unordered (a NaN).
bool ucomEq(float a, float b) { return !(a < b) && !(a > b); }

// The plane normalisation inlined six times in setMatrix
// (0x1402294b5..0x14022983c): l = (x² + y²) + z²; l = 0 or √l = 0 →
// normal (0, 1, 0), d 0; else each component and d times 1/√l
// (1.0f at 0x1414196f0). The zero tests are UCOMISS + JZ (a NaN takes them).
void normalise(plane4f& p) {
    const float l = p.normal.x * p.normal.x + p.normal.y * p.normal.y + p.normal.z * p.normal.z;
    if (ucomEq(l, 0.0f) || ucomEq(std::sqrt(l), 0.0f)) {
        p.normal = {0.0f, 1.0f, 0.0f};
        p.d = 0.0f;
        return;
    }
    const float inv = 1.0f / std::sqrt(l);
    p.d = inv * p.d;
    p.normal = {inv * p.normal.x, inv * p.normal.y, inv * p.normal.z};
}

float rowLength(float a, float b, float c) {
    const float s = b * b + a * a + c * c;
    return ucomEq(s, 0.0f) ? 0.0f : std::sqrt(s); // 0x1401f9bad..bbb
}

} // namespace

// The planes, from the matrix's columns (0x140229314..0x1402294b0); "−a"
// is a sign flip (XORPS with 0x80000000 at 0x1414197a0), then a SUBSS:
//   0 near   (−M13, −M23, −M33, −M43)
//   1 far    (M13 − M14, M23 − M24, M33 − M34, M43 − M44)
//   2 left   (−M14 − M11, −M24 − M21, −M34 − M31, −M44 − M41)
//   3 right  (M11 − M14, M21 − M24, M31 − M34, M41 − M44)
//   4 top    (M12 − M14, M22 − M24, M32 − M34, M42 − M44)
//   5 bottom (−M14 − M12, −M24 − M22, −M34 − M32, −M44 − M42)
// Inside is n · p + d ≤ 0.
void BoundingFrustum::setMatrix(const core::mat44f& m) {
    matViewProj = m;
    invViewProj = core::xmMatrixInverse(m);
    planes[2] = {{-m.M14 - m.M11, -m.M24 - m.M21, -m.M34 - m.M31}, -m.M44 - m.M41};
    planes[3] = {{m.M11 - m.M14, m.M21 - m.M24, m.M31 - m.M34}, m.M41 - m.M44};
    planes[4] = {{m.M12 - m.M14, m.M22 - m.M24, m.M32 - m.M34}, m.M42 - m.M44};
    planes[5] = {{-m.M14 - m.M12, -m.M24 - m.M22, -m.M34 - m.M32}, -m.M44 - m.M42};
    planes[0] = {{-m.M13, -m.M23, -m.M33}, -m.M43};
    planes[1] = {{m.M13 - m.M14, m.M23 - m.M24, m.M33 - m.M34}, m.M43 - m.M44};
    for (plane4f& p : planes) normalise(p);
}

bool BoundingFrustum::intersect(const core::sphere& s) const {
    for (const plane4f& p : planes) {
        const float dist = s.center.x * p.normal.x + s.center.y * p.normal.y + s.center.z * p.normal.z + p.d;
        if (dist > s.radius) return false;
    }
    return true;
}

std::array<core::vec3f, 8> BoundingFrustum::getCorners() const {
    static constexpr float kCorners[8][3] = {{-1, -1, 0}, {1, -1, 0}, {1, 1, 0}, {-1, 1, 0},
                                             {-1, -1, 1}, {1, -1, 1}, {1, 1, 1}, {-1, 1, 1}};
    const core::mat44f& m = invViewProj;
    std::array<core::vec3f, 8> out;
    for (int i = 0; i < 8; ++i) {
        const float x = kCorners[i][0], y = kCorners[i][1], z = kCorners[i][2];
        const float w = 1.0f / (m.M24 * y + m.M14 * x + m.M34 * z + m.M44);
        out[static_cast<std::size_t>(i)] = {w * (m.M21 * y + m.M11 * x + m.M31 * z + m.M41),
                                            w * (m.M22 * y + m.M12 * x + m.M32 * z + m.M42),
                                            w * (m.M23 * y + m.M13 * x + m.M33 * z + m.M43)};
    }
    return out;
}

core::vec3f getScale(const core::mat44f& m) {
    return {rowLength(m.M11, m.M12, m.M13), rowLength(m.M21, m.M22, m.M23), rowLength(m.M31, m.M32, m.M33)};
}

core::sphere transformSphere(const core::sphere& s, const core::mat44f& m) {
    const float x = s.center.x, y = s.center.y, z = s.center.z;
    core::sphere r;
    // 0x140218c2f..0x140218c9d.
    r.center.x = y * m.M21 + x * m.M11 + z * m.M31 + m.M41;
    r.center.y = x * m.M12 + y * m.M22 + z * m.M32 + m.M42;
    r.center.z = x * m.M13 + y * m.M23 + z * m.M33 + m.M43;
    const core::vec3f sc = getScale(m);
    // Any scale equal to 1.0f (0x1414196f0, UCOMISS: NaN counts as equal)
    // keeps the radius.
    if (ucomEq(sc.x, 1.0f) || ucomEq(sc.y, 1.0f) || ucomEq(sc.z, 1.0f)) {
        r.radius = s.radius;
        return r;
    }
    // max(x, y) (x when x > y); against z: larger → x or y (x when x > y),
    // else z (0x140218cea..0x140218d24).
    const float xy = sc.x > sc.y ? sc.x : sc.y;
    float k = sc.z;
    if (xy > sc.z) k = sc.x > sc.y ? sc.x : sc.y;
    r.radius = k * s.radius;
    return r;
}

void renderCamera(GraphicsManager& graphics, core::mat44f proj, const core::mat44f& view, bool isMirror,
                  BoundingFrustum& frustum, const ViewCameraParams* camera) {
    if (isMirror) {
        core::mat44f flip;
        flip.M11 = -1.0f;
        proj = core::mulXM(flip, proj);
    }
    graphics.setProjectionMatrix(proj);
    if (camera != nullptr) {
        const GraphicsManager::ViewCamera vc{camera->position, camera->nearPlane, camera->farPlane, camera->fov};
        graphics.setViewMatrix(view, &vc);
    } else {
        graphics.setViewMatrix(view);
    }
    frustum.setMatrix(core::mulXM(view, proj));
}

} // namespace oac::render
