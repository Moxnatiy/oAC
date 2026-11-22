// CPostEffect's state as bytes: what Initialize leaves in the object, its
// parameter defaults and the parameter setters (docs/functions/yebis.md,
// "CPostEffect's parameters").

#include "yebis/post_effect.h"

#include "core/crt.h"

#include <cstring>

namespace oac::yebis {

namespace {

// A float constant by its bits, as the binary's immediates are.
float B(std::uint32_t bits) {
    float f;
    std::memcpy(&f, &bits, 4);
    return f;
}

// PFX_INITPARAM at `base`, field by field (the struct's own offsets).
void writeInitParam(PostEffectImage& m, std::size_t base, const PfxInitParam& p) {
    m.i32(base + 0x00, p.effectViews);
    m.u32(base + 0x04, p.effectBufferFormat);
    m.u32(base + 0x08, p.renderSceneFormat);
    m.u32(base + 0x0c, p.depthStencilFormat);
    m.u32(base + 0x10, p.effectBufferWidth);
    m.u32(base + 0x14, p.effectBufferHeight);
    m.u32(base + 0x18, p.renderSceneWidth);
    m.u32(base + 0x1c, p.renderSceneHeight);
    m.f32(base + 0x20, p.aspectRatio);
    m.f32(base + 0x24, p.imageSensorAspectRatioScale);
    m.i32(base + 0x28, p.tonemapResampleFilter);
    m.i32(base + 0x2c, p.multisamples);
    m.i32(base + 0x30, p.multisampleQuality);
    m.i32(base + 0x34, p.auxiliaryRenderSceneBuffers);
    m.i32(base + 0x38, p.auxiliaryEffectBuffers);
    m.u32(base + 0x3c, p.effectBufferCriterionWidth);
    m.f32(base + 0x40, p.glareWidthScale);
    m.u32(base + 0x44, p.glareWidth);
    m.f32(base + 0x48, p.glareAspectRatioScale);
    m.u32(base + 0x4c, p.glareBloomLevels);
    m.u32(base + 0x50, p.glareFormat);
    m.u32(base + 0x54, p.glarePartialFormat);
    m.f32(base + 0x58, p.glareResultBlur);
    m.u32(base + 0x5c, p.glareResultBlurMaxWidth);
    m.u8(base + 0x60, p.glareGhost);
    m.u8(base + 0x61, p.glareAfterimage);
    m.u32(base + 0x64, p.glareStarMaxStreaks);
    m.f32(base + 0x68, p.glareStarSoftness);
    m.u32(base + 0x6c, p.glareModulatorFormat);
    m.f32(base + 0x70, p.depthOfFieldWidthScale);
    m.u32(base + 0x74, p.depthOfFieldWidth);
    m.u32(base + 0x78, p.depthOfFieldApertureLevels);
    m.f32(base + 0x7c, p.depthOfFieldEclipseAspectRatioScale);
    m.i32(base + 0x80, p.depthOfFieldEdgeQuality);
    m.i32(base + 0x84, p.apertureLevelCombination);
    for (int i = 0; i < 7; ++i) {
        m.i32(base + 0x88 + static_cast<std::size_t>(i) * 8, p.apertureLevelBuffers[i][0]);
        m.i32(base + 0x8c + static_cast<std::size_t>(i) * 8, p.apertureLevelBuffers[i][1]);
    }
    m.u32(base + 0xc0, p.apertureFilterFormat);
    m.i32(base + 0xc4, p.apertureShape);
    m.f32(base + 0xc8, p.apertureCorrugation);
    m.f32(base + 0xcc, p.apertureCorrugationShift);
    m.u32(base + 0xd0, p.apertureResultBlurWidth);
    m.f32(base + 0xd4, p.apertureResultBlurScale);
    m.u8(base + 0xd8, p.apertureResultBlurModify);
    m.f32(base + 0xdc, p.motionBlurVelocityWidthScale);
    m.u32(base + 0xe0, p.motionBlurVelocityWidth);
    m.u32(base + 0xe4, p.motionBlurVelocityFormat);
    m.f32(base + 0xe8, p.ambientOcclusionWidthScale);
    m.u32(base + 0xec, p.ambientOcclusionWidth);
    m.u32(base + 0xf0, p.maxParticles);
    m.u8(base + 0xf4, p.renderSceneAdditionalBuffer);
    m.i32(base + 0xf8, p.alphaOutput);
}

} // namespace

// What Initialize's sections ported so far leave in the object: the flags
// (+0x1d8 as given, +0x1dc the working copy), the two init-param copies
// (+0x1e0 as given, +0x2dc as modified), the switches, the derived fields.
void PostEffect::writeInitializeImage() {
    PostEffectImage& m = img_;
    m.u32(0x1d8, flagsArg_);
    m.u32(0x1dc, sw_.flags);
    writeInitParam(m, 0x1e0, givenInit_);
    writeInitParam(m, 0x2dc, init_);
    m.u8(0x128, d_.dof128);
    m.u8(0x129, sw_.s129);
    m.u8(0x12a, sw_.s12a);
    m.u8(0x12b, sw_.s12b);
    m.u8(0x12c, sw_.s12c);
    m.u8(0x12d, sw_.s12d);
    m.u8(0x12e, sw_.s12e);
    m.u8(0x12f, sw_.s12f);
    m.u8(0x130, sw_.s130);
    m.u8(0x131, sw_.s131);
    m.u8(0x132, sw_.s132);
    m.u8(0x133, sw_.s133);
    m.u8(0x136, sw_.s136);
    m.u8(0x137, sw_.s137);
    m.u8(0x138, sw_.s138);
    m.u8(0x139, sw_.s139);
    m.u8(0x13a, sw_.s13a);
    m.u8(0x13c, sw_.s13c);
    m.u8(0x13d, sw_.s13d);
    m.i32(0x310, sw_.auxRenderSceneBuffers);
    m.i32(0x314, sw_.auxEffectBuffers);
    m.u8(0x3d0, sw_.alphaOutputKept);
    m.u8(0x3d8, d_.depth3d8);
    m.i32(0x3e8, d_.reduceLevels3e8);
    m.i32(0x3f8, d_.auxReduce3f8);
    m.u8(0x3fc, d_.depthFactor3fc);
    m.u8(0x3fd, d_.depthUse3fd);
    m.u8(0x420, d_.copy420);
    m.u8(0x421, d_.a421);
    m.u8(0x422, d_.a422);
    m.u8(0x423, d_.a423);
    m.u8(0x424, d_.srgb424);
    m.u8(0x425, d_.ldr425);
    m.u8(0x426, d_.any426);
    m.u8(0x427, d_.ldr427);
    m.u8(0x428, d_.b428);
    m.u8(0x429, d_.mode8_429);
    m.u8(0x42a, d_.shared42a);
    m.u8(0x42b, d_.b42b);
    m.u32(0x460, d_.copyIndex460);
    m.u32(0x464, d_.auxCopies464);
    m.u32(0x468, d_.effectIndex468);
    m.u32(0x46c, d_.auxEffect46c);
    m.u32(0x510, d_.renderSceneFormat510);
    m.u32(0x514, d_.renderSceneViewFormat514);
}

// --- The setters the defaults call (each at its address) --------------------

// SetRenderScenePerspective(near, far, fov) (0x1403c1d00): tanf(fov·0.5)
// (≤ 0 → tanf(0.392699093 (0x3ec90fdb))); near ≤ 0 → 1, far ≤ 0 → 1000
// (0x447a0000); +0x52c near, +0x530 far, +0x538 the tangent, +0x53c/+0x540
// 0, +0x534 atanf(tangent)·2.
void PostEffect::setRenderScenePerspective(float nearZ, float farZ, float fov) {
    PostEffectImage& m = img_;
    float t = crt::tanf(fov * 0.5f);
    m.u8(0x6c9, 1);
    if (nearZ <= 0.0f) nearZ = 1.0f;
    if (farZ <= 0.0f) farZ = 1000.0f;
    if (t <= 0.0f) t = crt::tanf(0.392699093f); // 0x3ec90fdb
    m.f32(0x52c, nearZ);
    m.f32(0x530, farZ);
    m.u64(0x53c, 0);
    m.f32(0x538, t);
    m.f32(0x534, crt::atanf(t) * 2.0f);
}

// SetRenderScenePreviousPerspective (0x1403c1e70): the same into
// +0x544, +0x548, +0x550, +0x554/+0x558, +0x54c.
void PostEffect::setRenderScenePreviousPerspective(float nearZ, float farZ, float fov) {
    PostEffectImage& m = img_;
    float t = crt::tanf(fov * 0.5f);
    m.u8(0x6c9, 1);
    if (nearZ <= 0.0f) nearZ = 1.0f;
    if (farZ <= 0.0f) farZ = 1000.0f;
    if (t <= 0.0f) t = crt::tanf(0.392699093f);
    m.f32(0x544, nearZ);
    m.f32(0x548, farZ);
    m.u64(0x554, 0);
    m.f32(0x550, t);
    m.f32(0x54c, crt::atanf(t) * 2.0f);
}

// SetRenderSceneParameters(near, far, fov, frame time, time scale)
// (0x1403c1c50): the perspective; +0x65c the frame time; a time scale ≤ 0
// is E_INVALIDARG, else +0x660.
bool PostEffect::setRenderSceneParameters(float nearZ, float farZ, float fov, float frameTime, float timeScale) {
    setRenderScenePerspective(nearZ, farZ, fov);
    img_.f32(0x65c, frameTime);
    if (timeScale <= 0.0f) return false;
    img_.f32(0x660, timeScale);
    return true;
}

// SetGlareParameters(luminance, threshold, bright pass, scale)
// (0x1403c2640): a scale ≤ 0 is an error; +0xb10 the bright pass, +0x66c,
// +0x668, +0xb14 = max(scale, 0.001 (0x3a83126f)).
bool PostEffect::setGlareParameters(float a, float b, std::int32_t brightPass, float scale) {
    if (scale <= 0.0f) return false;
    PostEffectImage& m = img_;
    m.i32(0xb10, brightPass);
    m.f32(0x66c, a);
    m.f32(0x668, b);
    m.f32(0xb14, scale <= 0.00100000005f ? 0.00100000005f : scale);
    return true;
}

// SetTonemapParameters(exposure, …, tonemap, white, …) (0x1403c57c0).
bool PostEffect::setTonemapParameters(float p1, float p2, std::int32_t tonemap, float p4, float p5) {
    PostEffectImage& m = img_;
    const float v1 = p1 <= 1.17549435e-38f ? 1.17549435e-38f : p1; // 0x00800000
    if (0.0f <= v1) m.f32(0x6f4, v1);
    m.i32(0x6fc, tonemap);
    if (!d_.any426) {
        m.f32(0x704, 1.0f);
        m.f32(0x700, p4);
    } else {
        m.f32(0x700, 1.0f);
        m.f32(0x704, 1.0f / p4);
    }
    const float v2 = p2 <= 0.0f ? 0.0f : p2;
    if (v2 < 0.0f) return false;
    if (p5 == 3.40282347e+38f) p5 = 1.70141173e+38f; // 0x7f7fffff → 0x7effffff
    m.f32(0x6f8, v2);
    m.f32(0x75c, p5);
    return true;
}

// SetCharacteristicCurveParameters (0x1403c51f0): +0x718 clamped to 0..1.
void PostEffect::setCharacteristicCurveParameters(float v) {
    float r = 0.0f;
    if (0.0f <= v) r = v <= 1.0f ? v : 1.0f;
    img_.f32(0x718, r);
}

// SetTonemapImageSensorSensitivity (0x1403c52b0): a 3×3 into
// +0x8e8..+0x910, the rest 0, +0x924 = 1.
void PostEffect::setTonemapImageSensorSensitivity(const float s[9]) {
    PostEffectImage& m = img_;
    m.f32(0x8e8, s[0]);
    m.f32(0x8f0, s[6]);
    m.f32(0x8ec, s[3]);
    m.f32(0x900, s[7]);
    m.f32(0x8fc, s[4]);
    m.f32(0x910, s[8]);
    m.f32(0x8f8, s[1]);
    m.f32(0x908, s[2]);
    m.f32(0x90c, s[5]);
    m.u64(0x914, 0);
    m.u32(0x904, 0);
    m.u32(0x8f4, 0);
    m.u64(0x91c, 0);
    m.f32(0x924, 1.0f);
}

// SetVignetteParameters (0x1403c5920): 0 switches it off (+0x730 = 0),
// else +0x734, +0x738 and +0x730 = 1.
void PostEffect::setVignetteParameters(float a, float b) {
    if (a != 0.0f) {
        img_.f32(0x734, a);
        img_.f32(0x738, b);
        img_.u32(0x730, 1);
        return;
    }
    img_.u32(0x730, 0);
}

// SetDepthOfFieldByDiameter (0x1403c2f00).
void PostEffect::setDepthOfFieldByDiameter(float a, float b, float c) {
    PostEffectImage& m = img_;
    m.f32(0x6cc, a);
    m.u8(0x6c9, 1);
    m.u64(0x6ec, 0);
    if (0.0f <= c) m.f32(0x6d0, c);
    m.f32(0x6d8, b);
    m.u32(0x6d4, 1);
    m.u32(0x6dc, 0);
    m.u32(0x6e0, 0x3f490fdb);
}

// SetTonemapResampleFilter (0x1403c5450): CONVOLUTION needs +0x135; +0xaf0
// the filter, +0xaf4 min(|scale|, 1).
bool PostEffect::setTonemapResampleFilter(std::int32_t filter, float scale) {
    if (filter == 1 && img_.u8(0x135) == 0) return false;
    img_.i32(0xaf0, filter);
    if (scale <= 0.0f) scale = -scale;
    img_.f32(0xaf4, 1.0f <= scale ? 1.0f : scale);
    return true;
}

// SetAlphaOutputParameters (0x1403c7750): AUTO the init param's (+0x3d4);
// above it E_INVALIDARG; +0x45c, +0x458.
bool PostEffect::setAlphaOutputParameters(std::int32_t mode, float value) {
    if (mode == -1) mode = img_.i32(0x3d4);
    if (img_.i32(0x3d4) < mode) return false;
    img_.f32(0x45c, value);
    img_.i32(0x458, mode);
    return true;
}

// SetMultisampleMode (0x1403c2b60), for a render buffer with one depth
// surface: +0x518 the mode; +0x51c (and the array's +0xa4) the effective
// one.
bool PostEffect::setMultisampleMode(std::int32_t mode) {
    img_.i32(0x518, mode);
    if (sw_.s13d) {
        img_.i32(0x51c, 0);
        return true;
    }
    const GPUSurface* ds = renderBuffer_.depthSurface();
    const bool ms = ds && (ds->pixelDesc().multisampleType != 0 || ds->pixelDesc().quality != 0);
    std::int32_t e = mode;
    // No second depth surface (+0x68): SINGLESAMPLE stays an error path;
    // AUTO stays AUTO.
    if (mode != 3 && mode == 1) return false;
    if (!(ms || e != 2)) return false;
    if (e == 3) {
        img_.i32(0x51c, 1);
        return true;
    }
    if (e == 2) e = 0;
    img_.i32(0x51c, e);
    return true;
}

// InitializeMatrix (0x1403c9a20): matrix i (0..5) at +0x760 + i·0x40 the
// identity and its flag +0x8e0 + i cleared; PFXMTX_ALL (−2) all six.
void PostEffect::initializeMatrix(std::int32_t i) {
    PostEffectImage& m = img_;
    const int from = i == -2 ? 0 : i, to = i == -2 ? 6 : i + 1;
    for (int k = from; k < to; ++k) {
        const std::size_t b = 0x760 + static_cast<std::size_t>(k) * 0x40;
        for (std::size_t w = 0; w < 16; ++w) m.f32(b + w * 4, (w % 5) == 0 ? 1.0f : 0.0f);
        m.u8(0x8e0 + static_cast<std::size_t>(k), 0);
    }
}

// The auto-exposure and auto-focus setters on view `v` (−1 the active one
// +0x1c0, 0x7fffffff all), each at its address.
template <class F> static void eachView(PostEffect& p, std::int32_t v, std::int32_t views, std::int32_t active, F f) {
    if (v != 0x7fffffff && v == -1) v = active;
    for (std::int32_t i = 0; i < views; ++i)
        if (i == v || v == 0x7fffffff) f(i);
    (void)p;
}

void PostEffect::applyParameterDefaults() {
    PostEffectImage& m = img_;
    const std::int32_t views = init_.effectViews;
    aeParams_.assign(static_cast<std::size_t>(views), AutoExposureParams{});
    afParams_.assign(static_cast<std::size_t>(views), AutoFocusParams{});
    const std::int32_t active = 0;

    m.u8(0xb88, 0);
    m.u16(0x0, 0);
    m.u16(0x8, 0);
    m.i32(0x1c0, 0); // SetActiveView(0) (0x1403c1940); the glare's +0x240 too
    m.u16(0x6e9, 0);
    m.u8(0x930, d_.dof128);
    m.u8(0x6e8, 0);
    m.u8(0x948, 0); // SetLensDistortionEnable(false) (0x1403c4370)
    m.u32(0x97c, 0x3f490fdb);
    m.f32(0x94c, 1.0f);
    m.u64(0x980, 0x3eb2b8c3);
    m.u32(0x988, 0x40490fdb);
    m.u32(0x98c, 0x3eb2b8c3);
    m.u32(0x968, 1);
    m.f32(0x96c, 1.0f);
    m.u32(0x970, 0x3d4ccccd);
    m.f32(0x974, 1.0f);
    m.u32(0x978, 1);
    m.u8(0x950, 0); // SetImageSensorNoiseEnable(false) (0x1403c43f0)
    m.f32(0x954, 1.0f);
    m.u64(0x958, 0x3f800000);
    m.f32(0x960, 0.5f);
    m.f32(0x964, 0.5f);
    m.u8(0x9ad, 0); // SetApertureAiryDiscEnable(false) (0x1403c46c0)
    m.u32(0x9b0, 0x351db8d0);
    m.u16(0x9b4, 0x101);
    m.u8(0xab9, 0); // SetAmbientOcclusionEnable(false) (0x1403c4fd0)
    m.u32(0xac4, 0x10);
    m.f32(0xac8, 1.0f);
    m.f32(0xacc, 1.0f);
    m.f32(0xad0, 1.0f);
    m.u32(0xad4, 0x38d1b717);
    m.u32(0xad8, 0x38d1b717);
    m.f32(0xadc, 1.0f);
    m.f32(0xae0, 1.0f);
    m.u64(0xae4, 0x40800000);
    m.u8(0x9b6, 0); // SetGaussianBlurEnable(false) (0x1403c4750)
    m.u64(0x9b8, 0);
    m.u64(0x9c0, 0);
    m.u32(0x9c8, 0x3ba3d70a);
    m.u32(0x9cc, 2);
    m.u8(0xaf8, sw_.s136);
    // SetAntialiasFalloffDistance(0, 0, true) (0x1403c48c0).
    m.u8(0x6c9, 1);
    m.u64(0xafc, 0);
    m.u8(0x990, sw_.s138);
    m.u32(0x994, 5);
    m.u8(0x998, 0);
    m.u64(0x99c, 0);
    m.u64(0x9a4, 0);
    m.u8(0x671, 0); // SetLightShaftEnable(false) (0x1403c28f0): the glare's +0x1b0
    m.u64(0x674, 0x3f8000003f800000ull);
    m.u64(0x67c, 0x3f8000003f800000ull);
    m.f32(0x684, 1.0f);
    m.f32(0x688, 0.5f);
    m.u64(0x68c, 0x3f7fbe77);
    m.f32(0x694, 1.0f);
    m.f32(0x698, 1.0f);
    m.f32(0x69c, 1.0f);
    m.f32(0x6a8, 0.5f);
    m.u32(0x6ac, 0x3e860a92);
    m.f32(0x6b0, 0.5f);
    m.f32(0x6b4, 1.0f);
    m.u64(0x6b8, 0x3f8000003f800000ull);
    m.u64(0x6c0, 0x3f8000003f800000ull);
    m.u64(0x6a0, 0x3f0000003f000000ull);
    m.u8(0x6c9, 1);
    m.u64(0x71c, 0);
    m.u8(0x72c, 0); // SetDepthFactorRangeFloatOptimizeEnable(false) (0x1403c49a0)
    m.u8(0xa40, 0); // SetHeatShimmerParticleEnable(false) (0x1403c49d0)
    m.u32(0xa44, 0);
    m.u64(0xa48, 0);
    m.u8(0xa50, 1);
    m.f32(0xa54, 1.0f);
    m.f32(0xa58, 1.0f);
    m.u64(0xa5c, 0x3f8000003f800000ull);
    m.u64(0xa64, 0x3f8000003f800000ull);
    m.u64(0xa6c, 0x3f8000003f800000ull);
    m.u64(0xa74, 0);
    m.u32(0xa7c, 0);
    m.u32(0xa80, 3);
    m.u32(0xa84, 0x402ccccd);
    m.u32(0xa88, 0x3e8f5c29);
    m.u64(0xaa0, 0);
    m.u8(0xaa8, 0);
    m.f32(0xa90, 1.0f);
    m.f32(0xa94, 1.0f);
    m.f32(0xa98, 1.0f);
    m.u8(0xa8c, 0);
    m.f32(0xa9c, 1.0f);
    m.u8(0x9d1, 0); // SetMotionBlurEnable(false) (0x1403c4b00)
    m.u8(0x9d8, 1);
    m.u32(0x9d4, 1);
    m.f32(0x9dc, 1.0f);
    m.u32(0x9e0, 0x3dcccccd);
    m.u64(0x9e4, ~0ull);
    m.f32(0x9ec, 1.0f); // max(1, 1)
    m.u64(0x9f0, 0);
    m.u8(0x9f8, 0);
    m.u64(0x9fc, 0);
    m.u32(0xa0c, 0x3e19999a);
    m.u32(0xa10, 0xbc23d70a);
    m.u32(0xa14, 0);
    m.i32(0xa18, -2);
    if (sw_.s12b) m.i32(0xa18, sw_.s12c ? 0 : 2);
    m.u64(0xa20, 0);
    m.i32(0xa1c, -2);
    m.u8(0xa28, 0);
    m.u64(0xa04, 0x3f8000003f800000ull);
    m.u64(0xabc, 0);
    m.u64(0xab0, 0);
    m.u8(0xab8, 1);
    m.u8(0x931, 0); // SetFeedbackEnable(false) (0x1403c5370)
    m.u32(0x934, 0);
    m.u32(0x938, 0xff7fffff);
    m.u64(0x93c, 0);
    setTonemapResampleFilter(-1, 1.0f);
    m.u32(0x60, 0);
    m.i32(0x90, 0);  // SetGlareModulatorSource(DEFAULT) (0x1403c7200)
    m.i32(0x450, 0); // SetEffectMaskColorSource(DEFAULT) (0x1403c73d0)
    m.i32(0x454, 0); // SetEffectMaskAlphaSource(DEFAULT) (0x1403c75a0)
    setAlphaOutputParameters(-1, 1.0f);
    m.u8(0xf0, m.u8(0x13b) != 0);
    m.u8(0x70, 0);
    m.u32(0x74, 0);
    m.u64(0x78, 2);
    m.u32(0x80, 0);
    // The depth of field's own, when there is one (m_pDepthOfField, +0x110).
    if (d_.dof128) {
        Bytes<0x478>& o = dof_.params();
        o.u8(0x229, 1);
        o.u32(0x280, 1);
        o.f32(0x3b8, 0.5f);
        o.f32(0x3b4, 0.0f);
        dof_.setScatterIndirectBokehAberrationType(4 /* PFXBOKEHABE_APOCHROMATIC */, 1.0f, 0.5f, 1.0f, 1.0f);
        // SetApertureBokehAnamorphicFocusEnable(false) (0x1403c3430): only
        // with the composite scatter (the object's +0x129).
        if (dof_.param().compositeScatter) o.u8(0x3bc, 0);
        o.f32(0x3c0, 1.0f);
    }
    // SetMaximumApertureAdaptive(0, 0.75 (0x3f400000), 0.785398185
    // (0x3f490fdb)) (0x1403c31f0) and SetApertureStopUnit(0) (0x1403c3160):
    // each sets +0x6c9.
    m.u8(0x6c9, 1);
    if (d_.dof128) dof_.setMaximumApertureAdaptive(0.0f, B(0x3f400000), B(0x3f490fdb));
    m.u8(0x6c9, 1);
    if (d_.dof128) dof_.setApertureStopUnit(0.0f);
    m.u64(0xf8, 0);
    setRenderSceneParameters(0.0f, 0.0f, 0.0f, B(0x3c888889), 1.0f);
    setRenderScenePreviousPerspective(0.0f, 0.0f, 0.0f);
    for (std::size_t b : {std::size_t{0x55c}, std::size_t{0x5dc}})
        for (std::size_t w = 0; w < 16; ++w) m.f32(b + w * 4, (w % 5) == 0 ? 1.0f : 0.0f);
    m.f32(0x664, 1.0f);
    setGlareParameters(1.0f, 0.0f, 1 /* PFXGBP_DEFAULT */, 1.0f);
    m.u32(0xb18, 1);
    setDepthOfFieldByDiameter(0.0f, B(0x3ced527f), B(0x3cc49ba6));
    m.f32(0x6e4, 1.0f);
    m.u32(0xb64, 1);
    m.u64(0xb68, 0x3f800000);
    setTonemapParameters(1.0f, 1.0f, -1 /* PFXTM_AUTO */, 32.0f, -3.40282347e+38f);
    m.u32(0x944, 0);
    setCharacteristicCurveParameters(0.5f); // XMM12 = 0.5 (0x1414196ec)
    m.u64(0x708, 0);
    m.u64(0x710, 0x3f80000000000000ull);
    {
        const float s[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1};
        setTonemapImageSensorSensitivity(s);
    }
    m.u64(0x928, 0);
    m.u32(0x65c, 0x3c888889);
    setVignetteParameters(0.0f, B(0x3d4ccccd)); // 0x1404abaec
    // The auto exposure (+0x1c8) and auto focus (+0x1d0), every view.
    eachView(*this, 0x7fffffff, views, active, [&](int v) {
        AutoExposureParams& a = aeParams_[static_cast<std::size_t>(v)];
        a.u8(0x0, 0); // SetAutoExposureEnable(false) (0x1403c86e0)
        // SetAutoExposureAdjustment(0.5, 0.85 (0x3f59999a), 8 (0x41000000),
        // −1, −1, −1, 1) (0x1403c8800): the negatives take the first three.
        a.f32(0x2c, 1.0f);
        a.f32(0x30, 0.5f);
        a.f32(0x34, 0.850000024f);
        a.f32(0x38, 8.0f);
        a.f32(0x3c, 0.5f);
        a.f32(0x40, 0.850000024f);
        a.f32(0x44, 8.0f);
        a.f32(0x24, 1.17549435e-38f); // SetAutoExposureRange(FLT_MIN, FLT_MAX) (0x1403c8a20)
        a.f32(0x28, 3.40282347e+38f);
        a.f32(0x4, 0.180000007f); // SetAutoExposureMiddleGray(0.18, 0) (0x1403c8ac0)
        a.f32(0x8, 0.0f);
        a.f32(0x20, -1.0f); // SetAutoExposureDelay(DEFAULT, −1) (0x1403c8b80)
        a.i32(0x1c, 0);
        a.f32(0xc, 1.0f); // SetAutoExposureMeteringArea(1, 1, 0, 0) (0x1403c8c20)
        a.f32(0x10, 1.0f);
        a.f32(0x14, 0.0f);
        a.f32(0x18, 0.0f);
        AutoFocusParams& f = afParams_[static_cast<std::size_t>(v)];
        f.u8(0x0, 0); // SetAutoFocusEnable(false) (0x1403c8770)
        f.f32(0x1c, 0.5f); // SetAutoFocusAdjustment(false, 0.5, 1) (0x1403c8dc0)
        f.f32(0x24, 1.0f);
        f.u8(0x20, 0);
        f.f32(0xc, 1.17549435e-38f); // SetAutoFocusDistanceRange (0x1403c8ee0)
        f.f32(0x10, 3.40282347e+38f);
        f.f32(0x14, 0.5f); // SetAutoFocusPosition(0.5, 0.5) (0x1403c8fa0)
        f.f32(0x18, 0.5f);
        f.f32(0x8, -1.0f); // SetAutoFocusDelay(DEFAULT, −1) (0x1403c9080)
        f.i32(0x4, 0);
    });
    m.f32(0xb08, 1.0f);
    m.f32(0xb04, 1.0f);
    m.f32(0xb7c, 1.0f);
    m.f32(0xb80, 1.0f);
    m.u8(0x670, !d_.any426);
    m.u32(0xb74, 0);
    m.f32(0xb78, 1.0f);
    setMultisampleMode(0);
    m.u8(0x6c8, !d_.any426 ? 1 : d_.b428);
    // SetRenderSceneViewport(0, 0, 0, 0, false) → SetActiveSizeScale(0, 0,
    // 0, 0): every texture's used size its own, offsets 0.
    // SetTonemapViewportScale(0, 0, 0, 0) (0x1403c6f70): 1, 1, 0, 0.
    m.f32(0x42c, 1.0f);
    m.f32(0x430, 1.0f);
    m.f32(0x438, 0.0f);
    m.f32(0x434, 0.0f);
    m.u8(0xa, 0); // SetRenderSceneHeightReverse_Gcm(true) (0x1403cad70)
    m.u8(0xb70, 0); // SetRenderSceneDepthReverse(false, true) (0x1403cac60): depth range 0..1
    // SetDepthFactorSource(AUTO, none, none, AUTO, 1, 0).
    setDepthFactorSource(9, nullptr, nullptr, 5, 1.0f, 0.0f);
    m.u8(0x6c9, depthFactor_.set6c9);
    m.i32(0x408, depthFactor_.source);
    m.i32(0x40c, depthFactor_.format);
    m.f32(0x410, depthFactor_.scale);
    m.f32(0x414, depthFactor_.offset);
    m.f32(0x418, depthFactor_.inverseScale);
    m.f32(0x41c, depthFactor_.negOffsetOverScale);
    m.u16(0xb84, 0);
    for (int i = 0; i < 6; ++i) initializeMatrix(i);
}

} // namespace oac::yebis
