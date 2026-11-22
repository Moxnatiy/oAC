#pragma once

// YEBIS's colour maths (GPUMath.cpp; docs/functions/yebis.md, "The
// spectrum"): wavelength → CIE XYZ → RGB, the photopic curve, and
// COLORT4<float>::GetABGR8. The CIE tables are acs.exe's .data, read in
// memory from the user's install (acs_image.h).

#include "yebis/acs_image.h"

#include <array>
#include <cstdint>

namespace oac::yebis {

struct Colour {
    float r = 0, g = 0, b = 0, a = 0;
};

class SpectrumTables {
public:
    // The CIE 1931 colour-matching table (0x141521000: 97 × {X, Y, Z, λ},
    // 355..835 nm by 5) and the photopic luminous efficiency (0x141520d60:
    // 83 × {V, λ}, 375..785 nm). False when acs.exe does not hold them.
    bool load(const AcsImage& acs);

    // GPUMath_Wavelength_to_CIEXYZ (0x1403a0ac0): λ clamped to the table,
    // t = (λ − λ0) / 5, i = (int)floorf(t), the next entry min(i + 1, 96),
    // linear: (next − this) · (t − i) + this; alpha 0.
    Colour toXYZ(float wavelength) const;
    // GPUMath_Wavelength_to_CIEPhotopicLuminousEfficiency (0x1403a09f0):
    // the same on the photopic table (next entry min(i + 1, 82)).
    float photopic(float wavelength) const;
    // The largest r, g or b any table entry gives through the matrix
    // (FUN_1403add60, recomputed on every call: its flag at 0x141521610
    // stays 1; the result at 0x14155deec for sRGB, 0x14155defc for the
    // other matrix).
    float maxRGB(bool srgb) const;

    // GPUMath_Wavelength_to_RGB(λ, srgb, gamma, normalise, softClip,
    // softness) (0x1403a0db0); the operations in the disassembly's order.
    Colour toRGB(float wavelength, bool srgb, float gamma, bool normalise, bool softClip, float softness) const;

private:
    std::array<std::array<float, 4>, 97> xyz_{};
    std::array<std::array<float, 2>, 83> photopic_{};
};

// XYZ → linear RGB, the binary's grouping: r = ((Y·m4 + X·m0) + Z·m8) + 0,
// g = ((X·m1 + Y·m5) + Z·m9) + 0, b = ((X·m2 + Y·m6) + Z·m10) + 0.
Colour xyzToRGB(float x, float y, float z, bool srgb);

// COLORT4<float>::GetABGR8 (0x14040e950): per channel 255 from 1 up,
// (uint)(int64)(c · 255.99989 (0x437ffff9)) above 0, else 0; R in the low
// byte, A in the high.
std::uint32_t abgr8(const Colour& c);
// COLORT4<float>::GetARGB8 (0x14040eae0): the same bytes, A R G B from
// the high byte down.
std::uint32_t argb8(const Colour& c);

// MATRIXT44<float>: 16 floats, row-major (m[4·row + column]).
using Matrix44 = std::array<float, 16>;

// GPUMath_MatrixInverse<float> (0x1403cc630): Gauss–Jordan with the
// columns pivoted by magnitude; false (and `out` untouched, as the
// original leaves it) on a zero pivot.
bool matrixInverse(Matrix44& out, const Matrix44& in);
// GPUMath_MatrixChangeHandedness (0x1403a23a0): elements [0][2], [1][2],
// [2][0], [2][1], [2][3], [3][2] times −1.
void matrixChangeHandedness(Matrix44& m);
// MATRIXT44_MatrixMultiply<float> (0x1403aeea0): a·b, each element
// ((a₀b₀ + a₁b₁) + a₂b₂) + a₃b₃.
Matrix44 matrixMultiply(const Matrix44& a, const Matrix44& b);
// GPUMath_ColorMatrixSaturation (0x1403a3600): per channel weight w,
// diagonal (1 − w)·s + w, off-diagonal (0 − w)·s + w.
Matrix44 colorMatrixSaturation(float r, float g, float b, bool srgb);

} // namespace oac::yebis
