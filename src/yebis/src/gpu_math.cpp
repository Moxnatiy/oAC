#include "yebis/gpu_math.h"

#include "core/crt.h"

#include <cmath>
#include <cstring>
#include <utility>

namespace oac::yebis {

namespace {

// The two XYZ → RGB matrices GPUMath_Wavelength_to_RGB loads
// (0x1403a0e4d..0x1403a0f2b), by their bits. sRGB (the `true` branch):
constexpr float kSrgb[9] = {
    3.24047899f,   // m0  0x404f6402 (0x140515d4c)
    -0.969255984f, // m1  0xbf782129 (0x140515d90)
    0.055647999f,  // m2  0x3d63ef28 (0x140515c24)
    -1.53715003f,  // m4  0xbfc4c155 (0x140515d9c)
    1.87599099f,   // m5  0x3ff02079 (0x140515d20)
    -0.204043001f, // m6  0xbe50f0a6 (0x140515d78)
    -0.498535007f, // m8  0xbeff3ffb (0x140515d84)
    0.0415560007f, // m9  0x3d2a36a0 (0x140515c20)
    1.05731106f,   // m10 0x3f8755f8 (0x140515cb0)
};
// The other (`false`) branch:
constexpr float kOther[9] = {
    0.418434381f,    // m0  0x3ed63d08 (0x140515c84)
    -0.0911603272f,  // m1  0xbdbab244 (0x140515d70)
    0.000920926628f, // m2  0x3a716a57 (0x140515c10)
    -0.158644795f,   // m4  0xbe2273c8 (0x140515d74)
    0.252422929f,    // m5  0x3e813d94 (0x140515c6c)
    -0.00255004573f, // m6  0xbb271eab (0x140515d64)
    -0.0828454643f,  // m8  0xbda9aae2 (0x140515d6c)
    0.0157076363f,   // m9  0x3c80ad4d (0x140515c18)
    0.178642631f,    // m10 0x3e36ee18 (0x140515c54)
};

// The soft clip's luminance weights (0x1403a10ac..0x1403a10d1).
constexpr float kLumR = 0.212599993f;  // 0x3e59b3d0 (0x140515c60)
constexpr float kLumG = 0.715200007f;  // 0x3f371759 (0x140515c9c)
constexpr float kLumB = 0.0722000003f; // 0x3d93dd98 (0x140515c38)
constexpr float kInvGamma = 0.454545438f; // 0x3ee8ba2e (0x140515c88)
constexpr float kStep = 5.0f;              // 0x40a00000: nm per table entry

float positive(float v) { return v > 0.0f ? v : 0.0f; }

float clampTo(float v, float lo, float hi) {
    if (!(lo <= v)) return lo;
    return v <= hi ? v : hi;
}

} // namespace

bool SpectrumTables::load(const AcsImage& acs) {
    const std::uint8_t* x = acs.at(0x141521000, sizeof xyz_);
    const std::uint8_t* p = acs.at(0x141520d60, sizeof photopic_);
    if (!x || !p) return false;
    std::memcpy(xyz_.data(), x, sizeof xyz_);
    std::memcpy(photopic_.data(), p, sizeof photopic_);
    return true;
}

Colour xyzToRGB(float x, float y, float z, bool srgb) {
    const float* m = srgb ? kSrgb : kOther;
    Colour c;
    c.r = ((y * m[3] + x * m[0]) + z * m[6]) + 0.0f;
    c.g = ((x * m[1] + y * m[4]) + z * m[7]) + 0.0f;
    c.b = ((x * m[2] + y * m[5]) + z * m[8]) + 0.0f;
    return c;
}

Colour SpectrumTables::toXYZ(float wavelength) const {
    const float lo = xyz_[0][3], hi = xyz_[96][3];
    const float t = (clampTo(wavelength, lo, hi) - lo) / kStep;
    const int i = static_cast<int>(std::floor(t));
    const int j = i + 1 > 0x5f ? 0x60 : i + 1;
    const float f = t - static_cast<float>(i);
    Colour c;
    c.r = (xyz_[j][0] - xyz_[i][0]) * f + xyz_[i][0];
    c.g = (xyz_[j][1] - xyz_[i][1]) * f + xyz_[i][1];
    c.b = (xyz_[j][2] - xyz_[i][2]) * f + xyz_[i][2];
    return c;
}

float SpectrumTables::photopic(float wavelength) const {
    const float lo = photopic_[0][1], hi = photopic_[82][1];
    const float t = (clampTo(wavelength, lo, hi) - lo) / kStep;
    const int i = static_cast<int>(std::floor(t));
    const int j = i + 1 > 0x51 ? 0x52 : i + 1;
    return (photopic_[j][0] - photopic_[i][0]) * (t - static_cast<float>(i)) + photopic_[i][0];
}

float SpectrumTables::maxRGB(bool srgb) const {
    // Starts from −FLT_MAX (the 16 bytes at 0x140515e40).
    float r = -3.40282347e+38f, g = r, b = r;
    for (const auto& e : xyz_) {
        const Colour c = xyzToRGB(e[0], e[1], e[2], srgb);
        if (c.r > r) r = c.r;
        if (c.g > g) g = c.g;
        if (c.b > b) b = c.b;
    }
    float m = r > g ? r : g;
    return m > b ? m : b;
}

Colour SpectrumTables::toRGB(float wavelength, bool srgb, float gamma, bool normalise, bool softClip,
                             float softness) const {
    const Colour xyz = toXYZ(wavelength);
    Colour c = xyzToRGB(xyz.r, xyz.g, xyz.b, srgb);
    c.a = 0.0f;
    if (!(gamma == 1.0f)) { // UCOMISS: a gamma other than 1 forces both
        normalise = true;
        softClip = true;
    }
    const float maxV = maxRGB(srgb);
    if (normalise) {
        const float k = 1.0f / maxV;
        c.r = k * c.r;
        c.g = k * c.g;
        c.b = k * c.b;
        c.a = k * c.a;
    }
    float s = softness;
    if (softness > 0.0f) s = ((positive(c.g) * kLumG + positive(c.r) * kLumR) + positive(c.b) * kLumB) * softness;
    if (softClip) {
        if (s > 0.0f) {
            const float e0 = crt::expf(0.0f / s);
            const float r0 = c.r;
            float r = crt::logf(crt::expf(r0 / s) + e0) * s;
            const float g = crt::logf(crt::expf(c.g / s) + e0) * s;
            const float b = crt::logf(crt::expf(c.b / s) + e0) * s;
            if (r < r0 || !(maxV >= r)) r = positive(r0);
            c.r = r;
            c.g = (g < c.g || !(maxV >= g)) ? positive(c.g) : g;
            c.b = (b < c.b || !(maxV >= b)) ? positive(c.b) : b;
        } else {
            c = {positive(c.r), positive(c.g), positive(c.b), positive(c.a)};
        }
    }
    c.a = photopic(wavelength);
    if (!(gamma == 1.0f)) {
        float* ch[4] = {&c.r, &c.g, &c.b, &c.a};
        for (float* v : ch)
            if (*v > 0.0f) *v = crt::powf(*v, kInvGamma);
    }
    return c;
}

namespace {

std::uint32_t colourByte(float v) {
    constexpr float kToByte = 255.999893f; // 0x437ffff9
    if (!(v < 1.0f)) return 0xff;
    return v > 0.0f ? static_cast<std::uint32_t>(static_cast<std::int64_t>(v * kToByte)) : 0;
}

} // namespace

std::uint32_t abgr8(const Colour& c) {
    return colourByte(c.r) | colourByte(c.g) << 8 | colourByte(c.b) << 16 | colourByte(c.a) << 24;
}

std::uint32_t argb8(const Colour& c) {
    return colourByte(c.b) | colourByte(c.g) << 8 | colourByte(c.r) << 16 | colourByte(c.a) << 24;
}

// The inverse (0x1403cc630, scalar: 2 DIVSS, 16 MULSS, 8 SUBSS; the
// magnitudes compared as float(fabs(double))). `p` permutes the columns;
// step k picks, among p[k..3], the first column with the largest |a[k][p]|
// (strict <), stops on a zero pivot, swaps, scales column c = p[k] by
// 1/a[k][c] (a's rows ≥ k, every row of the identity it builds), then
// eliminates each other column d with g = a[k][d]/a[k][c]: x − g·y. The
// result's [r][i] is the built matrix's [r][p[i]].
bool matrixInverse(Matrix44& out, const Matrix44& in) {
    Matrix44 a = in;
    Matrix44 inv{};
    inv[0] = inv[5] = inv[10] = inv[15] = 1.0f;
    int p[4] = {0, 1, 2, 3};
    auto mag = [](float v) { return static_cast<float>(std::fabs(static_cast<double>(v))); };
    for (int k = 0; k < 4; ++k) {
        int best = k;
        for (int j = k + 1; j < 4; ++j)
            if (mag(a[static_cast<std::size_t>(4 * k + p[best])]) < mag(a[static_cast<std::size_t>(4 * k + p[j])]))
                best = j;
        if (a[static_cast<std::size_t>(4 * k + p[best])] == 0.0f) return false;
        std::swap(p[k], p[best]);
        const int c = p[k];
        const float f = 1.0f / a[static_cast<std::size_t>(4 * k + c)];
        for (int r = 0; r < 4; ++r) {
            if (k < r + 1) a[static_cast<std::size_t>(4 * r + c)] = f * a[static_cast<std::size_t>(4 * r + c)];
            inv[static_cast<std::size_t>(4 * r + c)] = f * inv[static_cast<std::size_t>(4 * r + c)];
        }
        for (int j = 0; j < 4; ++j) {
            if (j == k) continue;
            const int d = p[j];
            const float g = a[static_cast<std::size_t>(4 * k + d)] / a[static_cast<std::size_t>(4 * k + c)];
            for (int r = 0; r < 4; ++r) {
                const std::size_t rd = static_cast<std::size_t>(4 * r + d), rc = static_cast<std::size_t>(4 * r + c);
                if (k < r + 1) a[rd] = a[rd] - g * a[rc];
                inv[rd] = inv[rd] - g * inv[rc];
            }
        }
    }
    for (int r = 0; r < 4; ++r)
        for (int i = 0; i < 4; ++i)
            out[static_cast<std::size_t>(4 * r + i)] = inv[static_cast<std::size_t>(4 * r + p[i])];
    return true;
}

void matrixChangeHandedness(Matrix44& m) {
    constexpr float kMinusOne = -1.0f; // 0xbf800000
    for (std::size_t i : {2u, 6u, 8u, 9u, 11u, 14u}) m[i] = m[i] * kMinusOne;
}

Matrix44 matrixMultiply(const Matrix44& a, const Matrix44& b) {
    Matrix44 o{};
    for (std::size_t r = 0; r < 4; ++r)
        for (std::size_t c = 0; c < 4; ++c) {
            float s = b[c] * a[4 * r];
            s = s + b[4 + c] * a[4 * r + 1];
            s = s + b[8 + c] * a[4 * r + 2];
            s = s + b[12 + c] * a[4 * r + 3];
            o[4 * r + c] = s;
        }
    return o;
}

Matrix44 colorMatrixSaturation(float r, float g, float b, bool srgb) {
    auto f = [](std::uint32_t bits) {
        float v;
        std::memcpy(&v, &bits, 4);
        return v;
    };
    // The weights: 0x3e59b3d0, 0x3f371759, 0x3d93dd98; with srgb
    // 0x3e990abb, 0x3f162c13, 0x3dea747e.
    const float wr = srgb ? f(0x3e990abb) : f(0x3e59b3d0);
    const float wg = srgb ? f(0x3f162c13) : f(0x3f371759);
    const float wb = srgb ? f(0x3dea747e) : f(0x3d93dd98);
    Matrix44 m{};
    const float r0 = (0.0f - wr) * r + wr, g0 = (0.0f - wg) * g + wg, b0 = (0.0f - wb) * b + wb;
    m[0] = (1.0f - wr) * r + wr;
    m[1] = r0;
    m[2] = r0;
    m[4] = g0;
    m[5] = (1.0f - wg) * g + wg;
    m[6] = g0;
    m[8] = b0;
    m[9] = b0;
    m[10] = (1.0f - wb) * b + wb;
    m[15] = 1.0f;
    return m;
}

} // namespace oac::yebis
