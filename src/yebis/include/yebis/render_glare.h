#pragma once

// PPFX::CRenderGlare — YEBIS's glare (bloom, star, ghost, afterimage,
// light shaft) (GPURenderGlare.cpp; docs/functions/yebis.md,
// "CRenderGlare"). Ported so far: GLAREPARAM, Initialize with
// CreateSystemObjects, InitializeDevice with CreateDeviceResources — the
// textures; the generation passes are not.

#include "yebis/gpu_device.h"
#include "yebis/render_texture.h"
#include "yebis/render_texture_array.h"
#include "yebis/texture_pool.h"

#include <cstdint>
#include <memory>
#include <vector>

namespace oac::yebis {

// GLAREPARAM (0x64 bytes; CRenderGlare keeps it at +0x38 as given and at
// +0x9c as FillDefaults leaves it — the CRenderGlare offsets are the
// param's + 0x9c). acs.pdb has no layout: the names are by use.
struct GlareParam {
    std::uint32_t flags = 0;           // 0x00: bit 0 into every texture's flags, bit 28 the alternating 0x1000000/0x2000000
    std::uint32_t effectWidth = 0, effectHeight = 0; // 0x04, 0x08
    std::uint32_t width = 0, height = 0;             // 0x0c, 0x10: the glare buffer
    bool b14 = false;                  // 0x14: makes the texture +0x2c8 — purpose not established
    float resultBlur = 0.0f;           // 0x18
    std::uint32_t resultBlurMaxWidth = 0; // 0x1c
    d3d::Format format = 0;            // 0x20
    d3d::Format partialFormat = 0;     // 0x24
    d3d::Format effectFormat = 0;      // 0x28
    std::int32_t bloomLevels = 0;      // 0x2c
    std::int32_t fullSizeLevels = 0;   // 0x30: bloom levels kept at the glare size
    std::uint32_t u34 = 0, u38 = 0, u3c = 0; // 0x34..0x3c: copied to +0x234.. — purpose not established
    std::int32_t starMaxStreaks = 0;   // 0x40
    float starSoftness = 0.0f;         // 0x44
    bool ghost = false;                // 0x48
    bool afterimage = false;           // 0x49
    bool modeLow = false;              // 0x4a: glare precision MODE_LOW
    std::int32_t effectViews = 0;      // 0x4c
    bool reduce = false;               // 0x50: reduce textures from the effect buffer (pool)
    std::uint32_t reduceRatio = 0;     // 0x54
    bool lightShaft = false;           // 0x58
    bool b59 = false;                  // 0x59: CPostEffect +0x129; makes +0x2c0 — purpose not established
    bool glareModulator = false;       // 0x5a: CPostEffect +0x139
    float imageAspect = 0.0f;          // 0x5c
    float eclipseAspect = 0.0f;        // 0x60

    // GLAREPARAM::FillDefaults (0x1404131e0).
    void fillDefaults();
};

class RenderGlare {
public:
    // One bloom level (+0x278, 0x38 bytes each).
    struct BloomLevel {
        std::int32_t reduction = 0;   // +0x00: i − fullSizeLevels + 1
        float scale = 1.0f;           // +0x04: 2^−reduction, or 1
        float radius = 0.0f;          // +0x08: 2^i · scale
        RenderTexture* source = nullptr;  // +0x10: its texture 2, else +0x248's texture 2
        RenderTexture* t0 = nullptr;      // +0x18
        RenderTexture* t1 = nullptr;      // +0x20
        RenderTexture* doubled = nullptr; // +0x28: texture 3, twice the size
        void* p30 = nullptr;              // +0x30: 0
    };

    // CRenderGlare::Initialize (0x14041c290): ValidateInitParam (width and
    // height ≥ 16, bloom levels ≤ 16, streaks ≤ 16, effect size with
    // `reduce`), the two copies, CreateSystemObjects. The device answers the
    // default glare format's query (the global ms_pDevice); `pool` is
    // CTextureUtil's shared one (+0x21608).
    bool initialize(const GlareParam& p, GPUDevice& device, TexturePool& pool);
    // CRenderGlare::InitializeDevice (0x14041ccb0) → CreateDeviceResources
    // (0x140415520).
    bool initializeDevice(GPUDevice& device);
    // ClearAllGPUResources (0x14041c400).
    bool clearAllGPUResources(const float* colour);

    const GlareParam& param() const { return p_; }
    std::int32_t reduceLevels() const { return reduceLevels_; }
    const std::vector<RenderTexture*>& reduceTextures() const { return reduce_; }
    const std::vector<BloomLevel>& bloomLevels() const { return levels_; }
    GPUTexture* radiusFadeTexture() const { return radiusFade_; }

private:
    bool createSystemObjects(GPUDevice& device, TexturePool& pool);
    bool createDeviceResources(GPUDevice& device);

    GlareParam given_;  // +0x38
    GlareParam p_;      // +0x9c
    bool b100_ = false; // +0x100
    std::int32_t reduceLevels_ = 0; // +0x260
    std::unique_ptr<RenderTextureArray> work_;        // +0x248
    std::unique_ptr<RenderTexture> partial_;          // +0x2b8
    std::unique_ptr<RenderTexture> t2c0_, t2c8_;      // +0x2c0 (b59), +0x2c8 (b14)
    std::unique_ptr<RenderTexture> blur_;             // +0x2d0 (resultBlur > 0)
    std::vector<std::unique_ptr<RenderTextureArray>> bloom_; // +0x268
    std::unique_ptr<RenderTexture> composite_;        // +0x270
    std::vector<RenderTexture*> reduce_;              // +0x258: from the shared pool
    std::unique_ptr<RenderTextureArray> star_;        // +0x280 (streaks > 0)
    std::unique_ptr<RenderTexture> star288_, star290_; // +0x288, +0x290
    std::unique_ptr<RenderTextureArray> ghost_;       // +0x298
    std::vector<std::unique_ptr<RenderTextureArray>> afterimage_; // +0x2a8, one per effect view
    std::vector<float> afterimageScale_;              // +0x2b0: 1.0 each
    std::unique_ptr<RenderTexture> shaft2d8_, shaft2e0_; // +0x2d8, +0x2e0 (light shaft)
    std::vector<BloomLevel> levels_;                  // +0x278
    GPUTexture* radiusFade_ = nullptr;                // +0x2a0 (with the ghost)

    // The parameters CreateSystemObjects sets last (0x140414f80..), by
    // offset; what each one is: not established.
    struct State {
        std::int32_t bloomLevels2e8 = 0;   // +0x2e8 = bloom levels
        float softness31c = 0.0f;          // +0x31c = star softness
        std::uint32_t u234 = 0, u238 = 0, u23c = 0; // = param 0x34..0x3c
        float f118 = 0.0f, f11c = 16.0f, f120 = 1.0f;
        float f1a4 = 0.5f, f1a8 = 1.0f, f1ac = 1.0f;
        float f314 = 1.0f, f310 = 0.00999999978f /* 0x3c23d70a */, f318 = 0.00100000005f /* 0x3a83126f */;
        float f1a0 = 1.0f, f30c = 1.0f;
        bool b320 = false;
        float f32c = 0.0f;                 // the result blur when +0x2d0 exists
        bool b1b0 = false;
        float f1b4 = 1.0f, f1b8 = 1.0f, f1bc = 1.0f, f1c0 = 1.0f;
        float f1d4 = 1.0f, f1c4 = 0.5f, f1c8 = 0.980000019f /* 0x3f7ae148 */, f1d8 = 1.0f, f1cc = 1.0f, f1d0 = 1.0f;
        float f1dc = 0.400000006f /* 0x3ecccccd */, f1e8 = 0.261799395f /* 0x3e860a92 */;
        float f1e0 = 0.400000006f, f1e4 = 1.0f;
        float f1ec = 1.0f, f1f0 = 1.0f, f1f4 = 1.0f, f1f8 = 1.0f, f1fc = 0.5f, f200 = 0.5f;
        float f2ec = 64.0f, f2f0 = 2048.0f, f2f4 = 128.0f, f2f8 = 64.0f;
        float f2fc = 1.0f, f300 = 1.0f, f304 = 1.0f, f308 = 1.0f;
        bool b150 = true;
        float f154 = 1.0f, f158 = 0.0500000007f /* 0x3d4ccccd */;
        float f160 = 1.0f, f164 = 0.0f, f168 = 0.0f;
        bool b15c = false, b16c = false;
        float f170 = 1.0f, f184 = 1.0f;
        float f174 = 0.200000003f /* 0x3e4ccccd */, f178 = 0.200000003f, f17c = 1.0f, f180 = 0.0f;
        float f188 = 0.200000003f, f18c = 0.5f, f190 = 1.0f, f194 = 0.0f;
        bool b204 = false;
        float f208 = 0.785398185f /* 0x3f490fdb */;
        float f20c = 0.0f;                 // = imageAspect / eclipseAspect
        float f210 = 1.0f, f214 = 0.0f, f218 = 0.0f;
        float f21c = 3.14159274f /* 0x40490fdb */, f220 = 1.04719758f /* 0x3f860a92 */;
        float f224 = 0.100000001f /* 0x3dcccccd */, f228 = 0.25f;
        std::int32_t i22c = 1;
        float f230 = 1.0f, f198 = 1.0f;
        std::uint32_t u240 = 0;
    } state_;

public:
    // What CPostEffect::UpdateParameters sets on the glare.
    struct Frame {
        float fov = 0.0f;        // +0x124: atanf(+0x128)·2
        float tanHalfFov = 0.0f; // +0x128
        float offX = 0.0f;       // +0x12c
        float offY = 0.0f;       // +0x130
    };
    // SetPerspectiveByFrustum (0x14041d360): a tangent ≤ 0 becomes
    // tanf(0.392699093 (0x3ec90fdb)).
    void setPerspectiveByFrustum(float tanHalfFov, float offX, float offY);
    // SetLightShaftEnable(false) (0x14041ca60): +0x1b0 = 0. (Enabling
    // needs +0xf4 and is refused by the caller.)
    void disableLightShaft() { state_.b1b0 = false; }
    // +0x150, the vignetting on (CPostEffect::UpdateParameters).
    void setVignettingOn(bool on) { state_.b150 = on; }
    // SetLightShaftEnable (0x14041ca60): on only with the param's light
    // shaft (+0xf4); false when refused.
    bool setLightShaftEnable(bool on) {
        state_.b1b0 = on && p_.lightShaft;
        return !(on && !p_.lightShaft);
    }
    // The fields CPostEffect's glare setters write directly
    // (post_effect_setters.cpp names each setter's address).
    void setGhostConcentricDistortion(float v) { state_.f198 = v; }
    void setBloomFilterThreshold(float v) { state_.f310 = v; }
    void setBloomGaussianRadiusScale(float v) { state_.f314 = v; }
    void setBloomNumLevels(std::int32_t n) {
        state_.bloomLevels2e8 = (0 < n && n <= p_.bloomLevels) ? n : p_.bloomLevels;
    }
    void setStarFilterThreshold(float v) { state_.f318 = v; }
    bool setStarSoftness(float v) {
        state_.softness31c = (0.0f < v && 0.0f < p_.starSoftness) ? v : p_.starSoftness;
        return !(p_.starSoftness <= 0.0f);
    }
    void setStarLengthFovDependence(float v) { state_.f1a4 = v; }
    void setAnamorphicLensFlareEnable(bool on) { state_.b16c = on; }
    // SetResultBlur (0x140413850): 0 without the blur texture (+0x2d0,
    // refused), the param's (+0xb4) for a negative value, else min(v, 1).
    bool setResultBlur(float v) {
        if (!blur_) {
            state_.f32c = 0.0f;
            return false;
        }
        if (v < 0.0f) state_.f32c = p_.resultBlur;
        else state_.f32c = 1.0f <= v ? 1.0f : v;
        return true;
    }
    float resultBlur() const { return state_.f32c; }
    std::int32_t bloomNumLevels() const { return state_.bloomLevels2e8; }
    const Frame& frame() const { return frame_; }
    bool vignettingOn() const { return state_.b150; }
    bool lightShaft() const { return state_.b1b0; }

private:
    Frame frame_;
};

// PPFX::GPUFillTexture_RadiusFade (0x1403de070): for the texel centre `p`
// and texel size `s` (each < 1, else 0): u = ((p.x − s.x·0.5)·(1/s.x)) /
// ((1/s.x) − 1)·2 − 1 (v alike), d = √(v² + u²) (not at 0 and 1); 1 up to
// `inner`, then (1 − d)/(1 − inner), 0 from d = 1.
float radiusFade(float px, float py, float sx, float sy, float inner);

} // namespace oac::yebis
