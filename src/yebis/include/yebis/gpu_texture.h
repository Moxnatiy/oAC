#pragma once

// PPFX::IGPUTexture — a 2D texture with one IGPUSurface per mip level
// (GPUInterfaceTexture.cpp; docs/functions/yebis.md, "IGPUTexture").

#include "yebis/d3d.h"
#include "yebis/gpu_surface.h"

#include <cstdint>
#include <vector>

namespace oac::yebis {

class GPUDevice;

// The `usage` argument of IGPUDevice::CreateTexture: bit 0 a render
// target, bit 1 a depth-stencil (both make the storage TYPELESS); the
// `flags` argument: bit 0 a staging (CPU-read) texture.
enum : std::uint32_t { kTextureRenderTarget = 1, kTextureDepthStencil = 2, kTextureStaging = 1 };

class GPUTexture {
public:
    // IGPUTexture::CreateTexture (0x140436c50); null where it fails.
    static GPUTexture* create(GPUDevice& device, std::uint32_t width, std::uint32_t height, std::uint32_t levels,
                              d3d::Format format, std::uint32_t multisample, std::uint32_t quality,
                              std::uint32_t usage, std::uint32_t flags);
    // IGPUTexture::CreateTexture_D3DTexture (0x140436f50): an application's
    // view wrapped — RegisterD3DTexture(view, srgb) (vtable +0x48; the bool
    // is not read in its decompilation); null on failure.
    static GPUTexture* createFromView(GPUDevice& device, d3d::ShaderResourceView* srv, bool srgb);

    // IGPUTexture::SetImage2D (0x140436bd0): the level's surface takes the
    // pixels (UpdateSubresource).
    bool setImage2D(const void* data, std::uint32_t level, std::uint32_t slice, bool flag);
    // IGPUBaseTexture::SetSamplerStateMode (0x140436580): modes < 0x10.
    bool setSamplerStateMode(std::uint32_t mode);
    // SetSamplerStateMode_Filter (0x1404365b0; vtable +0x78): filter < 4
    // into bits 0..1; SetSamplerStateMode_Address (0x1404365e0; +0x80):
    // address < 4 into bits 2..3 — both through SetSamplerStateMode.
    bool setSamplerStateModeFilter(std::uint32_t filter);
    bool setSamplerStateModeAddress(std::uint32_t address);

    std::uint32_t levelCount() const { return levelCount_; }
    GPUSurface* level(std::uint32_t i) const { return levels_[i]; }
    const ResourceDesc& resourceDesc() const { return resource_; }
    const PixelContainerDesc& pixelDesc() const { return pixel_; }
    std::uint32_t samplerStateMode() const { return samplerMode_; }
    std::uint32_t usageFlags() const { return usageFlags_; } // +0x24: 1 render target, 2 depth-stencil
    d3d::ShaderResourceView* srv() const { return srv_; }
    d3d::Resource* d3dResource() const { return d3dResource_; }
    std::uint32_t tag() const { return tag_; }

private:
    explicit GPUTexture(GPUDevice& device) : device_(device) {}
    bool registerD3DTexture(d3d::ShaderResourceView* srv);
    bool createLevelSurfacesAttachToTexture();
    bool checkSetImage2D(const void* data, std::uint32_t level, std::uint32_t slice) const;

    GPUDevice& device_;
    std::uint32_t resourceKind_ = 3;         // +0x10
    std::uint32_t objectType_ = 0xffffffffu; // +0x14
    bool created_ = false;                   // +0x20: 1 once CreateTexture made it
    std::uint32_t usageFlags_ = 0;           // +0x24
    std::uint32_t tag_ = 0;                  // +0x28
    d3d::Resource* d3dResource_ = nullptr;   // +0x30
    ResourceDesc resource_;                  // +0x38
    PixelContainerDesc pixel_;               // +0xa8
    std::uint32_t deviceFormatSupport_ = 0, formatSupport_ = 0; // +0xc0, +0xc4
    d3d::ShaderResourceView* srv_ = nullptr; // +0xd8
    std::uint32_t samplerMode_ = 0xffffffffu; // +0xe0
    std::uint32_t levelCount_ = 0;            // +0xe4
    std::vector<GPUSurface*> levels_;         // +0xe8
};

} // namespace oac::yebis
