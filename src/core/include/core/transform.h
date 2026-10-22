#pragma once

// Matrix helpers shared by the physics and the graphics: the engine's own
// (kml mat44f, CarAvatar), not a generic library. Link oac_crt.

#include "core/crt.h"
#include "core/math.h"

namespace oac::core {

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
