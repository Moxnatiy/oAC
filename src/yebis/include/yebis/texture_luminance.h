#pragma once

// PPFX::CTextureLuminance and CTextureLuminanceManage — the scene
// luminance and depth queries behind auto exposure and auto focus
// (GPUTextureLuminance.cpp; docs/functions/yebis.md, "CTextureLuminance").
// Ported so far: their textures; the analysis passes and the read-back are
// not.

#include "yebis/gpu_device.h"
#include "yebis/render_texture.h"
#include "yebis/texture_pool.h"

#include <cstdint>
#include <memory>
#include <vector>

namespace oac::yebis {

// GPUMath_AdjustTextureSizeRoundDown (0x1403cdb70): (int)pow(2.0,
// (int)(log((double)n) / log(2.0))) — the CRT's double log and pow.
std::int32_t adjustTextureSizeRoundDown(std::int32_t n);

class TextureLuminance {
public:
    // CreateSystemObjects(source, ratio, mode) (0x140431b70): its 1×1
    // render texture {0x1400, 1, 1, R8G8B8A8_UNORM}; the mode (+0x68); the
    // source's used size rounded down to powers of two; the reduce levels
    // +0x88 = max(0, ceil(logf(max(1/w, 1/h)) / logf(1/ratio)) − 1) (ratio
    // at least 2), each a texture of CTextureUtil's pool ((int64)(size /
    // ratio + 0.99), R8G8B8A8_UNORM, shareable, 0, 0).
    bool createSystemObjects(const RenderTexture& source, std::uint32_t ratio, std::uint32_t mode, TexturePool& pool);
    // InitializeDevice (0x140432b60) → CreateDeviceResources (0x140431ed0).
    bool initializeDevice(GPUDevice& device);

    std::uint32_t mode() const { return mode_; }
    std::int32_t reduceLevels() const { return reduceLevels_; }
    void setQueryCount40(std::int32_t n) { queries40_ = n; }

private:
    std::unique_ptr<RenderTexture> target_; // +0x38
    std::int32_t queries40_ = 0;            // +0x40: set by the manager
    std::int32_t queries44_ = 0;            // +0x44: the occlusion queries made
    std::uint32_t mode_ = 0;                // +0x68: ETEXLUM_ANALIZEMODE
    std::uint32_t u7c_ = 0;                 // +0x7c
    std::vector<RenderTexture*> reduce_;    // +0x80: shared pool
    std::int32_t reduceLevels_ = 0;         // +0x88
    GPUSurface* system_ = nullptr;          // +0x98: the staging surface
};

// TEXLUMMANAGE_PARAM (0x10 bytes; +0x38 of the manager).
struct TexLumManageParam {
    std::int32_t kind = 0;        // +0x00: 5 the scene luminance, 1 the scene depth
    std::uint32_t width = 0, height = 0; // +0x04, +0x08
    std::uint32_t ratio = 0;      // +0x0c: the reduce ratio (0 → 2)
};

class TextureLuminanceManage {
public:
    // Initialize (0x140433110) → CreateSystemObjects (0x140432ea0): the
    // param; a CTextureLuminance (+0x48); its render texture (+0x50)
    // {0x400, w, h, R8G8B8A8_UNORM}; the luminance's +0x40 = kind 0 → 0,
    // 1 → 3, else kind − 1; its CreateSystemObjects(+0x50, ratio, 0).
    bool initialize(const TexLumManageParam& p, TexturePool& pool);
    // InitializeDevice (0x1404339e0): +0x50's, then the luminance's; the
    // history state reset (+0x500 = 4, +0x504 = 0.25, +0x508 = 2, 17
    // entries — not ported).
    bool initializeDevice(GPUDevice& device);
    // InitializeValue (0x140433820): the history (+0x64.., 17 entries) set
    // from the value, colour and four scales — taken from CPostEffect's
    // defaults (+0x6f4, +0x52c, +0x530), not ported yet —, then with
    // `fill` the target's ColorFill(null, −1): the part ported.
    bool initializeValueFill() { return target_ ? target_->colorFill(nullptr, -1) : false; }

    const TexLumManageParam& param() const { return p_; }
    const TextureLuminance& luminance() const { return luminance_; }

private:
    TexLumManageParam p_;
    TextureLuminance luminance_;              // +0x48
    std::unique_ptr<RenderTexture> target_;   // +0x50
};

} // namespace oac::yebis
