#pragma once

// KunosSim Camera (acs.pdb, 0x210): the fields the projection and the view
// use, with their math (docs/functions/KunosSim.md, "Camera"). Matrices
// are acs.exe's: mat44f, row vectors (p' = p · M), right-handed, depth
// 0..1. The fields a pass reads besides these are render/camera_pass.h's
// PassCamera.

#include "core/math.h"

namespace oac::render {

struct Camera {
    float fov = 0.0f;          // 0x8: vertical, degrees
    core::mat44f matrix;       // 0xc: the camera's world matrix; row 3 = −forward, row 4 = position
    float nearPlane = 0.0f, farPlane = 0.0f; // 0x70, 0x74
    float aspectRatio = -1.0f; // 0x1a8: −1: the video mode's width / height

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
    // Camera::rotateOnAxis (0x14020f9f0): matrix = createFromAxisAngle(axis,
    // angle) · matrix — the axis as given, not normalised.
    void rotateOnAxis(const core::vec3f& axis, float angle);
    // Camera::moveForward (0x14020f0a0): position += (−row 3) · d, each
    // component (−M3i) · d + M4i.
    void moveForward(float d);
    // Camera::moveRight (0x14020f0f0): position += row 1 · d (M1i · d + M4i).
    void moveRight(float d);
    // Camera::moveUpWorld (0x14020f130): M42 += d (the world's up, not the
    // camera's).
    void moveUpWorld(float d);
};

} // namespace oac::render
