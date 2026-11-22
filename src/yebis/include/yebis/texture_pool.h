#pragma once

// PPFX::CRenderTexturePool — render textures handed out by size, format
// and flags, shared between users that ask for a shareable one
// (GPURenderTexturePool.cpp; docs/functions/yebis.md, "CRenderTexturePool").

#include "yebis/gpu_device.h"
#include "yebis/render_texture.h"

#include <cstdint>
#include <list>
#include <memory>
#include <vector>

namespace oac::yebis {

class TexturePool {
public:
    // AllocateTextures (0x140411900): `n` textures of (width, height,
    // format). With `shareable`, the pool's shareable textures whose used
    // size and param format match and whose flags agree under `mask` are
    // taken first (in list order, as many as match up to n); the rest are
    // new CRenderTextures (+0x10 = shareable, Initialize({flags, w, h,
    // format, 1})), InitializeDevice'd at once when the pool has a device,
    // appended as owned references. A texture taken again gets +8 + 1.
    // AllocateTexture (0x1404118a0) is n = 1.
    std::vector<RenderTexture*> allocate(int n, std::uint32_t width, std::uint32_t height, d3d::Format format,
                                         bool shareable, std::uint32_t flags, std::uint32_t mask);
    RenderTexture* allocateOne(std::uint32_t width, std::uint32_t height, d3d::Format format, bool shareable,
                               std::uint32_t flags, std::uint32_t mask) {
        return allocate(1, width, height, format, shareable, flags, mask)[0];
    }
    // PostTexture (0x140411ea0): a texture the pool does not own, at the
    // front (`front`) or the back; its count + 1.
    void post(RenderTexture* t, bool front);
    // CanBeShared (0x140412020): used size, format and flags under the mask.
    static bool canBeShared(const RenderTexture& t, std::uint32_t width, std::uint32_t height, d3d::Format format,
                            std::uint32_t flags, std::uint32_t mask);
    // InitializeDevice (0x1404120e0): the device kept; every owned texture's
    // InitializeDevice in list order.
    bool initializeDevice(GPUDevice& device);
    // ClearAllGPUResources (0x140411fb0): every texture's (owned or posted)
    // CRenderTexture::ClearAllGPUResources in list order.
    bool clearAllGPUResources(const float* colour) {
        bool ok = true;
        for (const Reference& r : refs_)
            if (!r.texture->clearAllGPUResources(colour)) ok = false;
        return ok;
    }

    std::size_t size() const { return refs_.size(); }
    // The textures in list order.
    std::vector<const RenderTexture*> textures() const {
        std::vector<const RenderTexture*> v;
        for (const Reference& r : refs_) v.push_back(r.texture);
        return v;
    }

private:
    struct Reference {
        bool owned = false;      // +0x00
        RenderTexture* texture;  // +0x08
    };
    GPUDevice* device_ = nullptr;                     // +0x28
    std::list<Reference> refs_;                       // +0x38 (count +0x40)
    std::vector<std::unique_ptr<RenderTexture>> owned_;
};

} // namespace oac::yebis
