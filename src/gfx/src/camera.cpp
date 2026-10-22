#include "gfx/camera.h"

#include "core/crt.h"

#include <cmath>

namespace oac::gfx {

namespace {

core::vec3f normalizeOrKeep(core::vec3f v) {
    const float l = std::sqrt(v.y * v.y + v.x * v.x + v.z * v.z);
    if (l != 0.0f) v = {v.x / l, v.y / l, v.z / l};
    return v;
}

} // namespace

core::mat44f createLookAt(const core::vec3f& eye, const core::vec3f& target, const core::vec3f& up) {
    const core::vec3f z = normalizeOrKeep({eye.x - target.x, eye.y - target.y, eye.z - target.z});
    const core::vec3f x = normalizeOrKeep({up.y * z.z - up.z * z.y, up.z * z.x - up.x * z.z, up.x * z.y - up.y * z.x});
    const core::vec3f y = normalizeOrKeep({x.z * z.y - z.z * x.y, z.z * x.x - x.z * z.x, z.x * x.y - z.y * x.x});
    core::mat44f m;
    m.M11 = x.x; m.M12 = y.x; m.M13 = z.x; m.M14 = 0.0f;
    m.M21 = x.y; m.M22 = y.y; m.M23 = z.y; m.M24 = 0.0f;
    m.M31 = x.z; m.M32 = y.z; m.M33 = z.z; m.M34 = 0.0f;
    m.M41 = -(eye.y * x.y + eye.x * x.x + eye.z * x.z);
    m.M42 = -(eye.y * y.y + eye.x * y.x + eye.z * y.z);
    m.M43 = -(eye.y * z.y + eye.x * z.x + eye.z * z.z);
    m.M44 = 1.0f;
    return m;
}

void setFromHeadingUp(core::mat44f& m, const core::vec3f& h, const core::vec3f& u) {
    const core::vec3f r = normalizeOrKeep({u.z * h.y - u.y * h.z, u.x * h.z - h.x * u.z, h.x * u.y - u.x * h.y});
    m.M11 = r.x; m.M12 = r.y; m.M13 = r.z;
    m.M21 = u.x; m.M22 = u.y; m.M23 = u.z;
    m.M31 = -h.x; m.M32 = -h.y; m.M33 = -h.z;
}

core::mat44f createFromAxisAngle(const core::vec3f& a, float angle) {
    const float c = crt::cosf(angle), s = crt::sinf(angle), k = 1.0f - c;
    const float yx = a.y * a.x * k, zy = a.z * a.y * k, zx = a.z * a.x * k;
    core::mat44f m;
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
    return createLookAt(eye, target, {matrix.M21, matrix.M22, matrix.M23});
}

void Camera::rotateHeading(float angle) { matrix = core::mul(createFromAxisAngle({0, 1, 0}, angle), matrix); }
void Camera::rotatePitch(float angle) { matrix = core::mul(createFromAxisAngle({1, 0, 0}, angle), matrix); }

core::mat44f makeBodyMatrix(const core::mat44f& w, const core::vec3f& o, float pitchRad) {
    core::mat44f b = w;
    b.M41 = o.y * w.M21 + o.x * w.M11 + o.z * w.M31 + w.M41;
    b.M42 = o.x * w.M12 + o.y * w.M22 + o.z * w.M32 + w.M42;
    b.M43 = o.x * w.M13 + o.y * w.M23 + o.z * w.M33 + w.M43;
    // graphicsPitchRotation ≠ 0: body = createFromAxisAngle((1,0,0), pitch) ·
    // body (the rotation is XMMatrixMultiply's left operand, in XMM0–3).
    if (pitchRad != 0.0f) b = core::mul(createFromAxisAngle({1, 0, 0}, pitchRad), b);
    return b;
}

Camera onBoardCamera(const OnBoardInputs& in) {
    const core::mat44f& b = in.bodyMatrix;
    // heading = −(−body row 3) (the sign flip, then · −1.0f at 0x1404abb9c),
    // up = body row 2, each normalised.
    core::vec3f h = normalizeOrKeep({b.M31, b.M32, b.M33});
    core::vec3f u = normalizeOrKeep({b.M21, b.M22, b.M23});
    if (in.worldAligned) {
        h = normalizeOrKeep({h.x, 0.0f, h.z});
        u = {0.0f, 1.0f, 0.0f};
    }
    Camera cam;
    setFromHeadingUp(cam.matrix, h, u);
    cam.fov = in.fov;
    cam.farPlane = in.farPlane;
    cam.nearPlane = 0.05f;
    // The eyes in world space: driverEyesPosition · bodyMatrix.
    const core::vec3f& e = in.driverEyesPosition;
    cam.matrix.M41 = e.y * b.M21 + e.x * b.M11 + e.z * b.M31 + b.M41;
    cam.matrix.M42 = e.x * b.M12 + e.y * b.M22 + e.z * b.M32 + b.M42;
    cam.matrix.M43 = e.x * b.M13 + e.y * b.M23 + e.z * b.M33 + b.M43;
    // lookLeftRight (0x1400c9b80): heading by yaw (+ the head rotation, 0
    // here), then pitch.
    cam.rotateHeading(in.yawRad);
    cam.rotatePitch(in.pitchRad);
    return cam;
}

namespace {

struct Quat {
    float x, y, z, w;
};

// The rotation of a row-vector matrix as a unit quaternion.
Quat toQuat(const core::mat44f& m) {
    // The column-vector matrix is the transpose: c_ij = M_ji.
    const float c00 = m.M11, c01 = m.M21, c02 = m.M31;
    const float c10 = m.M12, c11 = m.M22, c12 = m.M32;
    const float c20 = m.M13, c21 = m.M23, c22 = m.M33;
    Quat q;
    const float tr = c00 + c11 + c22;
    if (tr > 0.0f) {
        const float s = std::sqrt(tr + 1.0f) * 2.0f;
        q = {(c21 - c12) / s, (c02 - c20) / s, (c10 - c01) / s, 0.25f * s};
    } else if (c00 > c11 && c00 > c22) {
        const float s = std::sqrt(1.0f + c00 - c11 - c22) * 2.0f;
        q = {0.25f * s, (c01 + c10) / s, (c02 + c20) / s, (c21 - c12) / s};
    } else if (c11 > c22) {
        const float s = std::sqrt(1.0f + c11 - c00 - c22) * 2.0f;
        q = {(c01 + c10) / s, 0.25f * s, (c12 + c21) / s, (c02 - c20) / s};
    } else {
        const float s = std::sqrt(1.0f + c22 - c00 - c11) * 2.0f;
        q = {(c02 + c20) / s, (c12 + c21) / s, 0.25f * s, (c10 - c01) / s};
    }
    const float l = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    return {q.x / l, q.y / l, q.z / l, q.w / l};
}

// The shortest-arc slerp (a near-parallel pair falls back to a linear blend).
Quat slerp(Quat a, Quat b, float t) {
    float c = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
    if (c < 0.0f) {
        b = {-b.x, -b.y, -b.z, -b.w};
        c = -c;
    }
    float wa = 1.0f - t, wb = t;
    if (c < 0.9999f) {
        const float omega = std::acos(c);
        const float s = std::sin(omega);
        wa = std::sin((1.0f - t) * omega) / s;
        wb = std::sin(t * omega) / s;
    }
    Quat q{a.x * wa + b.x * wb, a.y * wa + b.y * wb, a.z * wa + b.z * wb, a.w * wa + b.w * wb};
    const float l = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    return {q.x / l, q.y / l, q.z / l, q.w / l};
}

} // namespace

core::mat44f lerpMatrix(const core::mat44f& a, const core::mat44f& b, float t) {
    if (t == 0.0f) return a;
    if (t == 1.0f) return b;
    const Quat q = slerp(toQuat(a), toQuat(b), t);
    const float xx = q.x * q.x, yy = q.y * q.y, zz = q.z * q.z;
    const float xy = q.x * q.y, xz = q.x * q.z, yz = q.y * q.z, wx = q.w * q.x, wy = q.w * q.y, wz = q.w * q.z;
    core::mat44f m;
    // Row-vector layout: row i is the image of axis i (the column matrix's transpose).
    m.M11 = 1.0f - 2.0f * (yy + zz); m.M12 = 2.0f * (xy + wz);        m.M13 = 2.0f * (xz - wy);
    m.M21 = 2.0f * (xy - wz);        m.M22 = 1.0f - 2.0f * (xx + zz); m.M23 = 2.0f * (yz + wx);
    m.M31 = 2.0f * (xz + wy);        m.M32 = 2.0f * (yz - wx);        m.M33 = 1.0f - 2.0f * (xx + yy);
    m.M41 = (b.M41 - a.M41) * t + a.M41;
    m.M42 = (b.M42 - a.M42) * t + a.M42;
    m.M43 = (b.M43 - a.M43) * t + a.M43;
    m.M44 = (b.M44 - a.M44) * t + a.M44;
    return m;
}

core::mat44f inverseRigid(const core::mat44f& m) {
    core::mat44f r;
    r.M11 = m.M11; r.M12 = m.M21; r.M13 = m.M31;
    r.M21 = m.M12; r.M22 = m.M22; r.M23 = m.M32;
    r.M31 = m.M13; r.M32 = m.M23; r.M33 = m.M33;
    r.M41 = -(m.M41 * r.M11 + m.M42 * r.M21 + m.M43 * r.M31);
    r.M42 = -(m.M41 * r.M12 + m.M42 * r.M22 + m.M43 * r.M32);
    r.M43 = -(m.M41 * r.M13 + m.M42 * r.M23 + m.M43 * r.M33);
    return r;
}

} // namespace oac::gfx
