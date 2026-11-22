// CDepthOfField's optical parameters (docs/functions/yebis.md, "The depth
// of field's optics"). Ported from the disassembly
// (ghidra_projects/decomp/dis_dof_optics.txt): the grouping of every float
// expression and each comparison's handling of NaN follow the instructions.

#include "yebis/depth_of_field.h"

#include "core/crt.h"

#include <cmath>
#include <cstring>

namespace oac::yebis {

namespace {

float B(std::uint32_t bits) {
    float f;
    std::memcpy(&f, &bits, 4);
    return f;
}

constexpr std::uint32_t kHalf = 0x3f000000;     // 0x1414196ec
constexpr std::uint32_t kTwo = 0x40000000;      // 0x1404a6864
constexpr std::uint32_t kOne = 0x3f800000;      // 0x1414196f0
constexpr std::uint32_t kMinusOne = 0xbf800000; // 0x1404abb9c

// PPFX::GetStopUnitFnumber(f, unit) (0x140431680): with a unit > 0, the
// f-number on the stop grid: 2^(floorf((logf(f) / logf(2) · 2) / unit +
// 0.499990463 (0x3efffeb0, 0x14051da24)) · unit · 0.5).
float stopUnitFnumber(float f, float unit) {
    if (!(0.0f < unit)) return f;
    float x = crt::logf(f) / crt::logf(B(kTwo));
    x = x * B(kTwo);
    x = x / unit;
    x = x + B(0x3efffeb0);
    float e = std::floor(x);
    e = e * unit;
    e = e * B(kHalf);
    return crt::powf(B(kTwo), e);
}

// PPFX::GPUMath_LensFocalLengthFromFov<float>(fov, diameter, focus)
// (0x14039f0a0): focus > 0 → (diameter·focus·0.5) / (tanf(fov·0.5)·focus +
// diameter·0.5); else diameter / (tanf(fov·0.5)·2).
float lensFocalLengthFromFov(float fov, float diameter, float focus) {
    if (!(focus > 0.0f)) return diameter / (crt::tanf(fov * B(kHalf)) * B(kTwo));
    const float a = (diameter * focus) * B(kHalf);
    const float t = crt::tanf(fov * B(kHalf));
    return a / (t * focus + diameter * B(kHalf));
}

} // namespace

// SetScatterIndirectBokehAberrationType (0x1403ce4c0): +0x284 the type;
// +0x288 = clamp(|a|, 2^−23 (0x34000000, 0x140513760), FLT_MAX (0x14141972c))
// · (−1 when a < 0, else 1); +0x28c b, +0x290 c, +0x294 d.
void DepthOfField::setScatterIndirectBokehAberrationType(std::int32_t type, float a, float b, float c, float d) {
    params_.i32(0x284, type);
    float sign = B(kOne);
    if (!(a > 0.0f) && 0.0f > a) sign = B(kMinusOne);
    if (!(a > 0.0f)) a = -a;
    float m;
    if (B(0x34000000) > a) {
        m = B(0x34000000);
    } else {
        m = B(0x7f7fffff);
        if (!(a > m)) m = a;
    }
    params_.f32(0x28c, b);
    params_.f32(0x288, m * sign);
    params_.f32(0x294, d);
    params_.f32(0x290, c);
}

// CPostEffect::SetMaximumApertureAdaptive's writes into the depth of field
// (0x1403c31f0).
void DepthOfField::setMaximumApertureAdaptive(float a, float b, float c) {
    params_.f32(0x390, b);
    params_.f32(0x394, a);
    params_.u8(0x39c, 0);
    params_.u64(0x3a0, 0);
    params_.u64(0x3a8, 0);
    params_.f32(0x398, c);
}

// CalculateMaximumAperture(fov, focus, diameter) (0x14042bec0). The lens
// lengths +0x398, +0x3a4, +0x3ac are fields of view converted by
// GPUMath_LensFocalLengthFromFov unless +0x39c says they are lengths.
float DepthOfField::calculateMaximumAperture(float fov, float focus, float diameter) const {
    const Bytes<0x478>& m = params_;
    float scale = m.f32(0x394);
    if (!(0.0f < scale)) return 0.0f;
    float f3 = m.f32(0x398);
    if (!(0.0f < f3)) return scale;
    const bool lengths = m.u8(0x39c) != 0;
    auto length = [&](std::size_t off) {
        return lengths ? m.f32(off) : lensFocalLengthFromFov(m.f32(off), diameter, focus);
    };
    float exponent;
    const float a0 = m.f32(0x3a0);
    if (!(0.0f < a0)) {
        exponent = m.f32(0x390);
        if (!lengths) f3 = lensFocalLengthFromFov(m.f32(0x398), diameter, focus);
    } else {
        float f7;
        float num = a0;
        const float a8 = m.f32(0x3a8);
        if (!(0.0f < a8)) {
            f3 = lensFocalLengthFromFov(m.f32(0x398), diameter, focus);
            f7 = length(0x3a4);
        } else if (a0 > m.f32(0x170)) {
            f3 = length(0x398);
            f7 = length(0x3a4);
        } else {
            scale = a0;
            num = a8;
            f3 = length(0x3a4);
            f7 = length(0x3ac);
        }
        const float l0 = crt::logf(num / scale);
        const float l1 = crt::logf(f7 / f3);
        exponent = B(kOne) - l0 / l1;
    }
    float a, d;
    if (focus > 0.0f) {
        a = (focus * diameter) * B(kHalf);
        d = crt::tanf(fov * B(kHalf)) * focus + diameter * B(kHalf);
    } else {
        d = crt::tanf(fov * B(kHalf)) * B(kTwo);
        a = diameter;
    }
    a = a / d;
    a = a / f3;
    return crt::powf(a, B(kOne) - exponent) * scale;
}

// CalculateOpticalParameters (0x14042c150): +0x3b0 the maximum aperture;
// out: the focal length (+0x180), f-number (+0x18c), aperture diameter
// (+0x184), circle of confusion (+0x19c), its ratio to the diameter
// (+0x1b0) and the factor transform (+0x1b4..+0x1c0; {1, 0, 1, 0} at
// 0x140515190 when not computed); +0x198 the f-number before limits.
// Returns 1 when the parameters are not usable.
std::int32_t DepthOfField::calculateOpticalParameters(float fov, float focus, float diameter, float aperture,
                                                      std::int32_t apertureParam, float a6, float a7, float a8,
                                                      float a9, float a10) {
    Bytes<0x478>& m = params_;
    const float maxAp = calculateMaximumAperture(m.f32(0x170), m.f32(0x188), m.f32(0x190));
    m.f32(0x3b0, maxAp);
    const float t2 = crt::tanf(fov * B(kHalf)) * B(kTwo);
    float den = t2 * B(kHalf), focal;
    if (focus > 0.0f) {
        den = den * focus;
        focal = (focus * diameter) * B(kHalf);
        den = den + diameter * B(kHalf);
    } else {
        den = den * B(kTwo);
        focal = diameter;
    }
    focal = focal / den;
    float f12 = 0.0f;
    if (a7 > 0.0f) f12 = diameter / (crt::tanf(a7 * B(kHalf)) * B(kTwo));
    // The aperture from a focus distance a8 and a9 (parameters 1 and 3).
    if (((static_cast<std::uint32_t>(apertureParam) - 1u) & 0xfffffffdu) == 0 && a8 > 0.0f && a9 != 0.0f) {
        const float absA9 = static_cast<float>(std::fabs(static_cast<double>(a9)));
        const float dist = a8 - focus;
        float s;
        if (dist > 0.0f) s = B(kOne);
        else if (0.0f > dist) s = B(kMinusOne);
        else s = 0.0f;
        float x = s * absA9;
        x = x * t2;
        x = x * (focus - focal);
        x = x * (a8 - focal);
        aperture = x / dist;
    }
    m.f32(0x198, 0.0f);
    const float unit = m.f32(0x388);
    const bool limit = m.u8(0x38c) != 0;
    float fnum = 0.0f, diam = 0.0f;
    auto byFnumber = [&] { // 0x14042c415
        if (!(fnum > 0.0f)) return;
        fnum = stopUnitFnumber(fnum, unit);
        if (limit && fnum <= maxAp) fnum = maxAp;
        diam = focal / fnum;
    };
    auto byDiameter = [&] { // 0x14042c3bd
        if (!(diam > 0.0f)) return;
        fnum = focal / diam;
        if (unit > 0.0f) {
            fnum = stopUnitFnumber(fnum, unit);
            diam = focal / fnum;
        }
        if (limit && maxAp > fnum) {
            diam = focal / maxAp;
            fnum = maxAp;
        }
    };
    switch (apertureParam) {
    case 0:
        fnum = aperture;
        byFnumber();
        break;
    case 1:
        diam = aperture;
        byDiameter();
        break;
    case 2:
        m.f32(0x198, stopUnitFnumber(aperture, unit));
        fnum = crt::powf(focal, B(kOne) - a6);
        fnum = fnum * (aperture / f12);
        fnum = fnum * crt::powf(f12, a6);
        byFnumber();
        break;
    case 3:
        diam = crt::powf(focal, a6);
        diam = diam * (aperture / f12);
        diam = diam * crt::powf(f12, B(kOne) - a6);
        byDiameter();
        break;
    default:
        break;
    }
    if (!(0.0f < m.f32(0x198))) m.f32(0x198, fnum);
    if (limit && !(m.f32(0x198) > maxAp)) m.f32(0x198, maxAp);
    bool ok = focus > 0.0f && fnum > 0.0f && diam > 0.0f && diameter > 0.0f;
    if (!ok && focus > 0.0f && diameter > 0.0f) {
        fnum = B(0x60ad78ec); // 1e20, 0x14052dd84
        diam = focal / fnum;
        ok = true;
    }
    float coc = 0.0f, ratio = 0.0f;
    float v[4] = {B(kOne), 0.0f, B(kOne), 0.0f}; // 0x140515190
    if (ok) {
        const float df = focus - focal;
        coc = (diam * focal) / df;
        ratio = coc / diameter;
        if (factorStoreOn_ == 1) {
            float x, y;
            if (factorStore_ > 0) {
                // 0.2 (0x3e4ccccd, 0x1404ada48) up to store 8, 0.4
                // (0x3ecccccd, 0x1404afebc) up to 10, else 1.
                float lim = B(kOne);
                if (factorStore_ <= 8) lim = B(0x3e4ccccd);
                else if (factorStore_ <= 10) lim = B(0x3ecccccd);
                if (a10 > 0.0f && focus > a10) {
                    float q = (a10 - focus) / a10;
                    q = q * ((diam * focal) / df);
                    q = -(q / diameter);
                    if (lim <= q) lim = q;
                }
                const float r = ratio / (lim + ratio);
                // clamped to [1e-4 (0x38d1b717, 0x1404b1f78), 0.5]
                if (B(0x38d1b717) > r) x = B(0x38d1b717);
                else if (r > B(kHalf)) x = B(kHalf);
                else x = r;
                y = B(kOne) - x;
            } else {
                float n = m.f32(0x168);
                if (a10 > 0.0f && a10 <= n) n = a10;
                x = B(kOne);
                if (n > 0.0f) {
                    float g = (n - focus) / n - B(kOne);
                    if (!(g > 0.0f)) g = -g;
                    x = B(0x477a0000) / g; // 64000, 0x14051dadc
                }
                y = x * B(kMinusOne);
            }
            v[0] = x;
            v[1] = y;
            v[2] = B(kOne) / x;
            v[3] = (y * B(kMinusOne)) / x;
        }
    }
    m.f32(0x180, focal);
    m.f32(0x18c, fnum);
    m.f32(0x184, diam);
    m.f32(0x19c, coc);
    m.f32(0x1b0, ratio);
    for (int i = 0; i < 4; ++i) m.f32(0x1b4 + 4 * i, v[i]);
    return ok ? 0 : 1;
}

// SetDepthOfFieldParameters (0x14042c730): +0x168 near, +0x16c far, +0x174
// tan(fov/2) (≤ 0 → tanf(0.392699093 (0x3ec90fdb))), +0x178/+0x17c the
// offsets, +0x170 atanf·2, +0x188 focus, +0x190 diameter, then
// CalculateOpticalParameters; +0x164 = usable and 0 < fov < π (0x40490fdb).
std::int32_t DepthOfField::setDepthOfFieldParameters(float nearZ, float farZ, float tanHalfFov, float offX,
                                                     float offY, float focus, float diameter, float aperture,
                                                     std::int32_t apertureParam, float a10, float a11, float a12,
                                                     float a13, float a14) {
    Bytes<0x478>& m = params_;
    if (tanHalfFov <= 0.0f) tanHalfFov = crt::tanf(B(0x3ec90fdb));
    m.f32(0x168, nearZ);
    m.f32(0x178, offX);
    m.f32(0x16c, farZ);
    m.f32(0x174, tanHalfFov);
    m.f32(0x17c, offY);
    const float fov = crt::atanf(tanHalfFov) * B(kTwo);
    m.f32(0x190, diameter);
    m.f32(0x170, fov);
    m.f32(0x188, focus);
    const std::int32_t r =
        calculateOpticalParameters(fov, focus, diameter, aperture, apertureParam, a10, a11, a12, a13, a14);
    m.u8(0x164, !(r != 0 || m.f32(0x170) <= 0.0f || B(0x40490fdb) <= m.f32(0x170)));
    return r;
}

// GetAiryDiscDiameterToScreenRatio(a, b) (0x14041efc0):
// ((+0x188·+0x18c) / (+0x188 − +0x180)) · (a · 2.4392 (0x401c1bda,
// 0x14052dd80)) / b / +0x190.
float DepthOfField::getAiryDiscDiameterToScreenRatio(float a, float b) const {
    const Bytes<0x478>& m = params_;
    const float k = a * B(0x401c1bda);
    float x = m.f32(0x188) * m.f32(0x18c);
    x = x / (m.f32(0x188) - m.f32(0x180));
    x = x * k;
    x = x / b;
    return x / m.f32(0x190);
}

} // namespace oac::yebis
