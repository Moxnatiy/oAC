#pragma once

// PPFX::CRenderTextureArray — a set of render textures with their shared
// depth surface (GPURenderTextureArray.cpp; docs/functions/yebis.md,
// "CRenderTextureArray").

#include "yebis/render_texture.h"

#include <cstdint>
#include <memory>
#include <vector>

namespace oac::yebis {

class RenderTextureArray {
public:
    // The depth format meaning "the device's depth surface's" (+0x58).
    static constexpr d3d::Format kDeviceDepthFormat = 0x7fffffff;

    // CRenderTextureArray::Initialize (0x14040ede0): `count` textures from
    // `params` (one shared param when `shared`), the depth format, the
    // flags (+0x38: 0x10000 multisampled depth too, 0x20000 a depth texture).
    void initialize(int count, const RenderTexParam* params, d3d::Format depthFormat, bool shared,
                    std::uint32_t flags);
    // CRenderTextureArray::InitializeDevice (0x14040f710).
    bool initializeDevice(GPUDevice& device);

    // SetFramebuffer(index, with depth, clear flags, colour, depth, stencil,
    // slot, target flags, …) (0x1404103c0): −1 the current index (+0xa0),
    // else it becomes current; the texture bound in `slot` (0..3) of
    // CRenderTexture::SetFramebuffer with, `withDepth`, the array's depth
    // surface (the texture's multisample mode's; the depth texture: not
    // ported).
    bool setFramebuffer(int index, bool withDepth, std::uint32_t clearFlags, const float* colour, float depth,
                        std::uint32_t stencil, std::uint32_t slot, std::uint32_t targetFlags);
    int currentIndex() const { return current_; }
    void setCurrentIndex(int i) { current_ = i; }

    // ClearAllGPUResources(colour, depth, stencil) (0x1404104e0).
    bool clearAllGPUResources(const float* colour, float depth, std::uint32_t stencil);

    int count() const { return static_cast<int>(textures_.size()); }
    RenderTexture& texture(int i) { return *textures_[static_cast<std::size_t>(i)]; }
    const RenderTexture& texture(int i) const { return *textures_[static_cast<std::size_t>(i)]; }
    GPUSurface* depthSurface() const { return depthSurface_[0]; }

private:
    std::uint32_t flags_ = 0;              // +0x38
    std::vector<std::unique_ptr<RenderTexture>> textures_; // +0x48 (count +0x3c)
    std::vector<std::unique_ptr<RenderTexture>> mipChain_; // +0x50 (count +0x40)
    d3d::Format depthFormat_ = 0;          // +0x58
    GPUSurface* depthSurface_[2] = {};     // +0x60
    d3d::Format depthTextureFormat_ = 0;   // +0x5c: set only by the depth-texture path (not ported)
    GPUDevice* device_ = nullptr;          // +0x28
    int current_ = 0;                      // +0xa0
};

} // namespace oac::yebis
