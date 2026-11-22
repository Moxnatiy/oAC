#pragma once

// The engine's maths types, laid out as acs.pdb lays them out (kml):
// `vec2f`, `vec3f` (x, y, z: 0xc bytes), `vec4f`, `sphere` (center vec3f +
// radius, 0x10), `mat44f` (M11..M44 row by row, 0x40). The layout is what
// matters here: files store these types as raw bytes.

namespace oac::core {

struct vec2f {
    float x = 0, y = 0;
};

struct vec3f {
    float x = 0, y = 0, z = 0;
};

struct vec4f {
    float x = 0, y = 0, z = 0, w = 0;
};

struct sphere {
    vec3f center;
    float radius = 0;
};

// M<row><column>, stored row by row (acs.pdb: M11 at 0x0, M12 at 0x4 … M44 at 0x3c).
struct mat44f {
    float M11 = 1, M12 = 0, M13 = 0, M14 = 0;
    float M21 = 0, M22 = 1, M23 = 0, M24 = 0;
    float M31 = 0, M32 = 0, M33 = 1, M34 = 0;
    float M41 = 0, M42 = 0, M43 = 0, M44 = 1;
};

// a * b for row-major matrices used with row vectors (v' = v * M): the
// DirectXMath convention. Node::getWorldMatrix (acs.exe 0x14020e190) builds
// a node's world matrix with XMMatrixMultiply from its own matrix and the
// parent's world matrix; translation sits in M41..M43 in the kn5 data.
// Which operand is first was read from the decompiler, where the call's
// arguments are garbled — to confirm in the disassembly.
inline mat44f mul(const mat44f& a, const mat44f& b) {
    const float* x = &a.M11;
    const float* y = &b.M11;
    mat44f r;
    float* o = &r.M11;
    for (int i = 0; i < 4; ++i) {
        for (int j = 0; j < 4; ++j) {
            o[i * 4 + j] = x[i * 4 + 0] * y[0 * 4 + j] + x[i * 4 + 1] * y[1 * 4 + j] + x[i * 4 + 2] * y[2 * 4 + j] +
                           x[i * 4 + 3] * y[3 * 4 + j];
        }
    }
    return r;
}

// a * b as DirectX::XMMatrixMultiply computes it (acs.exe 0x140056cf0, the
// same code inlined in SkinnedMesh::updateBonesBuffer's lambda 0x14022b850):
// per row, packed products summed (x0·b0 + x2·b2) + (x1·b1 + x3·b3) — not
// left to right as `mul` does. Sums that differ only by operand order are
// equal bit for bit.
inline mat44f mulXM(const mat44f& a, const mat44f& b) {
    const float* x = &a.M11;
    const float* y = &b.M11;
    mat44f r;
    float* o = &r.M11;
    for (int i = 0; i < 4; ++i) {
        for (int j = 0; j < 4; ++j) {
            const float even = x[i * 4 + 0] * y[0 * 4 + j] + x[i * 4 + 2] * y[2 * 4 + j];
            const float odd = x[i * 4 + 1] * y[1 * 4 + j] + x[i * 4 + 3] * y[3 * 4 + j];
            o[i * 4 + j] = even + odd;
        }
    }
    return r;
}

// p * M with w = 1.
inline vec3f transformPoint(const vec3f& p, const mat44f& m) {
    return {p.x * m.M11 + p.y * m.M21 + p.z * m.M31 + m.M41, p.x * m.M12 + p.y * m.M22 + p.z * m.M32 + m.M42,
            p.x * m.M13 + p.y * m.M23 + p.z * m.M33 + m.M43};
}

// transform(p, m, divideW) (acs.exe 0x1400243c0): x = ((y·M21 + x·M11) +
// z·M31) + M41, y and z likewise (the same bits as transformPoint: the
// first sum only swaps its operands); with divideW, each divided by w =
// ((x·M14 + y·M24) + z·M34) + M44 (DIVSS).
inline vec3f transform(const vec3f& p, const mat44f& m, bool divideW) {
    vec3f r{p.y * m.M21 + p.x * m.M11 + p.z * m.M31 + m.M41, p.x * m.M12 + p.y * m.M22 + p.z * m.M32 + m.M42,
            p.x * m.M13 + p.y * m.M23 + p.z * m.M33 + m.M43};
    if (divideW) {
        const float w = p.x * m.M14 + p.y * m.M24 + p.z * m.M34 + m.M44;
        r = {r.x / w, r.y / w, r.z / w};
    }
    return r;
}

// v * M with w = 0.
inline vec3f transformVector(const vec3f& v, const mat44f& m) {
    return {v.x * m.M11 + v.y * m.M21 + v.z * m.M31, v.x * m.M12 + v.y * m.M22 + v.z * m.M32,
            v.x * m.M13 + v.y * m.M23 + v.z * m.M33};
}

static_assert(sizeof(vec2f) == 0x8);
static_assert(sizeof(vec3f) == 0xc);
static_assert(sizeof(vec4f) == 0x10);
static_assert(sizeof(sphere) == 0x10);
static_assert(sizeof(mat44f) == 0x40);

} // namespace oac::core
