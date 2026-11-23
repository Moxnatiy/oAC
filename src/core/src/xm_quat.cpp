#include "core/xm_quat.h"

#include <bit>
#include <cmath>
#include <cstdint>

namespace oac::core {

namespace {

std::uint32_t bits(float f) { return std::bit_cast<std::uint32_t>(f); }
float fromBits(std::uint32_t u) { return std::bit_cast<float>(u); }

// Lane masks as the SSE compares make them; select(a, b, m) = (a & ~m) |
// (b & m) — XMVectorSelect, and the ANDPS / ANDNPS / ORPS triples.
std::uint32_t mask(bool c) { return c ? 0xffffffffu : 0u; }
float select(float a, float b, std::uint32_t m) { return fromBits((bits(a) & ~m) | (bits(b) & m)); }

constexpr std::uint32_t kNegZero = 0x80000000u; // g_XMNegativeZero 0x141417680
constexpr std::uint32_t kAbsMask = 0x7fffffffu; // g_XMAbsMask 0x1414175f0
const float kInfinity = fromBits(0x7f800000u); // g_XMInfinity 0x141417610
const float kQNaN = fromBits(0x7fc00000u);     // g_XMQNaN 0x141417600

// g_XMHalfPi 0x1415231e0, g_XMPi 0x1415231f0, g_XMTwoPi 0x141523200,
// g_XMReciprocalTwoPi 0x141523210, g_XMNoFraction 0x1414175e0.
const float kHalfPi = fromBits(0x3fc90fdbu);
const float kPi = fromBits(0x40490fdbu);
const float kTwoPi = fromBits(0x40c90fdbu);
const float kReciprocalTwoPi = fromBits(0x3e22f983u);
const float kNoFraction = fromBits(0x4b000000u);

// g_XMATanCoefficients0 0x1414176c0, g_XMATanCoefficients1 0x1414176b0.
const float kATan0[4] = {fromBits(0xbeaaaa6cu), fromBits(0x3e4cbbe5u), fromBits(0xbe117fc7u), fromBits(0x3dda3d83u)};
const float kATan1[4] = {fromBits(0xbd9a3174u), fromBits(0x3d2fc1feu), fromBits(0xbc846e02u), fromBits(0x3b3bd74au)};
// g_XMSinCoefficients0 0x1414176e0; g_XMSinCoefficients1 0x1414176d0 (only
// its x is used).
const float kSin0[4] = {fromBits(0xbe2aaaabu), fromBits(0x3c088886u), fromBits(0xb9500bf1u), fromBits(0x3638b88eu)};
const float kSin1x = fromBits(0xb2cd365bu);
// XMVectorATan2's ATan2Constants (0x1404c51c0, copied to a static on first
// use): π, π/2, π/4, 3π/4.
const float kATan2C[4] = {fromBits(0x40490fdbu), fromBits(0x3fc90fdbu), fromBits(0x3f490fdbu), fromBits(0x4016cbe4u)};

// XMVectorRound (inlined in XMVectorModAngles): add and subtract
// 2^23 with V's sign; |V| > 2^23 keeps V.
float xmRound(float v) {
    const float sMagic = fromBits((kNegZero & bits(v)) | bits(kNoFraction));
    float r1 = sMagic + v;
    r1 = r1 - sMagic;
    const std::uint32_t m = mask(fromBits(bits(v) & kAbsMask) <= kNoFraction);
    return fromBits((bits(r1) & m) ^ (bits(v) & ~m));
}

} // namespace

vec4f xmQuaternionRotationMatrix(const mat44f& m) {
    const float r00 = m.M11, r11 = m.M22, r22 = m.M33;
    // The three CMPLEPS against 0 (0x141417630): x² ≥ y², z² ≥ w²,
    // x² + y² ≥ z² + w².
    const std::uint32_t x2gey2 = mask(r11 - r00 <= 0.0f);
    const std::uint32_t z2gew2 = mask(r11 + r00 <= 0.0f);
    const std::uint32_t x2py2gez2pw2 = mask(r22 <= 0.0f);
    // XMPMMP (0x1404bc810) · r00, XMMPMP (0x1404bc820) · r11, XMMMPP
    // (0x1404bc830) · r22; ((t1 + t0) + t2) + 1 (0x141417640).
    const float pmmp[4] = {1.0f, -1.0f, -1.0f, 1.0f};
    const float mpmp[4] = {-1.0f, 1.0f, -1.0f, 1.0f};
    const float mmpp[4] = {-1.0f, -1.0f, 1.0f, 1.0f};
    float sq[4];
    for (int i = 0; i < 4; ++i) sq[i] = ((mpmp[i] * r11 + pmmp[i] * r00) + mmpp[i] * r22) + 1.0f;
    // (r01, r02, r12) + (r10, r20, r21): 4xy, 4xz, 4yz.
    const float xy = m.M12 + m.M21, xz = m.M13 + m.M31, yz = m.M23 + m.M32;
    // ((r21, r20, r10) − (r12, r02, r01)) · XMMPMP: 4xw, 4yw, 4zw.
    const float xw = (m.M32 - m.M23) * -1.0f, yw = (m.M31 - m.M13) * 1.0f, zw = (m.M21 - m.M12) * -1.0f;
    // The tensor rows; the one of the largest magnitude.
    const float t0[4] = {sq[0], xy, xz, xw};
    const float t1[4] = {xy, sq[1], yz, yw};
    const float t2[4] = {xz, yz, sq[2], zw};
    const float t3[4] = {xw, yw, zw, sq[3]};
    float r[4];
    for (int i = 0; i < 4; ++i) {
        const float a = select(t1[i], t0[i], x2gey2);
        const float b = select(t3[i], t2[i], z2gew2);
        r[i] = select(b, a, x2py2gez2pw2);
    }
    // XMVector4Length: sqrt((r0² + r2²) + (r1² + r3²)), DIVPS.
    const float len = std::sqrt((r[0] * r[0] + r[2] * r[2]) + (r[1] * r[1] + r[3] * r[3]));
    return {r[0] / len, r[1] / len, r[2] / len, r[3] / len};
}

vec4f xmQuaternionNormalize(const vec4f& q) {
    const float l2 = (q.x * q.x + q.z * q.z) + (q.y * q.y + q.w * q.w);
    const float len = std::sqrt(l2);
    const std::uint32_t notZero = mask(len != 0.0f);
    const std::uint32_t notInf = mask(kInfinity != l2);
    auto lane = [&](float v) {
        const float d = v / len;
        return fromBits((bits(d) & notZero & notInf) | (~notInf & bits(kQNaN)));
    };
    return {lane(q.x), lane(q.y), lane(q.z), lane(q.w)};
}

float xmATan(float v) {
    // sign: 1 where v > 1, else −1; 0 where |v| ≤ 1 (|v| = MAXPS(0 − v, v)).
    float sign = select(-1.0f, 1.0f, mask(1.0f < v));
    const float negV = 0.0f - v;
    const float absV = negV > v ? negV : v;
    const std::uint32_t comp = mask(absV <= 1.0f);
    sign = select(sign, 0.0f, comp);
    const float x = select(1.0f / v, v, comp);
    const float x2 = x * x;
    float r = kATan1[3] * x2;
    r = r + kATan1[2];
    r = r * x2 + kATan1[1];
    r = r * x2 + kATan1[0];
    r = r * x2 + kATan0[3];
    r = r * x2 + kATan0[2];
    r = r * x2 + kATan0[1];
    r = r * x2 + kATan0[0];
    r = r * x2 + 1.0f;
    r = r * x;
    const float result1 = kHalfPi * sign - r;
    return select(result1, r, mask(0.0f == sign));
}

float xmATan2(float y, float x) {
    const std::uint32_t valid = 0xffffffffu; // XMVectorTrueInt
    const std::uint32_t yEqualsZero = mask(0.0f == y);
    const std::uint32_t xEqualsZero = mask(0.0f == x);
    const std::uint32_t xIsPositive = mask((bits(x) & kNegZero) == 0u);
    const std::uint32_t yEqualsInfinity = mask(fromBits(bits(y) & kAbsMask) == kInfinity);
    const std::uint32_t xEqualsInfinity = mask(fromBits(bits(x) & kAbsMask) == kInfinity);
    const std::uint32_t ySign = bits(y) & kNegZero;
    const float pi = fromBits(bits(kATan2C[0]) | ySign);
    const float piOverTwo = fromBits(bits(kATan2C[1]) | ySign);
    const float piOverFour = fromBits(bits(kATan2C[2]) | ySign);
    const float threePiOverFour = fromBits(bits(kATan2C[3]) | ySign);
    const float r1 = select(pi, fromBits(ySign), xIsPositive);
    const float r2 = select(fromBits(valid), piOverTwo, xEqualsZero);
    const float r3 = select(r2, r1, yEqualsZero);
    const float r4 = select(threePiOverFour, piOverFour, xIsPositive);
    const float r5 = select(piOverTwo, r4, xEqualsInfinity);
    const float result = select(r3, r5, yEqualsInfinity);
    const std::uint32_t resultValid = mask(bits(result) == valid);
    const float r0 = xmATan(y / x);
    const float s1 = select(kATan2C[0], fromBits(kNegZero), xIsPositive);
    return select(result, r0 + s1, resultValid);
}

float xmSin(float v) {
    // XMVectorModAngles: v − round(v · 1/2π) · 2π.
    float x = v - xmRound(kReciprocalTwoPi * v) * kTwoPi;
    // Into [−π/2, π/2]: (±π − x) where |x| > π/2.
    const std::uint32_t sign = bits(x) & kNegZero;
    const float c = fromBits(bits(kPi) | sign);
    const float absx = fromBits(~sign & bits(x));
    const float rflx = c - x;
    x = select(rflx, x, mask(absx <= kHalfPi));
    const float x2 = x * x;
    float r = kSin1x * x2;
    r = r + kSin0[3];
    r = r * x2 + kSin0[2];
    r = r * x2;
    r = kSin0[1] + r;
    r = r * x2 + kSin0[0];
    r = r * x2 + 1.0f;
    return r * x;
}

vec4f xmQuaternionSlerp(const vec4f& q0, const vec4f& q1, float t) {
    // OneMinusEpsilon (0x1404c4ee0): 0x3f7fff58.
    const float oneMinusEpsilon = fromBits(0x3f7fff58u);
    // XMQuaternionDot: (x0x1 + z0z1) + (y0y1 + w0w1).
    float cosOmega = (q0.y * q1.y + q0.w * q1.w) + (q0.x * q1.x + q0.z * q1.z);
    const float sign = select(1.0f, -1.0f, mask(cosOmega < 0.0f));
    cosOmega = cosOmega * sign;
    const std::uint32_t control = mask(cosOmega < oneMinusEpsilon);
    const float sinOmega = std::sqrt(1.0f - cosOmega * cosOmega);
    const float omega = xmATan2(sinOmega, cosOmega);
    // V01 = (1 + (−t), t + 0): the splatted t shuffled, masked to x and y,
    // x negated (SignMask2 0x1404c4ef0), plus g_XMIdentityR0 0x1414176a0.
    const float v0 = fromBits(bits(t) ^ kNegZero) + 1.0f;
    const float v1 = t + 0.0f;
    float s0 = xmSin(v0 * omega) / sinOmega;
    float s1 = xmSin(v1 * omega) / sinOmega;
    s0 = select(v0, s0, control);
    s1 = select(v1, s1, control);
    const float k1 = s1 * sign;
    return {k1 * q1.x + s0 * q0.x, k1 * q1.y + s0 * q0.y, k1 * q1.z + s0 * q0.z, k1 * q1.w + s0 * q0.w};
}

mat44f xmMatrixRotationQuaternion(const vec4f& q) {
    // Q0 = q + q, Q1 = Q0 · q (lanes (x+x)·x …).
    const float x2 = q.x + q.x, y2 = q.y + q.y, z2 = q.z + q.z;
    const float xx = x2 * q.x, yy = y2 * q.y, zz = z2 * q.z;
    // R0 = (Constant1110 0x1404c4ed0 − V0) − V1, V0/V1 masked by g_XMMask3.
    const float r0x = (1.0f - yy) - zz, r0y = (1.0f - xx) - zz, r0z = (1.0f - xx) - yy;
    const float r0w = (0.0f - 0.0f) - 0.0f;
    // V0 = (2z·x, 2y·x, 2z·y), V1 = (2y, 2z, 2x)·w; R1 = V1 + V0, R2 = V0 − V1.
    const float a0 = z2 * q.x, a1 = y2 * q.x, a2 = z2 * q.y;
    const float b0 = y2 * q.w, b1 = z2 * q.w, b2 = x2 * q.w;
    const float r1x = b0 + a0, r1y = b1 + a1, r1z = b2 + a2;
    const float r2x = a0 - b0, r2y = a1 - b1, r2z = a2 - b2;
    mat44f m;
    m.M11 = r0x;
    m.M12 = r1y;
    m.M13 = r2x;
    m.M14 = r0w;
    m.M21 = r2y;
    m.M22 = r0y;
    m.M23 = r1z;
    m.M24 = r0w;
    m.M31 = r1x;
    m.M32 = r2z;
    m.M33 = r0z;
    m.M34 = r0w;
    // g_XMIdentityR3 (0x141417690).
    m.M41 = 0.0f;
    m.M42 = 0.0f;
    m.M43 = 0.0f;
    m.M44 = 1.0f;
    return m;
}

} // namespace oac::core
