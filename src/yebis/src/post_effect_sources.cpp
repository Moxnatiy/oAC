// CPostEffect's sources: the application's views registered as textures,
// the effect source and the depth factor source (docs/functions/yebis.md,
// "The sources").

#include "yebis/post_effect.h"

namespace oac::yebis {

bool PostEffect::registerDeviceTexture(d3d::ShaderResourceView* srv, std::uint32_t width, std::uint32_t height,
                                       d3d::Format format, GPUTexture** texture, RenderTexture** renderTexture) {
    GPUTexture* tex = nullptr;
    auto t = deviceTextures_.find(srv);
    if (t == deviceTextures_.end()) {
        tex = device_.createTextureFromView(width, height, format, srv);
        if (!tex) return false;
        deviceTextures_[srv] = tex;
    } else {
        tex = t->second;
    }
    RenderTexture* rt = nullptr;
    auto r = deviceRenderTextures_.find(srv);
    if (r == deviceRenderTextures_.end()) {
        auto made = std::make_unique<RenderTexture>();
        if (!made->initializeDeviceTexture(device_, *tex)) return false;
        rt = made.get();
        deviceRenderTextures_[srv] = std::move(made);
    } else {
        rt = r->second.get();
    }
    // The maps' sizes in the object (MSVC's std::map: head +0xb0 / +0xc0,
    // size +0xb8 / +0xc8).
    img_.u64(0xb8, deviceTextures_.size());
    img_.u64(0xc8, deviceRenderTextures_.size());
    if (texture) *texture = tex;
    if (renderTexture) *renderTexture = rt;
    return true;
}

bool PostEffect::setEffectSource(d3d::ShaderResourceView* srv, std::uint32_t width, std::uint32_t height,
                                 d3d::Format format, std::int32_t kind) {
    RenderTexture* rt = nullptr;
    auto r = deviceRenderTextures_.find(srv);
    if (r != deviceRenderTextures_.end()) rt = r->second.get();
    if (!rt && !registerDeviceTexture(srv, width, height, format, nullptr, &rt)) return false;
    effectSource_ = rt;
    effectSourceKind_ = kind;
    img_.i32(0x60, kind);
    return true;
}

bool PostEffect::setDepthFactorSource(std::int32_t source, d3d::ShaderResourceView* srv, std::uint32_t width,
                                      std::uint32_t height, d3d::Format format, std::int32_t factorFormat,
                                      float scale, float offset) {
    depthFactor_.set6c9 = true;
    RenderTexture* rt = nullptr;
    auto r = deviceRenderTextures_.find(srv);
    if (r != deviceRenderTextures_.end()) rt = r->second.get();
    if (!rt) {
        auto t = deviceTextures_.find(srv);
        if ((t == deviceTextures_.end() || !t->second) &&
            !registerDeviceTexture(srv, width, height, format, nullptr, &rt))
            return false;
    }
    return setDepthFactorSource(source, rt, nullptr, factorFormat, scale, offset);
}

// 0x1403caf70: AUTO picks R for a single-channel float or depth format (a
// bit of 0x80210000100000 below 0x38: D32_FLOAT_S8X24, R32_FLOAT,
// D24_UNORM_S8_UINT, D16_UNORM), else A — or, with no texture, the depth
// texture (+0x3d8) or A; the factor format AUTO is DEPTHVALUE for those
// formats, else EFFECTFACTOR_OPTIMIZED (2); a user texture needs
// DEPTHFACTORSOURCETEXTURE (+0x3fc), E_NOTIMPL otherwise; without one (or
// for the depth texture) the scale and offset are 1 and 0.
bool PostEffect::setDepthFactorSource(std::int32_t source, RenderTexture* rt, GPUTexture* tex,
                                      std::int32_t factorFormat, float scale, float offset) {
    constexpr std::int32_t kR = 0, kA = 3, kDepthTexture = 8, kAuto = 9, kFormatAuto = 5, kOptimized = 2;
    depthFactor_.set6c9 = true;
    const bool have = rt || tex;
    auto singleChannel = [&] {
        const std::uint32_t f = rt ? rt->param().format : tex->pixelDesc().format;
        return f <= 0x37 && ((0x80210000100000ull >> (f & 0x3f)) & 1);
    };
    if (source == kAuto) {
        if (have) source = singleChannel() ? kR : kA;
        else source = d_.depth3d8 ? kDepthTexture : kA;
    }
    bool keep = false;
    std::int32_t fmt = factorFormat;
    if (factorFormat == kFormatAuto && !have) {
        if (source != kDepthTexture) {
            fmt = kOptimized;
            keep = false; // no texture: falls to the reset below
        } else {
            fmt = kR;
        }
    } else {
        if (factorFormat == kFormatAuto) fmt = singleChannel() ? 0 : kOptimized;
        if (have && !d_.depthFactor3fc) return false; // E_NOTIMPL: Initialize without DEPTHFACTORSOURCETEXTURE
        if (source != kDepthTexture && have) keep = true;
    }
    if (keep) {
        depthFactor_.renderTexture = rt;
        depthFactor_.texture = tex;
    } else {
        depthFactor_.renderTexture = nullptr;
        depthFactor_.texture = nullptr;
        scale = 1.0f;  // 0x3f800000 (0x1414196f0)
        offset = 0.0f;
    }
    depthFactor_.format = fmt;
    depthFactor_.source = source;
    depthFactor_.scale = scale;
    depthFactor_.offset = offset;
    depthFactor_.inverseScale = 1.0f / scale;
    depthFactor_.negOffsetOverScale = -(offset / scale);
    img_.u8(0x6c9, 1);
    img_.i32(0x408, depthFactor_.source);
    img_.i32(0x40c, depthFactor_.format);
    img_.f32(0x410, depthFactor_.scale);
    img_.f32(0x414, depthFactor_.offset);
    img_.f32(0x418, depthFactor_.inverseScale);
    img_.f32(0x41c, depthFactor_.negOffsetOverScale);
    return true;
}

} // namespace oac::yebis
