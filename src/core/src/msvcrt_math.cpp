// msvcr120.dll's sinf, cosf, asinf and acosf — the behaviour of Microsoft's
// own DLL, which Wine's builtin reproduces bit for bit (measured on 2 700 000
// inputs, docs/research/03-car-at-rest.md, nineteenth pass). Written for this
// project from that behaviour; Wine's source (LGPL, reference/wine) was read
// as a hint only, as allowed by the maintainer 2026-10-22
// (docs/research/00-prior-art.md). Verified with tools/crt_probe against the
// bottle: every function here is identical on its 100 000 inputs.
//
// The float functions share the argument reduction of musl 1.2.5 (MIT,
// third_party/musl: __rem_pio2f, and the octant tables of sinf.c / cosf.c);
// what differs from musl is the kernels and the arcsine's rational
// approximation.

#include <cmath>
#include <cstdint>
#include <cstring>

extern "C" int oac_musl___rem_pio2f(float x, double* y); // third_party/musl

namespace oac::crt::msvc {

namespace {

std::uint32_t bitsOf(float x) {
    std::uint32_t u;
    std::memcpy(&u, &x, 4);
    return u;
}

float fromBits(std::uint32_t u) {
    float x;
    std::memcpy(&x, &u, 4);
    return x;
}

// sin on [−π/4, π/4] in double: the Taylor series to x⁹ — the coefficients
// are the doubles nearest −1/3!, 1/5!, −1/7!, 1/9! (not musl's minimax ones)
// — and below |x| < 7.8175831586122513e-03 only x · (1 − z/6). Rounded to
// float on return.
float sinKernel(double x) {
    constexpr double s1 = -0x1.5555555555555p-3; // −1/3!
    constexpr double s2 = 0x1.1111111111111p-7;  //  1/5!
    constexpr double s3 = -0x1.a01a01a01a01ap-13; // −1/7!
    constexpr double s4 = 0x1.71de3a556c734p-19; //  1/9!
    const double z = x * x;
    if (x > -7.8175831586122513e-03 && x < 7.8175831586122513e-03) return static_cast<float>(x * (1 + s1 * z));
    const double w = z * z;
    const double r = s3 + z * s4;
    const double s = z * x;
    return static_cast<float>((x + s * (s1 + z * s2)) + s * w * r);
}

// cos on [−π/4, π/4] in double: the Taylor series to x¹⁰ by Horner
// (−1/2!, 1/4!, −1/6!, 1/8!, −1/10!), below |x| < 7.8163146972656250e-03
// only 1 − z/2.
float cosKernel(double x) {
    constexpr double c0 = -0x1.0000000000000p-1;  // −1/2!
    constexpr double c1 = 0x1.5555555555555p-5;   //  1/4!
    constexpr double c2 = -0x1.6c16c16c16c17p-10; // −1/6!
    constexpr double c3 = 0x1.a01a01a01a01ap-16;  //  1/8!
    constexpr double c4 = -0x1.27e4fb7789f5cp-22; // −1/10!
    const double z = x * x;
    if (x > -7.8163146972656250e-03 && x < 7.8163146972656250e-03) return static_cast<float>(1 + c0 * z);
    return static_cast<float>(1.0 + z * (c0 + z * (c1 + z * (c2 + z * (c3 + z * c4)))));
}

// Multiples of π/2 as doubles (musl's sinf.c / cosf.c).
constexpr double k1pio2 = 1 * 1.57079632679489661923;
constexpr double k2pio2 = 2 * 1.57079632679489661923;
constexpr double k3pio2 = 3 * 1.57079632679489661923;
constexpr double k4pio2 = 4 * 1.57079632679489661923;

// The arcsine's rational approximation R(z) = z·P(z)/Q(z) in float: a
// degree-4 numerator (musl has degree 3, other coefficients).
float arcR(float z) {
    constexpr float p0 = 1.66666672e-01f, p1 = -5.11644611e-02f, p2 = -1.21124933e-02f, p3 = -3.58742251e-03f;
    constexpr float q1 = -7.56982703e-01f;
    const float p = z * (p0 + z * (p1 + z * (p2 + z * p3)));
    const float q = 1.0f + z * q1;
    return p / q;
}

constexpr float kPio2Hi = 1.5707962513e+00f; // 0x3fc90fda
constexpr float kPio2Lo = 7.5497894159e-08f; // 0x33a22168
constexpr float kPio4Hi = 0.785398125648f;

} // namespace

float sinf(float x) {
    const std::uint32_t bits = bitsOf(x);
    const bool sign = bits >> 31;
    const std::uint32_t ix = bits & 0x7fffffff;
    if (ix <= 0x3f490fda) {           // |x| ≲ π/4
        if (ix < 0x39800000) return x; // |x| < 2⁻¹²
        return sinKernel(x);
    }
    if (ix <= 0x407b53d1) {           // |x| ≲ 5π/4
        if (ix <= 0x4016cbe3) return sign ? -cosKernel(x + k1pio2) : cosKernel(x - k1pio2);
        return sinKernel(sign ? -(x + k2pio2) : -(x - k2pio2));
    }
    if (ix <= 0x40e231d5) {           // |x| ≲ 9π/4
        if (ix <= 0x40afeddf) return sign ? cosKernel(x + k3pio2) : -cosKernel(x - k3pio2);
        return sinKernel(sign ? x + k4pio2 : x - k4pio2);
    }
    if (ix >= 0x7f800000) return x - x; // ±∞, NaN (msvcr120 also sets errno for ∞)
    double y;
    const int n = oac_musl___rem_pio2f(x, &y);
    switch (n & 3) {
    case 0: return sinKernel(y);
    case 1: return cosKernel(y);
    case 2: return sinKernel(-y);
    default: return -cosKernel(y);
    }
}

float cosf(float x) {
    const std::uint32_t bits = bitsOf(x);
    const bool sign = bits >> 31;
    const std::uint32_t ix = bits & 0x7fffffff;
    if (ix <= 0x3f490fda) {
        if (ix < 0x39800000) return 1.0f;
        return cosKernel(x);
    }
    if (ix <= 0x407b53d1) {
        if (ix > 0x4016cbe3) return -cosKernel(sign ? x + k2pio2 : x - k2pio2);
        return sign ? sinKernel(x + k1pio2) : sinKernel(k1pio2 - x);
    }
    if (ix <= 0x40e231d5) {
        if (ix > 0x40afeddf) return cosKernel(sign ? x + k4pio2 : x - k4pio2);
        return sign ? sinKernel(-x - k3pio2) : sinKernel(x - k3pio2);
    }
    if (ix >= 0x7f800000) return x - x;
    double y;
    const int n = oac_musl___rem_pio2f(x, &y);
    switch (n & 3) {
    case 0: return cosKernel(y);
    case 1: return sinKernel(-y);
    case 2: return -cosKernel(y);
    default: return sinKernel(y);
    }
}

float asinf(float x) {
    const std::uint32_t hx = bitsOf(x);
    const std::uint32_t ix = hx & 0x7fffffff;
    if (ix >= 0x3f800000) {
        if (ix == 0x3f800000) return static_cast<float>(x * 1.570796326794896558e+00 + 0x1p-120f);
        if (std::isnan(x)) return x;
        return (x - x) / (x - x); // a NaN (msvcr120 also sets errno)
    }
    if (ix < 0x3f000000) { // |x| < 0.5
        if (ix < 0x39800000 && ix >= 0x00800000) return x;
        return x + x * arcR(x * x);
    }
    // 0.5 ≤ |x| < 1, in float: sqrt(z) split as f + c (f with the low 16
    // bits cleared), π/2 assembled from π/4's high part and π/2's low part.
    const float z = (1 - std::fabs(x)) * 0.5f;
    const float s = std::sqrt(z);
    const float f = fromBits(bitsOf(s) & 0xffff0000);
    const float c = (z - f * f) / (s + f);
    const float r = kPio4Hi - (2 * s * arcR(z) - (kPio2Lo - 2 * c) - (kPio4Hi - 2 * f));
    return hx >> 31 ? -r : r;
}

float acosf(float x) {
    const std::uint32_t hx = bitsOf(x);
    const std::uint32_t ix = hx & 0x7fffffff;
    if (ix >= 0x3f800000) {
        if (ix == 0x3f800000) return hx >> 31 ? static_cast<float>(3.14159265358979323846) : 0.0f;
        if (std::isnan(x)) return x;
        return (x - x) / (x - x);
    }
    if (ix < 0x3f000000) { // |x| < 0.5
        if (ix <= 0x32800000) return static_cast<float>(1.57079632679489661923); // (float)(π/2)
        return kPio2Hi - (x - (kPio2Lo - x * arcR(x * x)));
    }
    if (hx >> 31) { // x ≤ −0.5
        const float z = (1 + x) * 0.5f;
        const float s = std::sqrt(z);
        return 2 * (kPio2Hi - (s + (arcR(z) * s - kPio2Lo)));
    }
    // x ≥ 0.5: sqrt(z) split as df + c (low 12 bits cleared).
    const float z = (1 - x) * 0.5f;
    const float s = std::sqrt(z);
    const float df = fromBits(bitsOf(s) & 0xfffff000);
    const float c = (z - df * df) / (s + df);
    const float w = arcR(z) * s + c;
    return 2 * (df + w);
}

} // namespace oac::crt::msvc

// C linkage for third_party/ode: its dSin, dCos and dAcos (include/ode/
// common.h) are acs.exe's MSVCR120 sinf, cosf, acosf — dxStepBody's finite
// rotation (0x140353860) calls sinf and cosf every step.
extern "C" float oac_crt_sinf(float x) { return oac::crt::msvc::sinf(x); }
extern "C" float oac_crt_cosf(float x) { return oac::crt::msvc::cosf(x); }
extern "C" float oac_crt_acosf(float x) { return oac::crt::msvc::acosf(x); }
