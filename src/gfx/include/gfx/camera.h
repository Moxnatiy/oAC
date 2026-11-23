#pragma once

// The original's camera math (KunosSim Camera, ksACCamera CameraOnBoard;
// docs/functions/KunosSim.md, "Camera"). Matrices are acs.exe's: mat44f,
// row vectors (p' = p · M), right-handed, depth 0..1.

#include "core/math.h"
#include "core/transform.h"

namespace oac::gfx {

// mat44f::createLookAt (acs.exe 0x140024090): core/transform.h's.
using core::createLookAt;

// mat44f::setFromHeadingUp (0x1400602f0): row 1 = normalize(up × heading)
// (as the instructions compute it: (u.z·h.y − u.y·h.z, u.x·h.z − h.x·u.z,
// h.x·u.y − u.x·h.y)), row 2 = up, row 3 = −heading; the translation row is
// left untouched.
void setFromHeadingUp(core::mat44f& m, const core::vec3f& heading, const core::vec3f& up);

// mat44f::createTarget(eye, target) (0x14005ff50): the identity; d =
// target − eye, normalised ((x² + y²) + z², unless the root is 0 or a
// NaN); r = (d.y·0 − d.z, d.z·0 − d.x·0, d.x − d.y·0) normalised
// ((r.y² + r.x²) + r.z²); u = d × r as (r.z·d.y − d.z·r.y, r.x·d.z −
// r.z·d.x, d.x·r.y − r.x·d.y) normalised ((u.y² + u.x²) + u.z²), times −1
// when u.y < 0; setFromHeadingUp(d, u); the translation the eye. (The
// grouping of the squared lengths is the decompilation's.)
core::mat44f createTarget(const core::vec3f& eye, const core::vec3f& target);

// mat44f::createFromAxisAngle (0x1400571a0) and CarAvatar::makeBodyMatrix
// (0x1400d8ec0) live in core/transform.h (the physics uses them too).
using core::createFromAxisAngle;
using core::makeBodyMatrix;

// lerp(mat44f, mat44f, float) (0x140108600), the replay's blend between two
// frames: t == 0 → a, t == 1 → b; otherwise the rotation is the slerp of
// both matrices' quaternions (XMQuaternionRotationMatrix, each normalised,
// XMQuaternionSlerpV, XMMatrixRotationQuaternion) and the translation row
// (b − a) · t + a. The quaternion steps are DirectXMath's, written here from
// the textbook formulas — not checked bit for bit against it.
core::mat44f lerpMatrix(const core::mat44f& a, const core::mat44f& b, float t);

// The inverse of a rotation-and-translation matrix (row vectors): a viewing
// aid, not a function of the original.
core::mat44f inverseRigid(const core::mat44f& m);

// KunosSim Camera (acs.pdb, 0x210): the parts the projection and the view use.
struct Camera {
    float fov = 0.0f;          // vertical, degrees
    core::mat44f matrix;       // the camera's world matrix; row 3 = −forward, row 4 = position
    float nearPlane = 0.0f, farPlane = 0.0f;
    float aspectRatio = -1.0f; // −1: the video mode's width / height

    // Camera::getPerspectiveMatrix (0x14020ef00): t = 1 / tanf(fov · 0.017453292
    // (0x3c8ef998) · 0.5); M11 = t / aspect, M22 = t, M33 = far / (near − far),
    // M34 = −1, M43 = near · far / (near − far), M44 = 0.
    core::mat44f getPerspectiveMatrix(float screenAspect) const;
    // Camera::getViewMatrix (0x14020eff0): createLookAt(position, position −
    // row 3, row 2).
    core::mat44f getViewMatrix() const;
    // Camera::rotateHeading (0x14020f940) / rotatePitch (0x14020fa80): matrix
    // = createFromAxisAngle((0,1,0) / (1,0,0), angle) · matrix — the rotation
    // in the camera's own frame.
    void rotateHeading(float angle);
    void rotatePitch(float angle);
};

// What CameraOnBoard::update (0x1400c9ea0) needs from the focused car.
struct OnBoardInputs {
    core::mat44f bodyMatrix;       // CarAvatar::bodyMatrix (makeBodyMatrix 0x1400d8ec0)
    core::vec3f driverEyesPosition; // car.ini [GRAPHICS] DRIVEREYES
    float pitchRad = 0.0f;         // customCameraSettings pitch: car.ini [GRAPHICS] ON_BOARD_PITCH_ANGLE · 0.017453292
    float yawRad = 0.0f;           // customCameraSettings yaw
    float fov = 54.0f;             // cfg/camera_onboard.ini [MODE] FOV (54 when 0)
    float farPlane = 15000.0f;     // CameraOnBoard ctor
    bool worldAligned = false;     // cfg/camera_onboard.ini [MODE] IS_WORLD_ALIGNED
};

// The cockpit camera without its g-force offset, shake and head rotation
// (not ported — docs/research/04-benchmark.md): heading = body row 3, up =
// body row 2 (each normalised; world-aligned flattens them), position = the
// eyes through bodyMatrix, then rotateHeading(yaw), rotatePitch(pitch); near
// plane 0.05 (0x3d4ccccd).
Camera onBoardCamera(const OnBoardInputs& in);

} // namespace oac::gfx
