#include "render/camera.h"

#include "core/crt.h"
#include "core/transform.h"

namespace oac::render {

core::mat44f Camera::getPerspectiveMatrix(float screenAspect) const {
    const float aspect = aspectRatio == -1.0f ? screenAspect : aspectRatio;
    const float t = 1.0f / crt::tanf(fov * 0.017453292f * 0.5f);
    core::mat44f p;
    p.M11 = t / aspect; p.M12 = 0; p.M13 = 0; p.M14 = 0;
    p.M21 = 0; p.M22 = t; p.M23 = 0; p.M24 = 0;
    const float q = 1.0f / (nearPlane - farPlane);
    p.M31 = 0; p.M32 = 0; p.M33 = q * farPlane; p.M34 = -1.0f;
    p.M41 = 0; p.M42 = 0; p.M43 = nearPlane * farPlane * q; p.M44 = 0.0f;
    return p;
}

core::mat44f Camera::getViewMatrix() const {
    const core::vec3f eye{matrix.M41, matrix.M42, matrix.M43};
    const core::vec3f target{matrix.M41 - matrix.M31, matrix.M42 - matrix.M32, matrix.M43 - matrix.M33};
    return core::createLookAt(eye, target, {matrix.M21, matrix.M22, matrix.M23});
}

void Camera::rotateHeading(float angle) { matrix = core::mul(core::createFromAxisAngle({0, 1, 0}, angle), matrix); }
void Camera::rotatePitch(float angle) { matrix = core::mul(core::createFromAxisAngle({1, 0, 0}, angle), matrix); }
void Camera::rotateOnAxis(const core::vec3f& axis, float angle) {
    matrix = core::mul(core::createFromAxisAngle(axis, angle), matrix);
}

void Camera::moveForward(float d) {
    matrix.M41 = -matrix.M31 * d + matrix.M41;
    matrix.M42 = -matrix.M32 * d + matrix.M42;
    matrix.M43 = -matrix.M33 * d + matrix.M43;
}

void Camera::moveRight(float d) {
    matrix.M41 = matrix.M11 * d + matrix.M41;
    matrix.M42 = matrix.M12 * d + matrix.M42;
    matrix.M43 = matrix.M13 * d + matrix.M43;
}

void Camera::moveUpWorld(float d) { matrix.M42 = matrix.M42 + d; }

} // namespace oac::render
