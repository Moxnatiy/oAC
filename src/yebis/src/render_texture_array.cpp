#include "yebis/render_texture_array.h"

#include "core/crt.h"

#include <cmath>

namespace oac::yebis {

void RenderTextureArray::initialize(int count, const RenderTexParam* params, d3d::Format depthFormat, bool shared,
                                    std::uint32_t flags) {
    textures_.clear();
    mipChain_.clear();
    flags_ = flags;
    for (int i = 0; i < count; ++i) {
        RenderTexParam p = shared ? params[0] : params[i];
        // A multisampled texture with flag bit 8 resolves (0x200) unless
        // the array keeps multisampled depth (0x10000).
        if ((p.multisample != 0 || p.quality != 0) && (p.flags & 0x100) && !(flags & 0x10000)) p.flags |= 0x200;
        textures_.push_back(std::make_unique<RenderTexture>());
        textures_.back()->initialize(p);
    }
    // The first texture that is drawn (flag bit 31 clear) with more than
    // one level gets a chain of single-level textures: ceil(log2(width))
    // of them, each 2^(ceil(log2 w) − 1) × 2^(ceil(log2 h) − 1) (the same
    // size for all, as the binary computes it), flags 1.
    for (const auto& t : textures_) {
        const RenderTexParam& p = t->param();
        if ((p.flags & 0x80000000u) || p.levels == 1) continue;
        if (p.width > 1 && p.height > 1) {
            const float two = crt::logf(2.0f);
            const float lw = std::ceil(crt::logf(static_cast<float>(p.width)) / two);
            const float lh = std::ceil(crt::logf(static_cast<float>(p.height)) / two);
            const int n = static_cast<int>(static_cast<std::int64_t>(lw));
            for (int i = 0; i < n; ++i) {
                RenderTexParam m;
                m.flags = 1;
                m.width = 1u << ((static_cast<int>(static_cast<std::int64_t>(lw)) - 1) & 0x1f);
                m.height = 1u << ((static_cast<int>(static_cast<std::int64_t>(lh)) - 1) & 0x1f);
                m.format = p.format;
                m.levels = 1;
                mipChain_.push_back(std::make_unique<RenderTexture>());
                mipChain_.back()->initialize(m);
            }
        }
        break;
    }
    depthFormat_ = depthFormat;
}

// CRenderTextureArray::InitializeDevice: the textures, the chain, then
// one depth surface as large as the largest texture drawn into (flag bit
// 31 and 0x40000 clear), of the array's depth format (0 makes none; the
// device's depth surface's for kDeviceDepthFormat — D24_UNORM_S8_UINT
// (0x2d) when there is none), multisampled as the last such texture;
// attached as slot 8 of every texture surface of its size. Not ported:
// tiled textures, the second (multisampled-depth) pass, a depth texture
// (flags 0x20000), reusing the device's depth surface.
bool RenderTextureArray::initializeDevice(GPUDevice& device) {
    device_ = &device;
    if (textures_.empty()) return true;
    if (textures_[0]->texture() && textures_[0]->renderSurface()) return true;
    for (auto& t : textures_)
        if (!t->initializeDevice(device)) return false;
    for (auto& t : mipChain_)
        if (!t->initializeDevice(device)) return false;

    std::int32_t ms = -1, quality = -1;
    for (const auto& t : textures_)
        if (!(t->param().flags & 0x40000)) ms = static_cast<std::int32_t>(t->param().multisample), quality = static_cast<std::int32_t>(t->param().quality);
    if (ms == -1) ms = static_cast<std::int32_t>(textures_[0]->param().multisample), quality = static_cast<std::int32_t>(textures_[0]->param().quality);
    const bool depthTexture = (flags_ & 0x20000) && device.capabilityByte(0x8c3) != 0 && ms == 0;

    std::uint32_t w = 0, h = 0;
    bool any = false;
    for (const auto& t : textures_) {
        const std::uint32_t f = t->param().flags;
        if ((f & 0x80000000u) || (f & 0x40000)) continue;
        any = true;
        const GPUViewport& v = t->levelViewports()[0];
        if (v.width > w) w = v.width;
        if (v.height > h) h = v.height;
    }
    if (!any) return true;
    d3d::Format fmt = depthFormat_;
    if (fmt == kDeviceDepthFormat) fmt = (depthTexture || !device.depthStencil()) ? 0x2d : device.depthStencil()->pixelDesc().format;
    if (fmt != 0 && !depthSurface_[0]) {
        std::uint32_t tag = 0;
        for (const auto& t : textures_) {
            const GPUSurface* s = t->renderSurface();
            if (s && s->pixelDesc().width == w && s->pixelDesc().height == h && (s->tag() & 0x10000000)) tag |= 0x10000000;
            if (t->param().flags & 0x800) tag |= 0x100;
        }
        if (depthTexture) return false; // the depth-texture path: not ported
        depthSurface_[0] = device.createDepthStencilSurface(w, h, fmt, static_cast<std::uint32_t>(ms),
                                                            static_cast<std::uint32_t>(quality), tag);
        if (!depthSurface_[0]) return false;
    }
    if (depthSurface_[0]) {
        const PixelContainerDesc& d = depthSurface_[0]->pixelDesc();
        for (auto& t : textures_) {
            GPUSurface* s = t->renderSurface();
            if (s && s->pixelDesc().width == d.width && s->pixelDesc().height == d.height &&
                s->pixelDesc().multisampleType == d.multisampleType && s->pixelDesc().quality == d.quality)
                s->attachFramebuffer(8, depthSurface_[0]); // vtable +0x48
        }
    }
    return true;
}

bool RenderTextureArray::setFramebuffer(int index, bool withDepth, std::uint32_t clearFlags, const float* colour,
                                        float depth, std::uint32_t stencil, std::uint32_t slot,
                                        std::uint32_t targetFlags) {
    if (index == -1) index = current_;
    current_ = index;
    if (!device_) return false;
    GPUSurface* ds = withDepth ? depthSurface_[0] : nullptr;
    RenderTexture* t = index < count() ? textures_[static_cast<std::size_t>(index)].get() : nullptr;
    RenderTexture* slots[4] = {};
    if (slot < 4) slots[slot] = t;
    return RenderTexture::setFramebuffer(*device_, 4, slots, ds, clearFlags, colour, depth, stencil, targetFlags);
}

// ClearAllGPUResources (0x1404104e0): render target 0 and the depth surface
// kept; per created texture and level: SetRenderTarget(0, the level's
// surface) (the render surface of the same level skipped as the same
// surface), the array's depth surface — dropped when smaller than the
// level or of other multisampling — via SetDepthStencilSurface, Clear(
// 0x10000000 | 1 with depth | 2 with stencil bits (DoesHaveGPUStencilBits
// 0x1404115d0: +0x5c is D32_FLOAT_S8X24 or D24_UNORM_S8_UINT — +0x5c is
// only set by the depth-texture path), colour, depth, stencil); each chain
// texture's render surface with no depth, Clear(0x10000000); then the
// kept target and depth surface put back.
bool RenderTextureArray::clearAllGPUResources(const float* colour, float depth, std::uint32_t stencil) {
    if (!device_) return false;
    GPUDevice& d = *device_;
    GPUSurface* savedTarget = d.getRenderTarget(0);
    GPUSurface* savedDepth = d.getDepthStencilSurface();
    for (auto& t : textures_) {
        if (!t->texture()) continue;
        if (t->renderSurface() != t->texture()->level(0)) return false; // separate render surface: not ported
        for (std::uint32_t l = 0; l < t->levelViewports().size(); ++l) {
            GPUSurface* s = t->texture()->level(l);
            d.setRenderTarget(0, s);
            GPUSurface* ds = depthSurface_[0];
            if (ds) {
                const PixelContainerDesc& a = ds->pixelDesc();
                const PixelContainerDesc& b = s->pixelDesc();
                if (a.width < b.width || a.height < b.height || a.multisampleType != b.multisampleType ||
                    a.quality != b.quality)
                    ds = nullptr;
            }
            d.setDepthStencilSurface(ds);
            std::uint32_t flags = 0x10000000;
            if (ds) flags = (depthTextureFormat_ == 0x14 || depthTextureFormat_ == 0x2d) ? 0x10000003 : 0x10000001;
            d.clear(flags, colour, depth, stencil);
        }
    }
    for (auto& c : mipChain_) {
        d.setRenderTarget(0, c->renderSurface());
        d.setDepthStencilSurface(nullptr);
        d.clear(0x10000000, colour, depth, stencil);
    }
    d.setRenderTarget(0, savedTarget);
    d.setDepthStencilSurface(savedDepth);
    return true;
}

} // namespace oac::yebis
