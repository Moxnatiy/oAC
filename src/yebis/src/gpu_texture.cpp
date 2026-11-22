#include "yebis/gpu_texture.h"

#include "yebis/gpu_device.h"
#include "yebis/gpu_format.h"

namespace oac::yebis {

using namespace d3d;

// IGPUTexture::CreateTexture (0x140436c50). The storage format is the
// TYPELESS member for a render target or depth-stencil; bind: 0x20 render
// target, 0x40 depth-stencil, and 8 (shader resource) unless staging
// (usage STAGING = 3, CPU read 0x20000). Multisampled textures are refused.
// Then a shader-resource view of the requested format (a depth format's
// shader-resource twin: not ported), MostDetailedMip 0, every mip
// (−1); a new IGPUTexture registers it (vtable +0x48) and is marked
// created (+0x20). The memory count per level (IncreaseGPU
// AllocatedMemorySizeInBytes) is not kept.
GPUTexture* GPUTexture::create(GPUDevice& device, std::uint32_t width, std::uint32_t height, std::uint32_t levels,
                               Format format, std::uint32_t multisample, std::uint32_t quality, std::uint32_t usage,
                               std::uint32_t flags) {
    if (width == 0 || height == 0) return nullptr;
    Texture2DDesc d{};
    d.width = width;
    d.height = height;
    d.mipLevels = levels;
    d.arraySize = 1;
    d.format = (usage & 3) ? typelessFormat(format) : format;
    d.sampleDesc.count = numMultisamples(multisample);
    d.sampleDesc.quality = quality;
    std::uint32_t bind = 0;
    if (usage & kTextureRenderTarget) bind = kBindRenderTarget;
    if (usage & kTextureDepthStencil) bind |= kBindDepthStencil;
    if (flags & kTextureStaging) {
        d.usage = 3;
        d.cpuAccessFlags = 0x20000;
    } else {
        bind |= kBindShaderResource;
    }
    d.bindFlags = bind;
    if (d.sampleDesc.count >= 2) return nullptr; // "Multisample-texture is not supported."
    Texture2D* t = device.d3d().createTexture2D(d, nullptr);
    if (!t) return nullptr;
    if (usage & kTextureDepthStencil) return nullptr; // GetShaderResourceFormatFromDepthStencilFormat: not ported
    SrvDesc v{};
    v.format = format;
    v.viewDimension = kSrvTexture2D;
    v.u[0] = 0;
    v.u[1] = ~0u;
    ShaderResourceView* srv = device.d3d().createShaderResourceView(t, &v);
    if (!srv) return nullptr;
    auto* tex = new GPUTexture(device);
    device.own(tex);
    const bool ok = tex->registerD3DTexture(srv);
    tex->created_ = true;
    return ok ? tex : nullptr;
}

GPUTexture* GPUTexture::createFromView(GPUDevice& device, ShaderResourceView* srv, bool) {
    auto* tex = new GPUTexture(device);
    device.own(tex);
    return tex->registerD3DTexture(srv) ? tex : nullptr;
}

// IGPUTexture::RegisterD3DTexture (0x140436a20): a 2D or 2D-multisample
// view only; the descriptions from the view; the level count = the view's
// mip count; the usage query; the level surfaces (vtable +0x38); sampler
// mode 0 (vtable +0x68).
bool GPUTexture::registerD3DTexture(ShaderResourceView* srv) {
    if (!srv || ((srv->desc.viewDimension - 4u) & ~2u) != 0) return false;
    objectType_ = 0;
    resource_.setFromShaderResourceView(srv, 0, 0);
    pixel_.format = resource_.view.format ? resource_.view.format : resource_.format;
    pixel_.type = 6;
    pixel_.width = resource_.levelWidth;
    pixel_.height = resource_.levelHeight;
    pixel_.multisampleType = multisampleType(static_cast<std::int32_t>(resource_.samples));
    pixel_.quality = resource_.quality;
    usageFlags_ = (resource_.bindFlags & kBindRenderTarget) ? 1 : 0;
    if (resource_.bindFlags & kBindDepthStencil) usageFlags_ |= 2;
    levelCount_ = resource_.view.mipLevels;
    // IGPUPixelContainer::UpdateGPUUSAGE_QUERY (0x14043a3e0), kind 3.
    deviceFormatSupport_ = device_.getDeviceFormatSupport(resourceKind_, pixel_.format);
    formatSupport_ = device_.d3d().checkFormatSupport(pixel_.format);
    srv_ = srv;
    d3dResource_ = srv->resource;
    if (!createLevelSurfacesAttachToTexture()) return true; // the failure path (vtable +0x40) returns 0
    setSamplerStateMode(0);
    return true;
}

// CreateLevelSurfacesAttachToTexture (0x1404366a0): one surface per level,
// slice 0; no levels is E_UNEXPECTED.
bool GPUTexture::createLevelSurfacesAttachToTexture() {
    if (levelCount_ == 0) return false;
    levels_.assign(levelCount_, nullptr);
    for (std::uint32_t i = 0; i < levelCount_; ++i) levels_[i] = GPUSurface::createTextureAttached(device_, *this, i, 0);
    return true;
}

bool GPUTexture::setSamplerStateMode(std::uint32_t mode) {
    if (mode >= 0x10) return false;
    samplerMode_ = mode;
    return true;
}

bool GPUTexture::setSamplerStateModeFilter(std::uint32_t filter) {
    if (filter >= 4) return false;
    return setSamplerStateMode((samplerMode_ & 0xfffffffcu) | filter);
}

bool GPUTexture::setSamplerStateModeAddress(std::uint32_t address) {
    if (address >= 4) return false;
    return setSamplerStateMode((address * 4) | (samplerMode_ & 0xfffffff3u));
}

// IGPUPixelContainer::CheckSetImage2D (0x14043a4d0) for the texture itself
// (vtable +0x20): data, no multisampling, a type-3 container only slice 0,
// DEFAULT usage.
bool GPUTexture::checkSetImage2D(const void* data, std::uint32_t, std::uint32_t slice) const {
    if (!data || pixel_.multisampleType || pixel_.quality) return false;
    if (pixel_.type == 3 && slice != 0) return false;
    return resource_.usage == 0;
}

bool GPUTexture::setImage2D(const void* data, std::uint32_t level, std::uint32_t slice, bool flag) {
    if (!checkSetImage2D(data, level, slice)) return false;
    return levels_[level]->setImage2D(data, level, slice, flag);
}

} // namespace oac::yebis
