#pragma once

// PPFX::CRenderTexture — a render target with its mip levels
// (GPURenderTexture.cpp; docs/functions/yebis.md, "CRenderTexture").

#include "yebis/gpu_device.h"

#include <cstdint>
#include <vector>

namespace oac::yebis {

// RENDERTEXPARAM (0x20 bytes; CRenderTexture +0x38).
struct RenderTexParam {
    std::uint32_t flags = 0;
    std::uint32_t width = 0, height = 0;
    d3d::Format format = 0;
    std::uint32_t levels = 1;
    std::uint32_t multisample = 0, quality = 0;
    d3d::Format viewFormat = 0;
};

class RenderTexture {
public:
    // CRenderTexture::Initialize (0x1403d1f50).
    void initialize(const RenderTexParam& p);
    // CRenderTexture::InitializeDevice (0x1403d23b0) →
    // CreateDeviceResources (0x1403d1280).
    bool initializeDevice(GPUDevice& device);
    // CRenderTexture::InitializeDeviceTexture (0x1403d24d0; vtable +0x28):
    // an existing texture taken: its level count, level surfaces and their
    // viewports; for a render-target texture (usage bit 0) the render and
    // resolve surfaces = level 0's; the param {0, w, h, the texture's pixel
    // format, levels}; the used size; not a power of two → +0x74 |= 2;
    // +0x6c = 0, +0x70 = 1. (The texture-coordinate scale/offset: not
    // ported, as for Initialize.)
    bool initializeDeviceTexture(GPUDevice& device, GPUTexture& texture);

    // ColorFill (0x1403d2ff0); ClearAllGPUResources (0x1403d3390) is
    // ColorFill(colour, −1). False before InitializeDevice.
    bool colorFill(const float* colour, int level);
    bool clearAllGPUResources(const float* colour) { return colorFill(colour, -1); }

    // SetRenderTarget(slot, flags, first, level, …) (0x1403d33a0): the
    // level's surface bound through IGPUDevice::SetRenderTarget (vtable
    // +0x30), this texture current in the slot (ms_apCurrentRenderTexture,
    // ms_uiRenderTextureLevel); for the first with a border, a level size
    // other than the used size >> level, or a depth range other than 0..1,
    // the viewport {offset + border, used >> level, +0x6c, +0x70} (vtable
    // +0x78). Resolving the slot's previous texture (no device calls
    // without multisampling) and tiling: not ported.
    bool setRenderTarget(std::uint32_t slot, std::uint32_t flags, bool first, std::uint32_t level);
    // The static SetFramebuffer(n, textures[], depth surface, depth
    // texture, clear flags, colour, depth, stencil, target flags, …)
    // (0x1403d3d60; the four-texture form 0x1403ce3e0 calls it with 8):
    // every current texture resolved and dropped; the depth surface set
    // (vtable +0x38); per slot the texture's SetRenderTarget(slot, flags |
    // 6, first) or, without one, IGPUDevice::SetRenderTarget(slot, null);
    // with clear flags, Clear(flags & ~3 | 1 with a depth surface, | 2 for
    // D32_FLOAT_S8X24 or D24_UNORM_S8_UINT, colour, depth, stencil).
    static bool setFramebuffer(GPUDevice& device, int n, RenderTexture* const* textures, GPUSurface* depth,
                               std::uint32_t clearFlags, const float* colour, float clearDepth, std::uint32_t stencil,
                               std::uint32_t targetFlags);
    // SetDepthStencilSurface(surface, texture) (0x1403d4080): the device's
    // (vtable +0x38); the depth texture kept.
    static bool setDepthStencilSurface(GPUDevice& device, GPUSurface* surface);
    static RenderTexture* current(std::uint32_t slot) { return current_[slot]; }

    const RenderTexParam& param() const { return param_; }
    std::uint32_t createFlags() const { return createFlags_; }
    // The used size (+0x5c, +0x60): the param's, set by Initialize.
    std::uint32_t usedWidth() const { return usedWidth_; }
    std::uint32_t usedHeight() const { return usedHeight_; }
    // +0x10: a pool texture others may share (CRenderTexturePool).
    bool shareable() const { return shareable_; }
    void setShareable(bool s) { shareable_ = s; }
    // +0x08: the reference count the pool and its users raise.
    void addReference() { ++references_; }
    std::int32_t references() const { return references_; }
    GPUTexture* texture() const { return texture_; }
    // The surface drawn into (+0xb8): level 0 unless a separate one exists.
    GPUSurface* renderSurface() const { return renderTarget_; }
    // The level viewports {0, 0, w, h, 0, 1} (+0x80).
    const std::vector<GPUViewport>& levelViewports() const { return levels_; }
    std::uint32_t state() const { return state_; }

private:
    bool createDeviceResources(GPUDevice& device);

    std::int32_t references_ = 1;     // +0x08: 1 from CGPUResourceManage's constructor (0x1403dd6d0)
    bool shareable_ = false;          // +0x10: set by the pool for its own; no constructor writes it
                                      // (0x1403dd6d0, 0x1403d1180), so a posted texture's value is not established
    RenderTexParam param_;            // +0x38
    std::uint32_t createFlags_ = 0;   // +0x58
    std::uint32_t usedWidth_ = 0, usedHeight_ = 0; // +0x5c, +0x60
    std::uint32_t state_ = 0;         // +0x74: bit 1 not a power of two
    d3d::Format rtvFormat_ = 0;       // +0x78
    std::uint32_t border_ = 0;        // +0x9c
    GPUTexture* texture_ = nullptr;   // +0xa8
    GPUSurface* level0_ = nullptr;    // +0xb0
    GPUSurface* renderTarget_ = nullptr; // +0xb8
    GPUSurface* resolve_ = nullptr;   // +0xc0
    std::vector<GPUViewport> levels_; // +0x80 (count at +0x98)
    GPUDevice* device_ = nullptr;     // +0x28 (CGPUResourceManage)
    float depthMin_ = 0.0f, depthMax_ = 1.0f; // +0x6c, +0x70
    std::uint32_t offsetX_ = 0, offsetY_ = 0; // +0x64, +0x68
    // The statics ms_apCurrentRenderTexture[8], ms_uiRenderTextureLevel[8].
    static RenderTexture* current_[8];
    static std::uint32_t currentLevel_[8];
};

} // namespace oac::yebis
