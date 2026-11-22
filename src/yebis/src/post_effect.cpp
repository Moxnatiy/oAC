#include "yebis/post_effect.h"

#include "yebis/gpu_format.h"

#include "core/crt.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace oac::yebis {

namespace {

// The depth-of-field table (CPostEffect::Initialize reads it at
// 0x141521698 + quality · 0x1c: [0] the edge quality, [1] the aperture
// shape; the other five words are read by the depth-of-field section, not
// ported).
constexpr std::uint64_t kDofTableVA = 0x141521698;
constexpr std::uint64_t kDofRowBytes = 0x1c;

std::int32_t readI32(const AcsImage& acs, std::uint64_t va, bool* ok) {
    const std::uint8_t* p = acs.at(va, 4);
    if (!p) {
        *ok = false;
        return 0;
    }
    std::int32_t v;
    std::memcpy(&v, p, 4);
    return v;
}

} // namespace

bool PostEffect::refuse(const char* what) {
    notPorted_ = what;
    return false;
}

// CPostEffect::SelectRenderSceneHdrFormat (0x1403b0150): the first of
// {R16G16B16A16_FLOAT, R16G16B16A16_FLOAT, R11G11B10_FLOAT,
// R32G32B32A32_FLOAT, R10G10B10A2_UNORM, R8G8B8A8_UNORM, BC6H_UF16 (87)}
// whose support covers 1 (render target), | 0x80000 (blendable) with
// RENDERSCENE_BLENDING; R16G16B16A16_FLOAT when none does.
d3d::Format PostEffect::selectRenderSceneHdrFormat() {
    static constexpr d3d::Format kList[7] = {10, 10, 11, 2, 24, 28, 87};
    const std::uint32_t mask = 1u | ((sw_.flags & kInitRenderSceneBlending) ? 0x80000u : 0u);
    return device_.getDeviceFormatUsageSupported(mask, 3, kList, 7, 10);
}

// CPostEffect::SelectGlareFormat (0x1403b01e0): the first of {R11G11B10_FLOAT
// (R10G10B10A2_UNORM when low), R16G16B16A16_FLOAT, R16G16B16A16_UNORM,
// R10G10B10A2_UNORM, R8G8B8A8_UNORM, 87, 88} that CheckDeviceFormat(0x20001,
// 3) takes — when low, formats over 4 bytes are skipped without asking —;
// the first entry when none (or an UNKNOWN) is found.
d3d::Format PostEffect::selectGlareFormat(bool low) {
    const d3d::Format first = low ? 24 : 26;
    const d3d::Format list[7] = {first, 10, 11, 24, 28, 87, 88};
    for (int i = 0; i < 7; ++i) {
        if (low && pixelFormatSize(list[i]) > 4) continue;
        if (!device_.checkDeviceFormat(0x20001, 3, list[i])) continue;
        return list[i] != 0 ? list[i] : first;
    }
    return first;
}

// CPostEffect::SelectGlarePartialFormat (0x1403b02c0): the first of
// {R10G10B10A2_UNORM, R10G10B10A2_UNORM, R8G8B8A8_UNORM, 87, 88} whose
// support covers 0x20001; R10G10B10A2_UNORM when none does.
d3d::Format PostEffect::selectGlarePartialFormat() {
    static constexpr d3d::Format kList[5] = {24, 24, 28, 87, 88};
    return device_.getDeviceFormatUsageSupported(0x20001, 3, kList, 5, 24);
}

bool PostEffect::initialize(const PfxInitParam& init, int glareQuality, int dofQuality, std::uint32_t flags) {
    notPorted_.clear();
    d_ = Derived{};
    // The checks of the first section: glare quality ≥ 0, m_nEffectViews ≥ 1.
    if (glareQuality < 0 || init.effectViews < 1) return false;
    init_ = init;
    givenInit_ = init;
    flagsArg_ = flags;
    sw_ = normaliseInitFlags(flags, init.alphaOutput, init.auxiliaryRenderSceneBuffers, init.auxiliaryEffectBuffers);
    if (!sw_.valid) return false;

    // +0x30, +0x38: the back buffer's pixel description, the depth
    // surface's or (with none) the back buffer's with format 0.
    if (!device_.backBuffer()) return false;
    backBufferDesc_ = device_.backBuffer()->pixelDesc();
    if (device_.depthStencil()) {
        depthDesc_ = device_.depthStencil()->pixelDesc();
    } else {
        depthDesc_ = backBufferDesc_;
        depthDesc_.format = 0;
    }

    // The multisample mode's bits (+0x421 bit 2, +0x422 bit 1, +0x423 bit 3)
    // and +0x424: bit 1 or 2 with bit 8, which also adds RENDERSCENE_SRGB.
    std::uint32_t f = sw_.flags;
    d_.a421 = (f >> 2) & 1;
    d_.a422 = (f >> 1) & 1;
    d_.a423 = (f >> 3) & 1;
    if (((f >> 1) & 1 || (f >> 2) & 1) && (f >> 8) & 1) {
        d_.srgb424 = true;
        sw_.flags = f | kInitRenderSceneSrgb;
    }

    // The sizes: the init param's, else the back buffer's; the render
    // scene's default to the effect buffer's.
    d_.effectWidth = init_.effectBufferWidth ? init_.effectBufferWidth : backBufferDesc_.width;
    d_.effectHeight = init_.effectBufferHeight ? init_.effectBufferHeight : backBufferDesc_.height;
    d_.sceneWidth = init_.renderSceneWidth ? init_.renderSceneWidth : d_.effectWidth;
    d_.sceneHeight = init_.renderSceneHeight ? init_.renderSceneHeight : d_.effectHeight;

    // Glare quality min(q, 7) (GetMaxGlareQuality); depth-of-field quality
    // min(q, 15) — 15 because TEXSHADERSET::ms_bSupport_BokehAperture is the
    // constant 1 (0x140522c1f), else 12.
    d_.glareQuality = glareQuality > 6 ? 7 : glareQuality;
    d_.dofQuality = dofQuality >= 15 ? 15 : dofQuality;

    d3d::Format effectFmt = init_.effectBufferFormat;
    d3d::Format sceneFmt = init_.renderSceneFormat;
    d_.depthFormat = init_.depthStencilFormat;
    if (sceneFmt == 0 && !d_.srgb424) sceneFmt = effectFmt;
    if (effectFmt == 0 && !d_.srgb424) effectFmt = sceneFmt;

    // +0x3d8: the device's depth-texture byte (+0x8c4) and DEPTHTEXTURE,
    // never with a multisampled init param.
    d_.depth3d8 = device_.capabilityByte(0x8c4) != 0 && (sw_.flags & kInitDepthTexture);
    if (isMultisample(init_.multisamples, init_.multisampleQuality)) d_.depth3d8 = false;

    // (partial = flags 0x20 and low = 0x40 without it are taken by the
    // glare-format selection, selectRenderBuffer.)
    f = sw_.flags;
    d_.dof128 = d_.dofQuality >= 0;
    d_.depthFactor3fc = (f >> 17) & 1;
    const bool lightShaft = (f >> 28) & 1;
    d_.depthUse3fd = (sw_.s130 || sw_.s12b || d_.dof128 || sw_.s132 || lightShaft || sw_.s137) &&
                     (d_.depth3d8 || ((f >> 17) & 1));
    d_.auxReduce3f8 = (f & kInitAuxReduceBuffer) ? -1 : 0;

    // The LDR format: R8G8B8A8_UNORM (28), R8G8B8A8_UNORM_SRGB (29) with
    // RENDERSCENE_SRGB and a multisample mode bit.
    d_.any426 = d_.a421 || d_.a422 || d_.a423;
    d_.ldr425 = false;
    d_.ldrFormat = 28;
    if (((f >> 14) & 1) && d_.any426) {
        d_.ldr425 = true;
        d_.ldrFormat = 29;
    }
    if (d_.any426) {
        d_.ldr427 = !d_.a423;
        d_.b428 = !d_.a422;
    } else {
        d_.ldr427 = d_.b428 = false;
    }

    // +0x420, the render-scene copy: the alpha output, multisample mode 8
    // (+0x429), RENDERSCENE_EXTERNAL, +0x424 (the copy forced apart from
    // the format, cVar42, leaves out mode 8: selectRenderBuffer).
    d_.copy420 = sw_.alphaOutputKept;
    d_.mode8_429 = false;
    if (d_.a423) d_.copy420 = d_.mode8_429 = true;
    if (sw_.s13d || d_.srgb424) d_.copy420 = true;

    // An effect format taken over from the render scene is dropped again
    // when +0x3fd and it is under 4 bytes, R10G10B10A2 (24, 25), FP10 or
    // has no alpha.
    if (sceneFmt != 0 && effectFmt == 0 && !d_.a423 && !d_.srgb424) {
        effectFmt = sceneFmt;
        if (d_.depthUse3fd &&
            (pixelFormatSize(sceneFmt) < 4 || sceneFmt - 24u < 2 || isFP10Format(sceneFmt) || !isAlphaFormat(sceneFmt)))
            effectFmt = 0;
    }

    // The criterion width: the effect width, 1280 (0x500) for
    // FIXEDWIDTH_EFFECT, the init param's when given.
    d_.criterionWidth = d_.effectWidth;
    if ((f >> 9) & 1) d_.criterionWidth = 1280;
    if (init_.effectBufferCriterionWidth != 0) d_.criterionWidth = init_.effectBufferCriterionWidth;

    // The aspect ratio (+0x2fc): width / height unless given.
    float aspect = static_cast<float>(d_.effectWidth) / static_cast<float>(d_.effectHeight);
    if (0.0f < init_.aspectRatio) aspect = init_.aspectRatio;
    init_.aspectRatio = aspect;

    // The depth-of-field table's edge quality and aperture shape, unless
    // the init param gives them (the original reads the row even for a
    // negative quality; only depth of field uses them).
    if (d_.dof128) {
        bool ok = true;
        const std::uint64_t row = kDofTableVA + static_cast<std::uint64_t>(d_.dofQuality) * kDofRowBytes;
        d_.dofEdgeQuality = readI32(acs_, row, &ok);
        d_.apertureShape = readI32(acs_, row + 4, &ok);
        if (!ok) return false;
    }
    if (init_.depthOfFieldEdgeQuality >= 0) d_.dofEdgeQuality = init_.depthOfFieldEdgeQuality;
    if (init_.apertureShape >= 0) d_.apertureShape = init_.apertureShape;

    // ANAMORPHICLENS_ASPECTRATIO: glare aspect scale 1.5 (0x3fc00000),
    // image-sensor aspect scale 1.33333302 (0x3faaaaa8); ANAMORPHICLENS_
    // APERTURE: eclipse aspect scale 0.666670024 (0x3f2aaae3); otherwise 1.
    if ((f >> 29) & 1) {
        if (init_.glareAspectRatioScale <= 0.0f) init_.glareAspectRatioScale = 1.5f;
        if (init_.imageSensorAspectRatioScale <= 0.0f) init_.imageSensorAspectRatioScale = 1.33333302f;
    }
    if (((f >> 30) & 1) && init_.depthOfFieldEclipseAspectRatioScale <= 0.0f)
        init_.depthOfFieldEclipseAspectRatioScale = 0.666670024f;
    if (init_.glareAspectRatioScale <= 0.0f) init_.glareAspectRatioScale = 1.0f;
    if (init_.imageSensorAspectRatioScale <= 0.0f) init_.imageSensorAspectRatioScale = 1.0f;
    if (init_.depthOfFieldEclipseAspectRatioScale <= 0.0f) init_.depthOfFieldEclipseAspectRatioScale = 1.0f;

    multisampleTypeAndQuality(init_.multisamples, init_.multisampleQuality, &d_.multisampleType,
                              &d_.multisampleQuality);

    // The members are made here (render buffer, glare, glare modulator
    // work with +0x139, effect colour/alpha work with +0x13c, depth of
    // field, one auto-exposure/auto-focus parameter set per effect view);
    // then CTextureUtil's device resources: its +0x21660 (the noise
    // texture) = +0x12f, +0x21680 = +0x3cc (m_uiMaxParticles), +0x21684 =
    // m_nEffectViews, and CSingleTextureUtil::InitializeDevice.
    if (sw_.s139) return refuse("GLAREMODULATOR (CPostEffect::Initialize 0x1403bd10b)");
    if (!sw_.s12f) return refuse("CTextureUtil without its noise texture");
    if (init_.maxParticles != 0) return refuse("CTextureUtil's heat-shimmer particle buffers");
    if (!initializeTextureUtil(device_, acs_, textureUtil_)) return false;

    d_.effectFormat = effectFmt;
    d_.sceneFormat = sceneFmt;
    if (!selectRenderBuffer()) return false;
    sceneFmt = d_.sceneFormat;
    effectFmt = d_.effectFormat;

    // The glare: its GLAREPARAM, CRenderGlare::Initialize (0x1403bdc00..
    // 0x1403bde6b).
    if (!makeGlareParam()) return false;
    if (!glare_.initialize(glareParam_, device_, *textureUtil_.pool)) return false;

    // The effect colour/alpha work (+0x118, with +0x13c): one texture, two
    // for alpha output 2, of the back buffer's size and format, shared
    // param, no depth.
    if (sw_.s13c) {
        const int n = init_.alphaOutput == 2 ? 2 : 1;
        RenderTexParam p{0, backBufferDesc_.width, backBufferDesc_.height, backBufferDesc_.format, 1, 0, 0, 0};
        effectColorAlphaWork_.initialize(n, &p, 0, true, 0);
    }

    // Depth of field: the aperture filter format (the init param's, else
    // the effect format) is kept when the multisample mode bit 2 is clear,
    // or it is floating point or FX16, and CheckDeviceFormat(0x20001, 3)
    // takes it (0x1403be1f9..0x1403be24a); else UNKNOWN. Then the DOFPARAM
    // and CDepthOfField::Initialize on the effect buffer's texture
    // (IsSupported_ShaderModel3 for a zero aperture shape in the init param
    // is asked and its answer dropped, 0x1403be256).
    if (d_.dof128) {
        const d3d::Format a = init_.apertureFilterFormat ? init_.apertureFilterFormat : effectFmt;
        d3d::Format r = 0;
        if (!d_.a421 || isFloatingPointFormat(a) || isFX16Format(a)) {
            r = a;
            if (a != 0 && !device_.checkDeviceFormat(0x20001, 3, a)) r = 0;
        }
        d_.apertureFilterFormat = r;
        if (!makeDofParam()) return false;
        RenderTexture& effectTex = renderBuffer_.texture(static_cast<int>(d_.effectIndex468));
        if (!dof_.initialize(effectTex, dofParam_, device_, *textureUtil_.pool)) {
            if (!dof_.notPorted().empty()) return refuse(dof_.notPorted().c_str());
            return false;
        }
    }

    // The sections between (motion-blur velocity texture with +0x12c,
    // ambient occlusion with +0x130, the luminance queries, feedback) make
    // no device calls in the case measured; those with their own textures
    // are refused until ported.
    if (sw_.s12c) return refuse("the motion-blur velocity texture (+0x12c)");
    if (sw_.s130 || sw_.s131) return refuse("ambient occlusion (+0x130, +0x131)");

    // The luminance queries per effect view (0x1403bec84..): the scene
    // luminance {5, w, h, 0} with w = GPUMath_AdjustTextureSizeRoundDown(
    // effect used width >> 3), h alike, a width over 128 → 128 and h =
    // (int64)(128.0 (0x43000000) / aspect + 0.499989986 (0x3efffeb0)); the
    // scene depth {1, 1, 1, 0}.
    {
        const RenderTexture& ef = renderBuffer_.texture(static_cast<int>(d_.effectIndex468));
        std::uint32_t w = static_cast<std::uint32_t>(adjustTextureSizeRoundDown(static_cast<std::int32_t>(ef.usedWidth() >> 3)));
        std::uint32_t h = static_cast<std::uint32_t>(adjustTextureSizeRoundDown(static_cast<std::int32_t>(ef.usedHeight() >> 3)));
        if (w > 0x80) {
            w = 0x80;
            h = static_cast<std::uint32_t>(static_cast<std::int64_t>(128.0f / init_.aspectRatio + 0.499989986f));
        }
        sceneLuminance_.clear();
        sceneDepth_.clear();
        for (std::int32_t v = 0; v < init_.effectViews; ++v) {
            sceneLuminance_.push_back(std::make_unique<TextureLuminanceManage>());
            if (!sceneLuminance_.back()->initialize({5, w, h, 0}, *textureUtil_.pool)) return false;
            sceneDepth_.push_back(std::make_unique<TextureLuminanceManage>());
            if (!sceneDepth_.back()->initialize({1, 1, 1, 0}, *textureUtil_.pool)) return false;
        }
    }
    if (sw_.flags & kInitFeedback) return refuse("FEEDBACK buffers");

    // InitializeDevice in the original's order: the render buffer, the
    // glare modulator work, the effect colour/alpha work; the glare comes
    // next (not ported).
    if (!renderBuffer_.initializeDevice(device_)) return false;
    if (sw_.s13c && !effectColorAlphaWork_.initializeDevice(device_)) return false;
    if (!glare_.initializeDevice(device_)) return false;
    if (d_.dof128 && !dof_.initializeDevice(device_)) return false;
    // (+0x140..+0x180 and the feedback buffers: none here.) Per view the
    // scene luminance's and depth's InitializeDevice; then CTextureUtil::
    // InitializeDeviceSharedTexturePool (0x1403e5920 → WithCheck
    // 0x1403e57c0: the shared pool's InitializeDevice); +0x21610 = 1.
    for (std::size_t v = 0; v < sceneLuminance_.size(); ++v) {
        if (!sceneLuminance_[v]->initializeDevice(device_)) return false;
        if (!sceneDepth_[v]->initializeDevice(device_)) return false;
    }
    if (!textureUtil_.pool->initializeDevice(device_)) return false;

    // The parameter defaults (0x1403bfaa0..0x1403c06a4: render-scene
    // parameters, matrices, UpdateParameters — no device calls; not
    // ported). Then the clears (0x1403c06ae..): CTextureUtil's pool, the
    // render buffer (depth 1.0 (0x1414196f0), stencil 0), the glare, the
    // depth of field, the feedback buffers, +0x3e0, +0x3f0 pairs.
    constexpr float kDepth = 1.0f;
    textureUtil_.pool->clearAllGPUResources(nullptr);
    renderBuffer_.clearAllGPUResources(nullptr, kDepth, 0);
    glare_.clearAllGPUResources(nullptr);
    if (d_.dof128) dof_.clearAllGPUResources(nullptr);
    for (RenderTexture* t : reduce3e0_) t->clearAllGPUResources(nullptr);
    for (RenderTexture* t : reduce3f0_) t->clearAllGPUResources(nullptr);
    // InitializeAutoExposure(all views) and InitializeAutoFocus(all views)
    // (0x1403c83d0, 0x1403c8540): each query's InitializeValue — its
    // target filled (the values: not ported).
    for (auto& q : sceneLuminance_) q->initializeValueFill();
    for (auto& q : sceneDepth_) q->initializeValueFill();
    // The device's back buffer and depth surface put back (+0x20, +0x28).
    device_.setRenderTarget(0, device_.backBuffer());
    device_.setDepthStencilSurface(device_.depthStencil());
    writeInitializeImage();
    applyParameterDefaults();
    // UpdateParameters (0x1403c06a4, between the defaults and the clears;
    // no device calls, so its place among ours does not show in the log).
    if (!updateParameters()) return false;
    initialized_ = true;
    return true;
}

// The DOFPARAM (0x1403be09c..0x1403be46b): the width as the glare's from
// the depth-of-field table's scale (0x141521690 + quality · 0x1c: {float
// width scale, int aperture levels, int edge quality, int aperture shape,
// int level combination, int small width, float small scale}) or
// m_fDepthOfFieldWidthScale, with the aspect / eclipse scale in the root;
// the height from width / (aspect / eclipse scale); the edge quality and
// the shape mapped by the tables at 0x14155df60 ({0, 0, 2, 6, 6}, −1 →
// 0x10000000) and 0x14155df40 ({0 … 5}) (0x1403cc0a0, 0x1403cc030).
bool PostEffect::makeDofParam() {
    constexpr std::uint64_t kDofRow = 0x141521690;
    constexpr float kRoundUp = 0.99000001f; // 0x3f7d70a4 (0x1404e0fcc)
    constexpr float kRound = 0.499998987f;  // 0x3effffde (0x14051da28)
    constexpr float kMin = 16.0f;           // 0x41800000 (0x1404afed8)
    const std::uint8_t* t = acs_.at(kDofRow + static_cast<std::uint64_t>(d_.dofQuality) * 0x1c, 0x1c);
    if (!t) return false;
    float tScale, tSmallScale;
    std::int32_t tLevels, tCombination, tSmallWidth;
    std::memcpy(&tScale, t, 4);
    std::memcpy(&tLevels, t + 4, 4);
    std::memcpy(&tCombination, t + 0x10, 4);
    std::memcpy(&tSmallWidth, t + 0x14, 4);
    std::memcpy(&tSmallScale, t + 0x18, 4);

    const float aspect = init_.aspectRatio;
    const float scale = 0.0f < init_.depthOfFieldWidthScale ? init_.depthOfFieldWidthScale : tScale;
    const float a = aspect / init_.depthOfFieldEclipseAspectRatioScale;
    const float s = std::sqrt(a / aspect);
    std::uint32_t w = static_cast<std::uint32_t>(
        static_cast<std::int64_t>(static_cast<float>(d_.criterionWidth) * (scale * s) + kRoundUp));
    if (w >= d_.criterionWidth) w = d_.criterionWidth;
    if (w >= d_.effectWidth) w = d_.effectWidth;
    if (init_.depthOfFieldWidth != 0) w = init_.depthOfFieldWidth;
    const std::int32_t levels = init_.depthOfFieldApertureLevels != 0
                                    ? static_cast<std::int32_t>(init_.depthOfFieldApertureLevels) : tLevels;
    std::int32_t combination = tCombination < 0 ? 6 : tCombination;
    if (init_.apertureLevelCombination >= 0) combination = init_.apertureLevelCombination;
    if (init_.apertureLevelBuffers[0][0] >= 0) combination = -2;
    const std::uint32_t smallWidth = init_.apertureResultBlurWidth != 0 ? init_.apertureResultBlurWidth
                                                                         : static_cast<std::uint32_t>(tSmallWidth);
    const float smallScale = 0.0f < init_.apertureResultBlurScale ? init_.apertureResultBlurScale : tSmallScale;
    std::uint32_t h = static_cast<std::uint32_t>(static_cast<std::int64_t>(static_cast<float>(w) / a + kRound));
    if (w < 16 || h < 16) {
        if (w >= h) {
            const float fw = static_cast<float>(w);
            h = 16;
            w = static_cast<std::uint32_t>(static_cast<std::int64_t>(aspect * fw + kRound));
        } else {
            w = 16;
            h = static_cast<std::uint32_t>(static_cast<std::int64_t>(kMin / aspect + kRound));
        }
    }
    static constexpr std::uint32_t kEdgeType[5] = {0, 0, 2, 6, 6};
    static constexpr std::int32_t kShapeType[6] = {0, 1, 2, 3, 4, 5};
    const std::int32_t eq = d_.dofEdgeQuality;
    const std::int32_t shape = d_.apertureShape;
    if (eq < -1 || eq > 4 || shape < 0 || shape > 5)
        return refuse("an edge quality or aperture shape outside the tables");

    DofParam& p = dofParam_;
    p = DofParam{};
    p.flags = 0;
    p.width = w;
    p.height = h;
    p.edgeType = eq == -1 ? 0x10000000u : kEdgeType[eq];
    p.levels = levels;
    p.filterFormat = d_.apertureFilterFormat;
    p.shapeType = kShapeType[shape];
    p.levelCombination = combination;
    if (combination < 0) std::memcpy(p.levelBuffers, init_.apertureLevelBuffers, sizeof p.levelBuffers);
    p.factorStore = -1;
    p.smallWidth = smallWidth;
    p.smallScale = smallScale;
    p.resultBlurModify = init_.apertureResultBlurModify;
    p.reduce = true;
    p.reduceRatio = 2;
    p.b6c = device_.capabilityByte(0x8c0) != 0;
    p.compositeScatter = shape == 5;
    p.aspect = aspect / init_.imageSensorAspectRatioScale;
    p.eclipseAspect = init_.depthOfFieldEclipseAspectRatioScale / init_.imageSensorAspectRatioScale;
    p.corrugation = init_.apertureCorrugation;
    p.corrugationShift = init_.apertureCorrugationShift;
    p.b80 = true;
    d_.dofWidth = w;
    d_.dofHeight = h;
    return true;
}

// The GLAREPARAM (0x1403bdbf9..0x1403bde66): the glare width
// (int64)((float)criterion · (scale · sqrtf((aspect / glare aspect scale) /
// aspect)) + 0.99) — the scale the init param's, else the quality's row of
// the table at 0x141521650 ({float scale, int bloom levels} per quality:
// 0.125/2 … 1.0/9) —, no wider than the criterion or the effect width, the
// init param's when given; the height (int64)(width / (aspect / glare
// aspect scale) + 0.499998987 (0x3effffde)); below 16 the smaller side 16
// and the other from the aspect (16.0 at 0x1404afed8).
bool PostEffect::makeGlareParam() {
    constexpr std::uint64_t kGlareTableVA = 0x141521650;
    constexpr float kRoundUp = 0.99000001f;   // 0x3f7d70a4 (0x1404e0fcc)
    constexpr float kRound = 0.499998987f;    // 0x3effffde (0x14051da28)
    constexpr float kMin = 16.0f;             // 0x41800000 (0x1404afed8)
    const std::uint64_t row = kGlareTableVA + static_cast<std::uint64_t>(d_.glareQuality) * 8;
    const std::uint8_t* t = acs_.at(row, 8);
    if (!t) return false;
    float tableScale;
    std::int32_t tableLevels;
    std::memcpy(&tableScale, t, 4);
    std::memcpy(&tableLevels, t + 4, 4);

    const float scale = 0.0f < init_.glareWidthScale ? init_.glareWidthScale : tableScale;
    const float aspect = init_.aspectRatio; // +0x2fc
    const float glareAspect = aspect / init_.glareAspectRatioScale;
    const float s = std::sqrt(glareAspect / aspect);
    std::uint32_t w = static_cast<std::uint32_t>(
        static_cast<std::int64_t>(static_cast<float>(d_.criterionWidth) * (scale * s) + kRoundUp));
    if (w >= d_.criterionWidth) w = d_.criterionWidth;
    if (w >= d_.effectWidth) w = d_.effectWidth;
    if (init_.glareWidth != 0) w = init_.glareWidth;
    const std::int32_t levels = init_.glareBloomLevels != 0 ? static_cast<std::int32_t>(init_.glareBloomLevels) : tableLevels;
    std::uint32_t h = static_cast<std::uint32_t>(static_cast<std::int64_t>(static_cast<float>(w) / glareAspect + kRound));
    if (w < 16 || h < 16) {
        if (w >= h) {
            const float fw = static_cast<float>(w);
            h = 16;
            w = static_cast<std::uint32_t>(static_cast<std::int64_t>(aspect * fw + kRound));
        } else {
            w = 16;
            h = static_cast<std::uint32_t>(static_cast<std::int64_t>(kMin / aspect + kRound));
        }
    }

    GlareParam& g = glareParam_;
    g = GlareParam{};
    g.flags = 0;
    g.effectWidth = d_.effectWidth;
    g.effectHeight = d_.effectHeight;
    g.width = w;
    g.height = h;
    g.b14 = false;
    g.resultBlur = init_.glareResultBlur;
    g.resultBlurMaxWidth = init_.glareResultBlurMaxWidth != 0 ? init_.glareResultBlurMaxWidth : d_.effectWidth >> 1;
    g.format = d_.glareFormat;
    g.partialFormat = d_.glarePartialFormat;
    g.effectFormat = d_.effectFormat;
    g.bloomLevels = levels;
    g.starMaxStreaks = static_cast<std::int32_t>(init_.glareStarMaxStreaks);
    g.starSoftness = init_.glareStarSoftness;
    g.ghost = init_.glareGhost;
    g.afterimage = init_.glareAfterimage;
    g.modeLow = (sw_.flags >> 7) & 1;
    g.effectViews = init_.effectViews;
    g.reduce = true;
    g.reduceRatio = 2;
    g.lightShaft = (sw_.flags >> 28) & 1;
    g.b59 = sw_.s129;
    g.glareModulator = sw_.s139;
    g.imageAspect = aspect / init_.imageSensorAspectRatioScale;
    g.eclipseAspect = init_.depthOfFieldEclipseAspectRatioScale / init_.imageSensorAspectRatioScale;
    d_.glareWidth = w;
    d_.glareHeight = h;
    return true;
}

// The render buffer (0x1403bcfa0..0x1403bd740): formats, the copy decision,
// the entries, CRenderTextureArray::Initialize, the reduce levels.
bool PostEffect::selectRenderBuffer() {
    d3d::Format effectFmt = d_.effectFormat;
    d3d::Format sceneFmt = d_.sceneFormat;
    bool forced = sw_.alphaOutputKept || sw_.s13d || d_.srgb424;

    // The RTA's flags: a depth texture 0x20000, RENDERSCENE_MULTISAMPLEMODE
    // 0x10000.
    d_.renderBufferFlags = (d_.depth3d8 ? 0x20000u : 0u) | ((sw_.flags & kInitRenderSceneMultisampleMode) ? 0x10000u : 0u);

    // The effect format: the init param's, else the HDR one or (+0x427) the
    // LDR one; the glare formats.
    if (!d_.ldr427) {
        if (effectFmt == 0) effectFmt = selectRenderSceneHdrFormat();
    } else if (effectFmt == 0) {
        effectFmt = d_.ldrFormat;
    }
    const bool partial = (sw_.flags >> 5) & 1;
    const bool low = ((sw_.flags >> 6) & 1) && !partial;
    d3d::Format glareFmt = init_.glareFormat;
    if (glareFmt == 0) glareFmt = selectGlareFormat(low);
    d3d::Format glarePartialFmt = init_.glarePartialFormat;
    if (glarePartialFmt == 0) {
        if (partial) glarePartialFmt = selectGlarePartialFormat();
        if (glarePartialFmt == 0 && isFX8Format(glareFmt)) glarePartialFmt = d_.ldr425 ? 29 : 0;
    }
    d_.glareFormat = glareFmt;
    d_.glarePartialFormat = glarePartialFmt;

    // A copy when the formats differ or the sizes do.
    if (sceneFmt != 0 && effectFmt != 0 && sceneFmt != effectFmt) d_.copy420 = true;
    if (d_.sceneWidth != d_.effectWidth || d_.sceneHeight != d_.effectHeight) d_.copy420 = forced = true;

    // The depth format handed to the array: the init param's, else the
    // device depth surface's (0x7fffffff, 0x1403bd04d).
    const d3d::Format depthArg = d_.depthFormat != 0 ? d_.depthFormat : RenderTextureArray::kDeviceDepthFormat;
    if (!d_.copy420) return refuse("GPUUtil_GetRenderableTileSize (0x1403d0440)");

    // +0x3fd: CheckDeviceFormat(0x80001, 3, scene format or effect format);
    // refused without the device byte +0x8c0 → a copy.
    if (d_.depthUse3fd) {
        const d3d::Format c = sceneFmt != 0 ? sceneFmt : effectFmt;
        if (!device_.checkDeviceFormat(0x80001, 3, c) && device_.capabilityByte(0x8c0) == 0) d_.copy420 = forced = true;
    }

    // +0x42a: copy and effect buffer are one texture when nothing reads the
    // render scene separately (+0x134 is set later in Initialize: 0 here
    // for a new object) and the scene fits in the effect buffer.
    d_.shared42a = false;
    const bool s134 = false;
    if (d_.copy420 && !sw_.s130 && !d_.dof128 && !sw_.s129 && !sw_.s12a && !sw_.s12b && !sw_.s12d && !sw_.s12e &&
        !sw_.s132 && !s134 && !sw_.s136 && !sw_.s138) {
        if (d_.sceneWidth <= d_.effectWidth && d_.sceneHeight <= d_.effectHeight)
            d_.shared42a = !sw_.s13d && !d_.mode8_429;
    }

    // The indices: copy 0, auxiliary copies from +0x464, the effect buffer
    // after them, auxiliary effect buffers from +0x46c.
    const std::uint32_t aux310 = static_cast<std::uint32_t>(sw_.auxRenderSceneBuffers);
    const bool ownEffect = d_.copy420 && !d_.shared42a;
    d_.copyIndex460 = 0;
    d_.auxCopies464 = aux310 != 0 ? 1 : 0;
    d_.effectIndex468 = ownEffect ? (aux310 == 0 ? 1 : aux310 + 1) : 0;
    d_.auxEffect46c = d_.effectIndex468;
    std::uint32_t count = aux310 + (ownEffect ? 2 : 1);

    // Depth of field: +0x42b = the device byte +0x8c0 (0 for aperture shape
    // 5 with CDepthOfField::GetCompositeScatterWidthGather); the auxiliary
    // effect buffers at least !+0x42b (+1 for that shape).
    d_.b42b = false;
    if (d_.dof128) {
        if (d_.apertureShape == 5) return refuse("CDepthOfField::GetCompositeScatterWidthGather");
        d_.b42b = device_.capabilityByte(0x8c0) != 0;
        const std::int32_t a = d_.b42b ? 0 : 1;
        sw_.auxEffectBuffers = std::max(a, sw_.auxEffectBuffers);
    }
    const std::int32_t auxEffect = std::max(0, sw_.auxEffectBuffers);
    if (auxEffect != 0) {
        count += static_cast<std::uint32_t>(auxEffect);
        std::uint32_t v = d_.effectIndex468;
        if (aux310 != 0) v = std::max(v, aux310 + d_.auxCopies464 - 1);
        d_.auxEffect46c = v + 1;
    }
    if (count > 20) return false; // the original's table holds 20 entries

    // The copy's format: no copy → the effect entry's view is the scene
    // format; mode 8 → the LDR format by default; otherwise the effect
    // format (or, with +0x424, the HDR one).
    d3d::Format effectView = 0;
    bool mode8 = false;
    if (!d_.copy420) {
        effectView = sceneFmt;
    } else if (!d_.a423) {
        if (sceneFmt == 0) sceneFmt = d_.srgb424 ? selectRenderSceneHdrFormat() : effectFmt;
    } else {
        if (sceneFmt == 0) sceneFmt = d_.ldrFormat;
        mode8 = true;
    }
    d3d::Format copyFmt = 0;
    d_.shareCopy = false;
    if (d_.copy420) {
        copyFmt = sceneFmt;
        if (!forced) {
            const bool same = d_.sceneWidth == d_.effectWidth && d_.sceneHeight == d_.effectHeight;
            if (!mode8 && sceneFmt == effectFmt) d_.shareCopy = same;
        }
    }
    d_.forcedCopy = forced;

    // The entries (RENDERTEXPARAM, levels 1 by default).
    RenderTexParam e[20];
    const std::uint32_t ms = d_.copy420 ? 0 : d_.multisampleType;
    const std::uint32_t q = d_.copy420 ? 0 : d_.multisampleQuality;
    if (!d_.shared42a)
        e[d_.effectIndex468] = {d_.copy420 ? 0x40000u : 0x100u, d_.effectWidth, d_.effectHeight, effectFmt, 1, ms, q,
                                effectView};
    if (d_.copy420) {
        e[d_.copyIndex460] = {0x100u | (sw_.s13d ? 0x80000000u : 0u), d_.sceneWidth, d_.sceneHeight, copyFmt, 1,
                              d_.multisampleType, d_.multisampleQuality, sceneFmt};
    }
    for (std::uint32_t i = 0; i < aux310; ++i) e[d_.auxCopies464 + i] = e[d_.copyIndex460];
    if (d_.auxEffect46c != d_.effectIndex468 && d_.auxEffect46c < count) {
        for (std::uint32_t i = d_.auxEffect46c; i < count; ++i) {
            e[i] = e[d_.effectIndex468];
            e[i].multisample = e[i].quality = 0;
            e[i].flags = (e[i].flags & ~0x100u) | 0x40000u;
        }
    }

    // Each drawn entry's multisampling is checked down with
    // CheckDeviceMultisampleMode (vtable +0x258) for its format (the view's,
    // else the texture's) and the depth format (0x7fffffff: the device
    // depth surface's; 0: D24_UNORM_S8_UINT), the quality first; at 0
    // samples the quality is 0 (0x1403bd610..0x1403bd69d).
    const d3d::Format depthCheck = [&] {
        d3d::Format d = depthArg == RenderTextureArray::kDeviceDepthFormat ? depthDesc_.format : depthArg;
        return d != 0 ? d : static_cast<d3d::Format>(0x2d);
    }();
    (void)depthCheck;
    for (std::uint32_t i = 0; i < count; ++i) {
        if (e[i].flags & 0x80000000u) continue;
        if (e[i].multisample != 0) return refuse("IGPUDevice::CheckDeviceMultisampleMode (vtable +0x258)");
        e[i].quality = 0;
    }

    d_.renderSceneFormat510 = e[d_.copyIndex460].format;
    d_.renderSceneViewFormat514 = e[d_.copyIndex460].viewFormat ? e[d_.copyIndex460].viewFormat : e[d_.copyIndex460].format;
    d_.renderBufferCount = static_cast<int>(count);
    d_.renderBufferDepthFormat = depthArg;
    renderBuffer_.initialize(static_cast<int>(count), e, depthArg, false, d_.renderBufferFlags);
    if (d_.shareCopy) return refuse("CRenderTexture::ShareRenderTexture");

    // +0x3e8: the reduce levels between a copy and the effect buffer —
    // max(0, ceil(log(max((ew+1)/cw, (eh+1)/ch)) / log(0.5)) − 1) from the
    // used sizes — each a texture of CTextureUtil's shared pool (+0x3e0):
    // from the copy's used size, (int64)(size · 0.5 + 0.99) per level, the
    // copy's format, shareable, flags 0, mask 0 (0x1403bd9bb..0x1403bda1c).
    constexpr float kRoundUp = 0.99000001f; // 0x3f7d70a4 (0x1404e0fcc)
    constexpr float kHalfStep = 0.5f;       // 0x3f000000
    TexturePool& pool = *textureUtil_.pool;
    reduce3e0_.clear();
    d_.reduceLevels3e8 = 0;
    if (d_.copyIndex460 != d_.effectIndex468) {
        const RenderTexture& c = renderBuffer_.texture(static_cast<int>(d_.copyIndex460));
        const RenderTexture& ef = renderBuffer_.texture(static_cast<int>(d_.effectIndex468));
        const float rw = static_cast<float>(static_cast<std::int32_t>(ef.usedWidth() + 1)) / static_cast<float>(c.usedWidth());
        const float rh = static_cast<float>(static_cast<std::int32_t>(ef.usedHeight() + 1)) / static_cast<float>(c.usedHeight());
        const float r = rw <= rh ? rh : rw;
        constexpr float kHalf = 0.5f; // 0x3f000000
        const float n = std::ceil(crt::logf(r) / crt::logf(kHalf));
        d_.reduceLevels3e8 = std::max(0, static_cast<std::int32_t>(n) - 1);
    }
    if (d_.reduceLevels3e8 != 0) {
        const RenderTexture& c = renderBuffer_.texture(static_cast<int>(d_.copyIndex460));
        std::uint32_t w = c.usedWidth(), h = c.usedHeight();
        for (std::int32_t i = 0; i < d_.reduceLevels3e8; ++i) {
            w = static_cast<std::uint32_t>(static_cast<std::int64_t>(static_cast<float>(w) * kHalfStep + kRoundUp));
            h = static_cast<std::uint32_t>(static_cast<std::int64_t>(static_cast<float>(h) * kHalfStep + kRoundUp));
            reduce3e0_.push_back(pool.allocateOne(w, h, c.param().format, true, 0, 0));
        }
    }

    // +0x3f8 (AUXREDUCEBUFFER): max(0, ceil(logf(16 / effect used width) /
    // logf(0.5)) − 1) levels (16.0 at 0x1404afed8), each a pair from the
    // shared pool (AllocateTextures(2, …), the effect buffer's format,
    // shareable, 0, 0) halving from the effect buffer's used size (+0x3f0).
    reduce3f0_.clear();
    if (d_.auxReduce3f8 < 0) {
        constexpr float kSixteen = 16.0f; // 0x41800000 (0x1404afed8)
        const RenderTexture& ef = renderBuffer_.texture(static_cast<int>(d_.effectIndex468));
        const float n = std::ceil(crt::logf(kSixteen / static_cast<float>(ef.usedWidth())) / crt::logf(kHalfStep));
        d_.auxReduce3f8 = std::max(0, static_cast<std::int32_t>(n) - 1);
        std::uint32_t w = ef.usedWidth(), h = ef.usedHeight();
        for (std::int32_t i = 0; i < d_.auxReduce3f8; ++i) {
            w = static_cast<std::uint32_t>(static_cast<std::int64_t>(static_cast<float>(w) * kHalfStep + kRoundUp));
            h = static_cast<std::uint32_t>(static_cast<std::int64_t>(static_cast<float>(h) * kHalfStep + kRoundUp));
            for (RenderTexture* t : pool.allocate(2, w, h, ef.param().format, true, 0, 0)) reduce3f0_.push_back(t);
        }
    }

    d_.effectFormat = effectFmt;
    d_.sceneFormat = sceneFmt;
    return true;
}

} // namespace oac::yebis
