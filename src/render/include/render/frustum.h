#pragma once

// BoundingFrustum (acs.pdb, 0xe8), sphere::transform and mat44f::getScale
// (docs/functions/KunosSim.md "BoundingFrustum").

#include "core/math.h"

#include <array>

namespace oac::render {

// plane4f (acs.pdb, 0x10): n · p + d.
struct plane4f {
    core::vec3f normal;
    float d = 0.0f;
};

class BoundingFrustum {
public:
    BoundingFrustum() = default;
    // BoundingFrustum(m) (0x1402289c0): everything zeroed, then setMatrix.
    explicit BoundingFrustum(const core::mat44f& viewProj) { setMatrix(viewProj); }
    // setMatrix(m) (0x140229290): matViewProj = m; invViewProj =
    // XMMatrixInverse(m) (0x14006c280, core/xm_inverse.h); the six planes
    // from m's columns, each normalised.
    void setMatrix(const core::mat44f& viewProj);
    // intersect(s) (0x140229220): false as soon as a plane's
    // ((cx·nx + cy·ny) + cz·nz) + d exceeds the radius.
    bool intersect(const core::sphere& s) const;
    // getCorners(out) (0x140228ac0): the NDC corners (−1,−1,0), (1,−1,0),
    // (1,1,0), (−1,1,0), then the same at z 1, each through invViewProj as
    // ((M2k·y + M1k·x) + M3k·z) + M4k, times 1/w.
    std::array<core::vec3f, 8> getCorners() const;

    core::mat44f matViewProj;  // 0x8
    plane4f planes[6];         // 0x48
    core::mat44f invViewProj;  // 0xa8
};

// mat44f::getScale (0x1401f9b80): the length of each of the first three
// rows, (b² + a²) + c² (row 2's elements negated first — the squares are
// the same), 0 when the sum is 0, else SQRTSS.
core::vec3f getScale(const core::mat44f& m);

// sphere::transform(m) (0x140218c00): the centre through m (row vector,
// w = 1, the binary's grouping); the radius kept when any of the scales is
// exactly 1, else times the largest scale.
core::sphere transformSphere(const core::sphere& s, const core::mat44f& m);

class GraphicsManager;

// Camera::renderCamera (0x14020f5d0) given the camera's projection (vtable
// +0x10, getPerspectiveMatrix) and view (vtable +0x18, getViewMatrix): a
// mirror camera's projection becomes XMMatrixMultiply(diag(−1, 1, 1, 1)
// (rows at 0x1404d9690, 0x1404ae820, 0x1404ae830, 0x1404af0a0), proj);
// setProjectionMatrix, setViewMatrix; frustum.setMatrix(
// XMMatrixMultiply(view, proj)).
// `camera`: what setViewMatrix(view, this) writes of it (position, near,
// far, fov); renderCamera always passes the camera.
struct ViewCameraParams {
    core::vec3f position;
    float nearPlane = 0.0f, farPlane = 0.0f, fov = 0.0f;
};
void renderCamera(GraphicsManager& graphics, core::mat44f proj, const core::mat44f& view, bool isMirror,
                  BoundingFrustum& frustum, const ViewCameraParams* camera = nullptr);

} // namespace oac::render
