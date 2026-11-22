// CPostEffect's parameter setters Kunos calls after Initialize
// (CameraForwardYebis; docs/functions/yebis.md, "The case setters"). Each
// is reached through its IPfxBaseContext wrapper, which only forwards (but
// SetGlareGenerationRangeScale 0x14039d340, SetGlareBloomLuminanceGamma
// 0x14039d360 and GetAutoExposureAdjusted 0x14039bf00, which touch the
// object themselves).

#include "yebis/post_effect.h"

#include "yebis/gpu_math.h"

#include <cstring>

namespace oac::yebis {

namespace {

float B(std::uint32_t bits) {
    float f;
    std::memcpy(&f, &bits, 4);
    return f;
}

constexpr std::size_t kCamera = 0x55c;        // MATRIXT44 camera (the view's inverse)
constexpr std::size_t kCameraInverse = 0x59c; // MATRIXT44 its inverse

Matrix44 readMatrix(const PostEffectImage& m, std::size_t off) {
    Matrix44 r;
    for (std::size_t i = 0; i < 16; ++i) r[i] = m.f32(off + 4 * i);
    return r;
}

void writeMatrix(PostEffectImage& m, std::size_t off, const Matrix44& r) {
    for (std::size_t i = 0; i < 16; ++i) m.f32(off + 4 * i, r[i]);
}

void writeIdentity(PostEffectImage& m, std::size_t off) {
    for (std::size_t i = 0; i < 16; ++i) m.f32(off + 4 * i, (i % 5) == 0 ? 1.0f : 0.0f);
}

} // namespace

// SetDepthFactorRangeFloatOptimizeEnable (0x1403c49a0): +0x6c9 = 1, +0x72c,
// the depth of field's +0x1ac.
bool PostEffect::setDepthFactorRangeFloatOptimizeEnable(bool on) {
    img_.u8(0x6c9, 1);
    img_.u8(0x72c, on);
    if (!d_.dof128) return false;
    dof_.params().u8(0x1ac, on);
    return true;
}

// SetApertureAiryDiscEnable (0x1403c46c0): +0x9ad, only with the init flag
// (+0x12a).
bool PostEffect::setApertureAiryDiscEnable(bool on) {
    if (img_.u8(0x12a) == 0) {
        img_.u8(0x9ad, 0);
        return false;
    }
    img_.u8(0x9ad, on);
    return true;
}

// SetRenderSceneCameraMatrix (0x1403c2040): +0x6c9 = 1; the matrix copied
// (MATRIXT44::Set 0x1403ce370) to +0x55c, its handedness changed unless
// right-handed, its inverse to +0x59c; no matrix → both identity.
bool PostEffect::setRenderSceneCameraMatrix(const float* in, bool rightHanded) {
    img_.u8(0x6c9, 1);
    if (!in) {
        writeIdentity(img_, kCamera);
        writeIdentity(img_, kCameraInverse);
        return true;
    }
    Matrix44 c;
    std::memcpy(c.data(), in, sizeof c);
    if (!rightHanded) matrixChangeHandedness(c);
    writeMatrix(img_, kCamera, c);
    Matrix44 inv;
    if (!matrixInverse(inv, c)) return refuse("SetRenderSceneCameraMatrix: a singular matrix (the original copies an uninitialised stack)");
    writeMatrix(img_, kCameraInverse, inv);
    return true;
}

// SetRenderSceneViewMatrix (0x1403c2190): +0x6c9 = 1; the view's inverse
// to +0x55c, its handedness changed unless right-handed, the inverse of
// that to +0x59c; no matrix → both identity.
bool PostEffect::setRenderSceneViewMatrix(const float* in, bool rightHanded) {
    img_.u8(0x6c9, 1);
    if (!in) {
        writeIdentity(img_, kCamera);
        writeIdentity(img_, kCameraInverse);
        return true;
    }
    Matrix44 v, c;
    std::memcpy(v.data(), in, sizeof v);
    if (!matrixInverse(c, v)) return refuse("SetRenderSceneViewMatrix: a singular matrix (the original copies an uninitialised stack)");
    if (!rightHanded) matrixChangeHandedness(c);
    writeMatrix(img_, kCamera, c);
    Matrix44 inv;
    if (!matrixInverse(inv, c)) return refuse("SetRenderSceneViewMatrix: a singular matrix (the original copies an uninitialised stack)");
    writeMatrix(img_, kCameraInverse, inv);
    return true;
}

// The auto-exposure setters walk the views (+0x2dc; −1 the active one
// +0x1c0, 0x7fffffff every one); a view without its luminance query
// (+0x60) reports a failure.
namespace {
template <class F>
bool eachExposureView(std::int32_t view, std::int32_t views, std::int32_t active, std::size_t queries, F f) {
    if (view != 0x7fffffff && view == -1) view = active;
    bool ok = true;
    for (std::int32_t i = 0; i < views; ++i) {
        if (i != view && view != 0x7fffffff) continue;
        const std::int32_t v = i == -1 ? active : i;
        const bool hasQuery = static_cast<std::size_t>(v) < queries;
        f(static_cast<std::size_t>(v), hasQuery);
        if (!hasQuery) ok = false;
    }
    return ok;
}
} // namespace

// SetAutoExposureEnable (0x1403c86e0): +0x00, 0 without the query.
bool PostEffect::setAutoExposureEnable(std::int32_t view, bool on) {
    return eachExposureView(view, img_.i32(0x2dc), img_.i32(0x1c0), sceneLuminance_.size(),
                            [&](std::size_t v, bool q) { aeParams_[v].u8(0x0, q ? on : 0); });
}

// GetAutoExposureAdjusted (0x14039bf00): the view's +0x54.
float PostEffect::getAutoExposureAdjusted(std::int32_t view) const {
    if (view == -1) view = img_.i32(0x1c0);
    return aeParams_[static_cast<std::size_t>(view)].f32(0x54);
}

// SetAutoExposureDelay (0x1403c8b80): +0x20 the delay, +0x1c the mode.
bool PostEffect::setAutoExposureDelay(std::int32_t view, std::int32_t mode, float delay) {
    return eachExposureView(view, img_.i32(0x2dc), img_.i32(0x1c0), sceneLuminance_.size(),
                            [&](std::size_t v, bool) {
                                aeParams_[v].f32(0x20, delay);
                                aeParams_[v].i32(0x1c, mode);
                            });
}

// SetAutoExposureRange (0x1403c8a20): lo ≤ hi, else E_INVALIDARG and
// nothing written; +0x24, +0x28.
bool PostEffect::setAutoExposureRange(std::int32_t view, float lo, float hi) {
    if (!(lo <= hi)) return false;
    return eachExposureView(view, img_.i32(0x2dc), img_.i32(0x1c0), sceneLuminance_.size(),
                            [&](std::size_t v, bool) {
                                aeParams_[v].f32(0x24, lo);
                                aeParams_[v].f32(0x28, hi);
                            });
}

// SetAutoExposureMeteringArea (0x1403c8c20): a negative size moves the
// origin back; the area kept inside [0, 1]; +0x0c w, +0x10 h, +0x14 x,
// +0x18 y.
bool PostEffect::setAutoExposureMeteringArea(std::int32_t view, float w, float h, float x, float y) {
    const float kOne = B(0x3f800000);
    if (w < 0.0f) {
        x = x + w;
        w = w * B(0xbf800000);
    }
    if (h < 0.0f) {
        y = y + h;
        h = h * B(0xbf800000);
    }
    if (w + x < 0.0f) x = x - (w + x);
    if (h + y < 0.0f) y = y - (h + y);
    if (x < 0.0f) {
        w = w + x;
        x = 0.0f;
    }
    if (y < 0.0f) {
        h = h + y;
        y = 0.0f;
    }
    if (kOne <= x) x = 1.0f;
    if (kOne <= y) y = 1.0f;
    float t = w + x;
    if (kOne < t) w = w - (t - kOne);
    t = h + y;
    if (kOne < t) h = h - (t - kOne);
    return eachExposureView(view, img_.i32(0x2dc), img_.i32(0x1c0), sceneLuminance_.size(),
                            [&](std::size_t v, bool) {
                                aeParams_[v].f32(0xc, w);
                                aeParams_[v].f32(0x10, h);
                                aeParams_[v].f32(0x14, x);
                                aeParams_[v].f32(0x18, y);
                            });
}

// SetAutoExposureMiddleGray (0x1403c8ac0): 0 < gray < 1, else E_INVALIDARG
// and nothing written; +0x04, +0x08.
bool PostEffect::setAutoExposureMiddleGray(std::int32_t view, float gray, float b) {
    if (!(0.0f < gray && gray < B(0x3f800000))) return false;
    return eachExposureView(view, img_.i32(0x2dc), img_.i32(0x1c0), sceneLuminance_.size(),
                            [&](std::size_t v, bool) {
                                aeParams_[v].f32(0x4, gray);
                                aeParams_[v].f32(0x8, b);
                            });
}

// SetTonemapViewportScale (0x1403c6f70): a zero scale is 1; +0x42c,
// +0x430, +0x434, +0x438.
bool PostEffect::setTonemapViewportScale(float sx, float sy, float ox, float oy) {
    if (sx == 0.0f) sx = B(0x3f800000);
    if (sy == 0.0f) sy = B(0x3f800000);
    img_.f32(0x42c, sx);
    img_.f32(0x430, sy);
    img_.f32(0x438, oy);
    img_.f32(0x434, ox);
    return true;
}

// SetHeatShimmerParticleEnable (0x1403c49d0): +0x6c9 = 1; +0xa40, only
// with the init flag (+0x133).
bool PostEffect::setHeatShimmerParticleEnable(bool on) {
    img_.u8(0x6c9, 1);
    if (img_.u8(0x133) == 0) {
        img_.u8(0xa40, 0);
        return false;
    }
    img_.u8(0xa40, on);
    return true;
}

// SetDepthOfFieldEnable (0x1403c3130): +0x930, only with a depth of field
// (+0x128).
bool PostEffect::setDepthOfFieldEnable(bool on) {
    if (img_.u8(0x128) == 0) {
        img_.u8(0x930, 0);
        return false;
    }
    img_.u8(0x930, on);
    return true;
}

// SetLightShaftEnable (0x1403c28f0): the glare's, then +0x671 = the
// glare's +0x1b0.
bool PostEffect::setLightShaftEnable(bool on) {
    const bool ok = glare_.setLightShaftEnable(on);
    img_.u8(0x671, glare_.lightShaft());
    return ok;
}

// SetChromaticAberrationEnable (0x1403c4620): +0x990, only with the init
// flag (+0x138); the second argument is not read.
bool PostEffect::setChromaticAberrationEnable(bool on, bool) {
    if (img_.u8(0x138) == 0) {
        img_.u8(0x990, 0);
        return false;
    }
    img_.u8(0x990, on);
    return true;
}

// SetFeedbackEnable (0x1403c5370): +0x931, only with the init flag (+0x134).
bool PostEffect::setFeedbackEnable(bool on) {
    if (img_.u8(0x134) == 0) {
        img_.u8(0x931, 0);
        return false;
    }
    img_.u8(0x931, on);
    return true;
}

// SetGlareShape(EPFX_GLARESHAPE) (0x1403c26e0): +0xb18.
bool PostEffect::setGlareShape(std::int32_t shape) {
    img_.i32(0xb18, shape);
    return true;
}

// The glare's own fields: SetGlareGhostConcentricDistortion (0x1403c2ae0,
// +0x198), SetGlareBloomFilterThreshold (0x1403cb530, +0x310),
// SetGlareBloomGaussianRadiusScale (0x1403cb4f0, +0x314),
// SetGlareStarLengthFovDependence (0x1403cb4b0, +0x1a4),
// SetGlareAnamorphicLensFlareEnable (0x1403c2a60, +0x16c).
bool PostEffect::setGlareGhostConcentricDistortion(float v) {
    glare_.setGhostConcentricDistortion(v);
    return true;
}
bool PostEffect::setGlareBloomFilterThreshold(float v) {
    glare_.setBloomFilterThreshold(v);
    return true;
}
bool PostEffect::setGlareBloomGaussianRadiusScale(float v) {
    glare_.setBloomGaussianRadiusScale(v);
    return true;
}
bool PostEffect::setGlareStarLengthFovDependence(float v) {
    glare_.setStarLengthFovDependence(v);
    return true;
}
bool PostEffect::setGlareAnamorphicLensFlareEnable(bool on) {
    glare_.setAnamorphicLensFlareEnable(on);
    return true;
}

// IPfxBaseContext::SetGlareBloomLuminanceGamma (0x14039d360): +0xb7c.
bool PostEffect::setGlareBloomLuminanceGamma(float v) {
    img_.f32(0xb7c, v);
    return true;
}

// IPfxBaseContext::SetGlareGenerationRangeScale (0x14039d340): +0xb78.
bool PostEffect::setGlareGenerationRangeScale(float v) {
    img_.f32(0xb78, v);
    return true;
}

// SetGlareBloomNumLevels (0x1403cb3b0): 1..the param's levels (+0xc8),
// else the param's, into the glare's +0x2e8.
bool PostEffect::setGlareBloomNumLevels(std::int32_t n) {
    glare_.setBloomNumLevels(n);
    return true;
}

// SetGlareStarFilterThreshold (0x1403cb570): clamped to [1e-5
// (0x3727c5ac), 0.9999 (0x3f7ff972)], into the glare's +0x318.
bool PostEffect::setGlareStarFilterThreshold(float v) {
    float r;
    if (!(B(0x3727c5ac) <= v)) r = B(0x3727c5ac);
    else if (!(v <= B(0x3f7ff972))) r = B(0x3f7ff972);
    else r = v;
    glare_.setStarFilterThreshold(r);
    return true;
}

// SetGlareStarSoftness (0x1403cb460): v > 0 with the param's softness
// (+0xe0) > 0, else the param's; failure when the param's ≤ 0.
bool PostEffect::setGlareStarSoftness(float v) { return glare_.setStarSoftness(v); }

// SetGlareResultBlur (0x1403cb410): a positive value capped at 1, then
// CRenderGlare::SetResultBlur.
bool PostEffect::setGlareResultBlur(float v) {
    if (0.0f < v && B(0x3f800000) <= v) v = 1.0f;
    return glare_.setResultBlur(v);
}

// SetLensDistortionEnable (0x1403c4370): +0x948, only with the init flag
// (+0x129).
bool PostEffect::setLensDistortionEnable(bool on) {
    if (img_.u8(0x129) == 0) {
        img_.u8(0x948, 0);
        return false;
    }
    img_.u8(0x948, on);
    return true;
}

// MultiplyMatrixColorSaturation(matrix, s) (0x1403ca210): the matrix at
// +0x760 + 0x40·i times GPUMath_ColorMatrixSaturation(s, s, s, false);
// +0x8e0 + i = 1.
bool PostEffect::multiplyMatrixColorSaturation(std::int32_t matrix, float s) {
    const std::size_t off = 0x760 + static_cast<std::size_t>(matrix) * 0x40;
    writeMatrix(img_, off, matrixMultiply(readMatrix(img_, off), colorMatrixSaturation(s, s, s, false)));
    img_.u8(0x8e0 + static_cast<std::size_t>(matrix), 1);
    return true;
}

} // namespace oac::yebis
