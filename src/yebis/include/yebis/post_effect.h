#pragma once

// PPFX::CPostEffect — YEBIS's effect graph (GPUPostEffect.cpp;
// docs/functions/yebis.md, "CPostEffect::Initialize"). Ported so far:
// Initialize's flag section, CTextureUtil's device resources at their
// place, the format selection, the render buffer, the effect colour/alpha
// work textures, the GLAREPARAM and CRenderGlare, the depth-of-field
// filter format check, and the InitializeDevice calls up to the glare's.

#include "yebis/acs_image.h"
#include "yebis/depth_of_field.h"
#include "yebis/gpu_device.h"
#include "yebis/gpu_math.h"
#include "yebis/post_effect_image.h"
#include "yebis/post_effect_init.h"
#include "yebis/render_glare.h"
#include "yebis/render_texture_array.h"
#include "yebis/texture_luminance.h"
#include "yebis/texture_util.h"

#include <cstdint>
#include <map>
#include <memory>
#include <string>

namespace oac::yebis {

// PPFX::PFX_INITPARAM (acs.pdb, 0xfc bytes; offsets beside the fields).
// The defaults are PFX_INITPARAM::Initialize's.
struct PfxInitParam {
    std::int32_t effectViews = 1;                 // 0x00
    d3d::Format effectBufferFormat = 0;           // 0x04
    d3d::Format renderSceneFormat = 0;            // 0x08
    d3d::Format depthStencilFormat = 0;           // 0x0c
    std::uint32_t effectBufferWidth = 0, effectBufferHeight = 0;   // 0x10, 0x14
    std::uint32_t renderSceneWidth = 0, renderSceneHeight = 0;     // 0x18, 0x1c
    float aspectRatio = 0.0f;                     // 0x20
    float imageSensorAspectRatioScale = 0.0f;     // 0x24
    std::int32_t tonemapResampleFilter = -1;      // 0x28
    std::int32_t multisamples = 1;                // 0x2c
    std::int32_t multisampleQuality = 0;          // 0x30
    std::int32_t auxiliaryRenderSceneBuffers = 0; // 0x34
    std::int32_t auxiliaryEffectBuffers = 0;      // 0x38
    std::uint32_t effectBufferCriterionWidth = 0; // 0x3c
    float glareWidthScale = 0.0f;                 // 0x40
    std::uint32_t glareWidth = 0;                 // 0x44
    float glareAspectRatioScale = 0.0f;           // 0x48
    std::uint32_t glareBloomLevels = 0;           // 0x4c
    d3d::Format glareFormat = 0;                  // 0x50
    d3d::Format glarePartialFormat = 0;           // 0x54
    float glareResultBlur = 0.25f;                // 0x58
    std::uint32_t glareResultBlurMaxWidth = 0;    // 0x5c
    bool glareGhost = true;                       // 0x60
    bool glareAfterimage = true;                  // 0x61
    std::uint32_t glareStarMaxStreaks = 8;        // 0x64
    float glareStarSoftness = 0.25f;              // 0x68
    d3d::Format glareModulatorFormat = 0;         // 0x6c
    float depthOfFieldWidthScale = 0.0f;          // 0x70
    std::uint32_t depthOfFieldWidth = 0;          // 0x74
    std::uint32_t depthOfFieldApertureLevels = 0; // 0x78
    float depthOfFieldEclipseAspectRatioScale = 0.0f; // 0x7c
    std::int32_t depthOfFieldEdgeQuality = -1;    // 0x80
    std::int32_t apertureLevelCombination = -1;   // 0x84
    std::int32_t apertureLevelBuffers[7][2] = {{-1, -1}, {-1, -1}, {-1, -1}, {-1, -1}, {-1, -1}, {-1, -1}, {-1, -1}}; // 0x88
    d3d::Format apertureFilterFormat = 0;         // 0xc0
    std::int32_t apertureShape = -1;              // 0xc4
    float apertureCorrugation = 0.850000024f;     // 0xc8 (0x3f59999a)
    float apertureCorrugationShift = 0.75f;       // 0xcc
    std::uint32_t apertureResultBlurWidth = 0;    // 0xd0
    float apertureResultBlurScale = 0.0f;         // 0xd4
    bool apertureResultBlurModify = false;        // 0xd8
    float motionBlurVelocityWidthScale = 0.0f;    // 0xdc
    std::uint32_t motionBlurVelocityWidth = 0;    // 0xe0
    d3d::Format motionBlurVelocityFormat = 0;     // 0xe4
    float ambientOcclusionWidthScale = 0.0f;      // 0xe8
    std::uint32_t ambientOcclusionWidth = 0;      // 0xec
    std::uint32_t maxParticles = 0x100;           // 0xf0
    bool renderSceneAdditionalBuffer = false;     // 0xf4
    std::int32_t alphaOutput = 0;                 // 0xf8
};

class PostEffect {
public:
    PostEffect(GPUDevice& device, const AcsImage& acs) : device_(device), acs_(acs) {}

    // CPostEffect::Initialize (0x1403bbb80) — as far as ported. The
    // device must be initialised (IGPUDevice::CreateDevice) by the caller.
    // False where the original fails, and where a path not ported yet is
    // reached (`notPorted()` names it).
    bool initialize(const PfxInitParam& init, int glareQuality, int dofQuality, std::uint32_t flags);

    // CPostEffect::SetEffectSource (0x1403c7150): the view's render
    // texture (registered on first use) at +0x58, the source kind at +0x60.
    bool setEffectSource(d3d::ShaderResourceView* srv, std::uint32_t width, std::uint32_t height, d3d::Format format,
                         std::int32_t kind = 0);
    // CPostEffect::SetDepthFactorSource(source, view, w, h, format, factor
    // format, scale, offset) (0x1403cb120) → (source, render texture,
    // texture, …) (0x1403caf70). EPFX_DEPTHFACTORSOURCE: R 0, G 1, B 2, A 3,
    // DEPTHTEXTURE 8, AUTO 9; EPFX_DEPTHFACTORFORMAT: DEPTHVALUE 0 …, AUTO 5.
    bool setDepthFactorSource(std::int32_t source, d3d::ShaderResourceView* srv, std::uint32_t width,
                              std::uint32_t height, d3d::Format format, std::int32_t factorFormat, float scale,
                              float offset);
    struct DepthFactor {
        bool set6c9 = false;                 // +0x6c9
        RenderTexture* renderTexture = nullptr; // +0x400
        GPUTexture* texture = nullptr;       // +0x50
        std::int32_t source = 0;             // +0x408
        std::int32_t format = 0;             // +0x40c
        float scale = 0.0f, offset = 0.0f;   // +0x410, +0x414
        float inverseScale = 0.0f, negOffsetOverScale = 0.0f; // +0x418, +0x41c
    };
    const DepthFactor& depthFactor() const { return depthFactor_; }
    const PostEffectImage& image() const { return img_; }
    RenderTexture* effectSource() const { return effectSource_; }

    const InitSwitches& switches() const { return sw_; }
    const PfxInitParam& initParam() const { return init_; } // the copy at +0x2dc
    RenderTextureArray& renderBuffer() { return renderBuffer_; }
    RenderTextureArray* effectColorAlphaWork() { return sw_.s13c ? &effectColorAlphaWork_ : nullptr; }
    const RenderGlare& glare() const { return glare_; }
    const GlareParam& glareParam() const { return glareParam_; }
    const DepthOfField& depthOfField() const { return dof_; }
    const DofParam& dofParam() const { return dofParam_; }
    const TextureUtilResources& textureUtil() const { return textureUtil_; }
    const std::string& notPorted() const { return notPorted_; }

    // The derived fields, by their CPostEffect offsets.
    struct Derived {
        bool copy420 = false;    // +0x420: the render scene has its own buffer
        bool a421 = false, a422 = false, a423 = false; // +0x421..+0x423: flag bits 2, 1, 3
        bool srgb424 = false;    // +0x424
        bool ldr425 = false;     // +0x425: the LDR format is sRGB
        bool any426 = false;     // +0x426: any of +0x421..+0x423
        bool ldr427 = false;     // +0x427: the effect buffer is LDR
        bool b428 = false;       // +0x428: purpose not established
        bool mode8_429 = false;  // +0x429: multisample mode 8 forced the copy
        bool shared42a = false;  // +0x42a: copy and effect buffer are one
        bool b42b = false;       // +0x42b: the device byte +0x8c0 for depth of field
        bool depth3d8 = false;   // +0x3d8: a depth texture
        bool dof128 = false;     // +0x128: depth of field (quality ≥ 0)
        bool depthFactor3fc = false; // +0x3fc: DEPTHFACTORSOURCETEXTURE
        bool depthUse3fd = false;    // +0x3fd
        bool forcedCopy = false;     // cVar42 (a register): the copy is not for a format alone
        bool shareCopy = false;      // local_7b8: ShareRenderTexture(effect, copy)
        std::int32_t auxReduce3f8 = 0;   // +0x3f8
        std::int32_t reduceLevels3e8 = 0; // +0x3e8
        std::uint32_t effectWidth = 0, effectHeight = 0, sceneWidth = 0, sceneHeight = 0;
        std::int32_t glareQuality = 0, dofQuality = 0;
        std::int32_t dofEdgeQuality = 0, apertureShape = 0; // the table at 0x141521698, or the init param's
        d3d::Format effectFormat = 0, sceneFormat = 0, depthFormat = 0, glareFormat = 0, glarePartialFormat = 0;
        d3d::Format ldrFormat = 28;
        d3d::Format apertureFilterFormat = 0; // checked for depth of field
        std::uint32_t criterionWidth = 0;
        std::uint32_t glareWidth = 0, glareHeight = 0;
        std::uint32_t dofWidth = 0, dofHeight = 0;
        std::uint32_t multisampleType = 0, multisampleQuality = 0;
        std::uint32_t copyIndex460 = 0, auxCopies464 = 0, effectIndex468 = 0, auxEffect46c = 0;
        d3d::Format renderSceneFormat510 = 0, renderSceneViewFormat514 = 0;
        int renderBufferCount = 0;
        std::uint32_t renderBufferFlags = 0;
        d3d::Format renderBufferDepthFormat = 0;
    };
    const Derived& derived() const { return d_; }
    const PixelContainerDesc& backBufferDesc() const { return backBufferDesc_; }

private:
    bool selectRenderBuffer();
    bool makeGlareParam();
    bool makeDofParam();
    void writeInitializeImage();
    // The parameter defaults (0x1403bfaa0..0x1403c06a4) and the setters
    // they call (post_effect_params.cpp).
    void applyParameterDefaults();

public:
    // The parameter setters, by the IPfxBaseContext names Kunos calls
    // (post_effect_params.cpp, post_effect_setters.cpp); each at the
    // CPostEffect address its comment names. False where the original
    // returns a failure.
    void setRenderScenePerspective(float nearZ, float farZ, float fov);
    void setRenderScenePreviousPerspective(float nearZ, float farZ, float fov);
    bool setRenderSceneParameters(float nearZ, float farZ, float fov, float frameTime, float timeScale);
    bool setGlareParameters(float a, float b, std::int32_t brightPass, float scale);
    bool setTonemapParameters(float p1, float p2, std::int32_t tonemap, float p4, float p5);
    void setCharacteristicCurveParameters(float v);
    void setTonemapImageSensorSensitivity(const float s[9]);
    void setVignetteParameters(float a, float b);
    void setDepthOfFieldByDiameter(float a, float b, float c);
    bool setTonemapResampleFilter(std::int32_t filter, float scale);
    bool setAlphaOutputParameters(std::int32_t mode, float value);
    bool setMultisampleMode(std::int32_t mode);
    void initializeMatrix(std::int32_t i);
    bool setDepthFactorRangeFloatOptimizeEnable(bool on);
    bool setApertureAiryDiscEnable(bool on);
    bool setRenderSceneCameraMatrix(const float* m, bool rightHanded);
    bool setRenderSceneViewMatrix(const float* m, bool rightHanded);
    bool setAutoExposureEnable(std::int32_t view, bool on);
    float getAutoExposureAdjusted(std::int32_t view) const;
    bool setAutoExposureDelay(std::int32_t view, std::int32_t mode, float delay);
    bool setAutoExposureRange(std::int32_t view, float lo, float hi);
    bool setAutoExposureMeteringArea(std::int32_t view, float w, float h, float x, float y);
    bool setAutoExposureMiddleGray(std::int32_t view, float gray, float b);
    bool setTonemapViewportScale(float sx, float sy, float ox, float oy);
    bool setHeatShimmerParticleEnable(bool on);
    bool setDepthOfFieldEnable(bool on);
    bool setLightShaftEnable(bool on);
    bool setChromaticAberrationEnable(bool on, bool b);
    bool setFeedbackEnable(bool on);
    bool setGlareShape(std::int32_t shape);
    bool setGlareGhostConcentricDistortion(float v);
    bool setGlareBloomFilterThreshold(float v);
    bool setGlareBloomGaussianRadiusScale(float v);
    bool setGlareBloomLuminanceGamma(float v);
    bool setGlareBloomNumLevels(std::int32_t n);
    bool setGlareGenerationRangeScale(float v);
    bool setGlareStarFilterThreshold(float v);
    bool setGlareStarSoftness(float v);
    bool setGlareStarLengthFovDependence(float v);
    bool setGlareResultBlur(float v);
    bool setGlareAnamorphicLensFlareEnable(bool on);
    bool setLensDistortionEnable(bool on);
    bool multiplyMatrixColorSaturation(std::int32_t matrix, float s);
    const std::vector<AutoExposureParams>& autoExposure() const { return aeParams_; }

private:
    // UpdateParameters (0x1403b9d70) and its parts (post_effect_update.cpp);
    // false on a path not ported (`notPorted()`).
    bool updateParameters();
    void updateChangeFormat();
    bool updateDofOptical();
    void updateDofFactorStore();
    bool updateBase();
    bool updateTonemapDestination();
    // The render buffer's texture at the index in the image's `indexOffset`
    // (−1 the current one); null past the count.
    const RenderTexture* renderBufferTexture(std::size_t indexOffset) const;
    // RegisterDeviceTexture (0x1403afd00): the view's IGPUTexture (+0xb0,
    // made through IGPUDevice::CreateTexture vtable +0x1e0 with (w, h, 0,
    // 0, format)) and its CRenderTexture (+0xc0, InitializeDeviceTexture),
    // each made on first use.
    bool registerDeviceTexture(d3d::ShaderResourceView* srv, std::uint32_t width, std::uint32_t height,
                               d3d::Format format, GPUTexture** texture, RenderTexture** renderTexture);
    bool setDepthFactorSource(std::int32_t source, RenderTexture* rt, GPUTexture* tex, std::int32_t factorFormat,
                              float scale, float offset);
    d3d::Format selectRenderSceneHdrFormat();
    d3d::Format selectGlareFormat(bool low);
    d3d::Format selectGlarePartialFormat();
    bool refuse(const char* what);

    GPUDevice& device_;
    const AcsImage& acs_;
    PfxInitParam init_;
    std::uint32_t flagsArg_ = 0; // +0x1d8
    InitSwitches sw_;
    Derived d_;
    PixelContainerDesc backBufferDesc_;  // +0x30
    PixelContainerDesc depthDesc_;       // +0x38
    TextureUtilResources textureUtil_;   // the CTextureUtil singleton's
    RenderTextureArray renderBuffer_;          // m_pRenderBuffer (+0x100)
    RenderTextureArray effectColorAlphaWork_;  // m_pEffectColorAlphaDestinationWork (+0x118)
    std::vector<RenderTexture*> reduce3e0_;    // +0x3e0: the copy's reduce chain (shared pool)
    std::vector<RenderTexture*> reduce3f0_;    // +0x3f0: AUXREDUCEBUFFER pairs (shared pool)
    RenderGlare glare_;                        // m_pRenderGlare (+0x108)
    GlareParam glareParam_;                    // the GLAREPARAM handed to it
    DepthOfField dof_;                         // m_pDepthOfField (+0x110)
    // Per effect view: m_pAutoExposureParam[i].m_pQuerySceneLuminance (+0x1c8
    // + i·0x68 + 0x60), m_pAutoFocusParam[i].m_pQuerySceneDepth (+0x1d0 + i·0x48 + 0x40).
    std::vector<std::unique_ptr<TextureLuminanceManage>> sceneLuminance_, sceneDepth_;
    DofParam dofParam_;                        // the DOFPARAM handed to it
    std::string notPorted_;
    bool initialized_ = false;
    PfxInitParam givenInit_;                 // +0x1e0: the init param as given
    PostEffectImage img_;                    // the object's bytes (post_effect_params.cpp)
    std::vector<AutoExposureParams> aeParams_; // +0x1c8, per view
    std::vector<AutoFocusParams> afParams_;    // +0x1d0, per view
    std::map<d3d::ShaderResourceView*, GPUTexture*> deviceTextures_;                          // +0xb0
    std::map<d3d::ShaderResourceView*, std::unique_ptr<RenderTexture>> deviceRenderTextures_; // +0xc0
    RenderTexture* effectSource_ = nullptr;  // +0x58
    std::int32_t effectSourceKind_ = 0;      // +0x60
    DepthFactor depthFactor_;
};

} // namespace oac::yebis
