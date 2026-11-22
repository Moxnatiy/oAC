#include "yebis/render_texture.h"

#include "core/crt.h"

#include <cmath>
#include <cstdint>

namespace oac::yebis {

RenderTexture* RenderTexture::current_[8] = {};
std::uint32_t RenderTexture::currentLevel_[8] = {};

bool RenderTexture::setRenderTarget(std::uint32_t slot, std::uint32_t, bool first, std::uint32_t level) {
    if (!device_ || !texture_ || level >= levels_.size()) return false;
    if (renderTarget_ != level0_) return false; // a separate render surface: not ported
    GPUSurface* s = texture_->level(level);
    const bool partial = border_ != 0 || levels_[level].width != (usedWidth_ >> (level & 0x1f)) ||
                         levels_[level].height != (usedHeight_ >> (level & 0x1f));
    device_->setRenderTarget(slot, s);
    current_[slot] = this;
    currentLevel_[slot] = level;
    const bool range = !(depthMin_ == 0.0f && depthMax_ == 1.0f);
    if (first && (partial || range))
        device_->setViewport({(offsetX_ >> (level & 0x1f)) + border_, (offsetY_ >> (level & 0x1f)) + border_,
                              usedWidth_ >> (level & 0x1f), usedHeight_ >> (level & 0x1f), depthMin_, depthMax_});
    return true;
}

bool RenderTexture::setFramebuffer(GPUDevice& device, int n, RenderTexture* const* textures, GPUSurface* depth,
                                   std::uint32_t clearFlags, const float* colour, float clearDepth,
                                   std::uint32_t stencil, std::uint32_t targetFlags) {
    for (std::uint32_t i = 0; i < 8; ++i) {
        current_[i] = nullptr; // ResolveRenderTexture: no device calls without multisampling
        currentLevel_[i] = 0;
    }
    device.setDepthStencilSurface(depth);
    bool first = true;
    RenderTexture* lead = nullptr;
    for (std::uint32_t slot = 0; slot < 8; ++slot) {
        RenderTexture* t = static_cast<int>(slot) < n ? textures[slot] : nullptr;
        if (t) {
            if (!t->setRenderTarget(slot, targetFlags | 6, first, 0)) return false;
            first = false;
            if (!lead) lead = t;
        } else {
            device.setRenderTarget(slot, nullptr); // binds nothing for slots 1..7 (0x1403d5459)
        }
    }
    if (lead && clearFlags != 0) {
        std::uint32_t f = clearFlags & ~3u;
        if ((clearFlags & 3) && depth) {
            const d3d::Format df = depth->pixelDesc().format;
            f |= (df == 0x14 || df == 0x2d) ? 3u : 1u;
        }
        device.clear(f, colour, clearDepth, stencil);
    }
    return true;
}

bool RenderTexture::setDepthStencilSurface(GPUDevice& device, GPUSurface* surface) {
    device.setDepthStencilSurface(surface);
    return true;
}

void RenderTexture::initialize(const RenderTexParam& p) {
    param_ = p;
    const std::uint32_t f = p.flags;
    std::uint32_t c = 0;
    if ((f >> 8) & 1) c = 0x10000000;
    if ((f >> 12) & 1) c |= 0x1200000;
    if ((f >> 20) & 1) c |= 0x1000;
    if ((f >> 21) & 1) c |= 0x2000;
    if ((f >> 24) & 1) c |= 0x10000;
    if ((f >> 25) & 1) c |= 0x240000;
    if (f & 0x10000000) c |= 0x1000000;
    createFlags_ = c;
    if (param_.viewFormat == 0) param_.viewFormat = param_.format;
    // The used size and the texture-coordinate scale/offset
    // (UpdateTexCoordScaleOffset 0x1403d1e00): not ported yet.
    usedWidth_ = param_.width;
    usedHeight_ = param_.height;
}

bool RenderTexture::initializeDevice(GPUDevice& device) {
    if (param_.flags & 0x80000000u) return true;
    if (param_.format == 0 || (texture_ && renderTarget_)) return true;
    return createDeviceResources(device);
}

// CRenderTexture::CreateDeviceResources (0x1403d1280), the path without a
// separate render-target surface (no multisampling, the view format the
// texture's, flag bit 1 clear, ms_bForceDifferentRT false) and without a
// shared texture.
bool RenderTexture::createDeviceResources(GPUDevice& device) {
    rtvFormat_ = param_.viewFormat ? param_.viewFormat : param_.format;
    border_ = 0;
    // GPUUtil_GetRenderableTileSize (0x1403d0440) returns the size as given.
    std::uint32_t w = param_.width + border_ * 2, h = param_.height + border_ * 2;
    const float lw = crt::logf(static_cast<float>(w)), two = crt::logf(2.0f), lh = crt::logf(static_cast<float>(h));
    const float cw = std::ceil(lw / two), ch = std::ceil(lh / two);
    if (lw / two != static_cast<float>(static_cast<std::int64_t>(cw) & 0xffffffff) ||
        lh / two != static_cast<float>(static_cast<std::int64_t>(ch) & 0xffffffff)) {
        // Rounded up only with flag bit 0 or the global at 0x14155e323 (not set).
        if (!(param_.flags & 1)) {
            state_ |= 2;
        } else {
            w = 1u << (static_cast<std::int64_t>(cw) & 0x1f);
            h = 1u << (static_cast<std::int64_t>(ch) & 0x1f);
        }
    }
    std::uint32_t flags = createFlags_;
    if (param_.flags & 0x400) flags |= 0x100;
    texture_ = device.createTexture(w, h, param_.levels, kTextureRenderTarget, param_.format, 0, 0, flags);
    if (!texture_) texture_ = device.createTexture(w, h, 1, kTextureRenderTarget, param_.format, 0, 0, flags);
    if (!texture_) return false;
    if (param_.flags & 0x10) texture_->setSamplerStateMode(8);
    else if (param_.flags & 8) texture_->setSamplerStateMode(0);
    else if (param_.flags & 4) texture_->setSamplerStateMode(4);
    level0_ = texture_->level(0);
    renderTarget_ = level0_;
    resolve_ = level0_;
    levels_.clear();
    for (std::uint32_t i = 0; i < texture_->levelCount(); ++i) {
        const PixelContainerDesc& p = texture_->level(i)->pixelDesc();
        levels_.push_back({0, 0, p.width, p.height, 0.0f, 1.0f});
    }
    device_ = &device;
    return true;
}

bool RenderTexture::initializeDeviceTexture(GPUDevice& device, GPUTexture& texture) {
    if (param_.flags & 0x80000000u) return true;
    device_ = &device;
    texture_ = &texture;
    level0_ = texture.levelCount() ? texture.level(0) : nullptr;
    renderTarget_ = resolve_ = nullptr;
    if (texture.usageFlags() & 1) renderTarget_ = resolve_ = level0_;
    const PixelContainerDesc& p = texture.pixelDesc();
    param_ = RenderTexParam{0, p.width, p.height, p.format, texture.levelCount(), 0, 0, 0};
    createFlags_ = 0;
    border_ = 0;
    const float two = crt::logf(2.0f);
    const float lw = crt::logf(static_cast<float>(p.width)) / two, lh = crt::logf(static_cast<float>(p.height)) / two;
    if (lw != static_cast<float>(static_cast<std::int64_t>(std::ceil(lw)) & 0xffffffff) ||
        lh != static_cast<float>(static_cast<std::int64_t>(std::ceil(lh)) & 0xffffffff))
        state_ |= 2;
    levels_.clear();
    for (std::uint32_t i = 0; i < texture.levelCount(); ++i) {
        const PixelContainerDesc& l = texture.level(i)->pixelDesc();
        levels_.push_back({0, 0, l.width, l.height, 0.0f, 1.0f});
    }
    usedWidth_ = p.width;
    usedHeight_ = p.height;
    return true;
}

// CRenderTexture::ColorFill (0x1403d2ff0), the path without a separate
// render-target surface and outside tiling: the device's render target 0
// and depth surface kept (GetRenderTarget, GetDepthStencilSurface — the
// out arguments Ghidra drops, 0x1403d32f0..), scissor test off (vtable
// +0x100, E_NOTIMPL here); per level (all for −1): SetDepthStencilSurface
// (null), SetRenderTarget(0, the level's surface), Clear(0x10000000,
// colour, 1.0, 0); the render surface of the same level is skipped as the
// same surface; ResolveRenderTexture (no calls without multisampling);
// then render target 0 and the depth surface put back.
bool RenderTexture::colorFill(const float* colour, int level) {
    if (!device_) return false;
    if (level >= static_cast<int>(levels_.size())) return false;
    if (renderTarget_ != level0_) return false; // a separate render surface: not ported
    GPUDevice& d = *device_;
    GPUSurface* savedTarget = d.getRenderTarget(0);
    GPUSurface* savedDepth = d.getDepthStencilSurface();
    constexpr float kDepth = 1.0f; // 0x3f800000 (0x1414196f0)
    for (std::uint32_t i = 0; i < levels_.size(); ++i) {
        if (level >= 0 && static_cast<std::uint32_t>(level) != i) continue;
        d.setDepthStencilSurface(nullptr);
        d.setRenderTarget(0, texture_->level(i));
        d.clear(0x10000000, colour, kDepth, 0);
    }
    d.setRenderTarget(0, savedTarget);
    d.setDepthStencilSurface(savedDepth);
    return true;
}

} // namespace oac::yebis
