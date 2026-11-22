#pragma once

// Matrix helpers shared by the physics and the graphics: the engine's own
// (kml mat44f, CarAvatar), not a generic library. Link oac_crt.

#include "core/crt.h"
#include "core/math.h"

#include <cmath>

namespace oac::core {

// The normalisation createLookAt (and mat44f::setFromHeadingUp) apply: the
// length √((y² + x²) + z²), each component divided by it; a zero length
// leaves the vector as it is.
inline vec3f normalizeOrKeep(vec3f v) {
    const float l = std::sqrt(v.y * v.y + v.x * v.x + v.z * v.z);
    if (l != 0.0f) v = {v.x / l, v.y / l, v.z / l};
    return v;
}

// mat44f::createLookAt (acs.exe 0x140024090): z = normalize(eye − target),
// x = normalize(up × z), y = z × x (normalised); rows (x.x y.x z.x 0) …,
// translation −(eye·x, eye·y, eye·z). A zero-length vector is left as is.
inline mat44f createLookAt(const vec3f& eye, const vec3f& target, const vec3f& up) {
    const vec3f z = normalizeOrKeep({eye.x - target.x, eye.y - target.y, eye.z - target.z});
    const vec3f x = normalizeOrKeep({up.y * z.z - up.z * z.y, up.z * z.x - up.x * z.z, up.x * z.y - up.y * z.x});
    const vec3f y = normalizeOrKeep({x.z * z.y - z.z * x.y, z.z * x.x - x.z * z.x, z.x * x.y - z.y * x.x});
    mat44f m;
    m.M11 = x.x; m.M12 = y.x; m.M13 = z.x; m.M14 = 0.0f;
    m.M21 = x.y; m.M22 = y.y; m.M23 = z.y; m.M24 = 0.0f;
    m.M31 = x.z; m.M32 = y.z; m.M33 = z.z; m.M34 = 0.0f;
    m.M41 = -(eye.y * x.y + eye.x * x.x + eye.z * x.z);
    m.M42 = -(eye.y * y.y + eye.x * y.x + eye.z * y.z);
    m.M43 = -(eye.y * z.y + eye.x * z.x + eye.z * z.z);
    m.M44 = 1.0f;
    return m;
}

// mat44f::createFromAxisAngle (acs.exe 0x1400571a0).
inline mat44f createFromAxisAngle(const vec3f& a, float angle) {
    const float c = crt::cosf(angle), s = crt::sinf(angle), k = 1.0f - c;
    const float yx = a.y * a.x * k, zy = a.z * a.y * k, zx = a.z * a.x * k;
    mat44f m;
    m.M11 = a.x * a.x * k + c;
    m.M22 = a.y * a.y * k + c;
    m.M33 = a.z * a.z * k + c;
    m.M12 = a.z * s + yx;
    m.M21 = yx - a.z * s;
    m.M13 = zx - a.y * s;
    m.M31 = a.y * s + zx;
    m.M32 = zy - a.x * s;
    m.M23 = a.x * s + zy;
    return m;
}

// CarAvatar::makeBodyMatrix (0x1400d8ec0): worldMatrix with its translation
// moved by graphicsOffset in the car's frame, then, when
// graphicsPitchRotation ≠ 0, body = createFromAxisAngle((1,0,0), pitch) ·
// body (the rotation is XMMatrixMultiply's left operand, in XMM0–3).
// graphicsPitchRotation = car.ini [BASIC] GRAPHICS_PITCH_ROTATION ·
// 0.017453292 (CarAvatar::initCommon).
inline mat44f makeBodyMatrix(const mat44f& w, const vec3f& o, float pitchRad = 0.0f) {
    mat44f b = w;
    b.M41 = o.y * w.M21 + o.x * w.M11 + o.z * w.M31 + w.M41;
    b.M42 = o.x * w.M12 + o.y * w.M22 + o.z * w.M32 + w.M42;
    b.M43 = o.x * w.M13 + o.y * w.M23 + o.z * w.M33 + w.M43;
    if (pitchRad != 0.0f) b = mul(createFromAxisAngle({1, 0, 0}, pitchRad), b);
    return b;
}

} // namespace oac::core
