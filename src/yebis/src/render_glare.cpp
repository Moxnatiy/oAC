#include "yebis/render_glare.h"

#include "yebis/gpu_math.h"

#include "core/crt.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace oac::yebis {

namespace {

constexpr float kOne = 1.0f;          // 0x3f800000 (0x1414196f0)
constexpr float kHalf = 0.5f;         // 0x3f000000 (0x1414196ec)
constexpr float kTwo = 2.0f;          // 0x40000000 (0x1404a6864)
constexpr float kRoundUp = 0.99000001f; // 0x3f7d70a4 (0x1404e0fcc)

std::uint32_t truncToU32(float v) { return static_cast<std::uint32_t>(static_cast<std::int64_t>(v)); } // CVTTSS2SI r64

// Flags 0x1000000 on odd entries and 0x2000000 on even ones (GLAREPARAM
// flag bit 28), the parity as MSVC computes `i % 2` for a signed i.
std::uint32_t alternate(std::uint32_t i) { return (i % 2u) != 0 ? 0x1000000u : 0x2000000u; }

} // namespace

// GLAREPARAM::FillDefaults (0x1404131e0).
void GlareParam::fillDefaults() {
    if (bloomLevels <= 0) bloomLevels = 8;
    if (fullSizeLevels <= 0) fullSizeLevels = 2;
    if (starMaxStreaks < 0) starMaxStreaks = 16;
    if (starMaxStreaks >= 16) starMaxStreaks = 16;
    if (lightShaft && starMaxStreaks <= 1) starMaxStreaks = 1;
    const float lw = crt::logf(static_cast<float>(width));
    const float l2 = crt::logf(kTwo);
    const std::int32_t cap = fullSizeLevels - 2 + static_cast<std::int32_t>(lw / l2);
    if (bloomLevels >= cap) bloomLevels = cap;
    if (effectViews < 1) effectViews = 1;
    resultBlur = 0.0f > resultBlur ? 0.0f : (resultBlur > kOne ? kOne : resultBlur);
    if (resultBlurMaxWidth == 0) resultBlurMaxWidth = effectWidth >> 1;
    if (width >= resultBlurMaxWidth) resultBlur = 0.0f;
    if (!(0.0f < imageAspect)) imageAspect = static_cast<float>(width) / static_cast<float>(height);
    if (!(0.0f < eclipseAspect)) eclipseAspect = kOne;
    if (partialFormat == 0) partialFormat = format;
    if (effectFormat == 0) effectFormat = format;
}

float radiusFade(float px, float py, float sx, float sy, float inner) {
    if (sx >= kOne || sy >= kOne) return 0.0f;
    const float ix = kOne / sx, iy = kOne / sy;
    float u = ((px - sx * kHalf) * ix) / (ix - kOne);
    float v = ((py - sy * kHalf) * iy) / (iy - kOne);
    u = u * kTwo - kOne;
    v = v * kTwo - kOne;
    float d = v * v + u * u;
    if (d != 0.0f && d != kOne) d = std::sqrt(d);
    if (!(d > inner)) return kOne;
    if (!(kOne > d)) return 0.0f;
    return (kOne - d) / (kOne - inner);
}

bool RenderGlare::initialize(const GlareParam& p, GPUDevice& device, TexturePool& pool) {
    // ValidateInitParam (0x1404138c0, inlined).
    if (!(p.width > 15 && p.height > 15 && static_cast<std::uint32_t>(p.bloomLevels) < 17 && p.starMaxStreaks < 17 &&
          (!p.reduce || (p.effectWidth != 0 && p.effectHeight != 0))))
        return false;
    p_ = p;
    given_ = p;
    return createSystemObjects(device, pool);
}

// CRenderGlare::CreateSystemObjects (0x140413c00).
bool RenderGlare::createSystemObjects(GPUDevice& device, TexturePool& pool) {
    p_.fillDefaults();
    state_.bloomLevels2e8 = p_.bloomLevels;
    state_.softness31c = p_.starSoftness;
    // No glare format: the first of {R16G16B16A16_FLOAT ×2,
    // R16G16B16A16_UNORM, R10G10B10A2_UNORM, R8G8B8A8_UNORM, 87, 88} the
    // device supports for 0x20001; R16G16B16A16_FLOAT.
    if (p_.format == 0) {
        static constexpr d3d::Format kList[7] = {10, 10, 11, 24, 28, 87, 88};
        p_.format = device.getDeviceFormatUsageSupported(0x20001, 3, kList, 7, 10);
    }
    b100_ = false;
    reduceLevels_ = 0;
    if (p_.reduce) {
        // max(0, ceil(logf(max((w+1)/ew, (h+1)/eh)) / logf(1/ratio)) − 1).
        const float rw = static_cast<float>(p_.width + 1) / static_cast<float>(p_.effectWidth);
        const float rh = static_cast<float>(p_.height + 1) / static_cast<float>(p_.effectHeight);
        const float r = rw <= rh ? rh : rw;
        const float inv = kOne / static_cast<float>(p_.reduceRatio);
        const float lr = crt::logf(r);
        const float li = crt::logf(inv);
        const std::int32_t n = static_cast<std::int32_t>(std::ceil(lr / li)) - 1;
        reduceLevels_ = std::max(0, n);
    }

    work_ = std::make_unique<RenderTextureArray>();
    partial_ = std::make_unique<RenderTexture>();
    t2c8_.reset();
    t2c0_.reset();
    blur_.reset();
    if (p_.b14) t2c8_ = std::make_unique<RenderTexture>();
    if (p_.b59) t2c0_ = std::make_unique<RenderTexture>();
    if (0.0f < p_.resultBlur) blur_ = std::make_unique<RenderTexture>();
    bloom_.clear();
    for (std::int32_t i = 0; i < p_.bloomLevels; ++i) bloom_.push_back(std::make_unique<RenderTextureArray>());
    composite_ = std::make_unique<RenderTexture>();

    // The reduce chain from the effect buffer: w = (int64)(w / ratio + 0.99)
    // per level, the light shaft's in the effect format, else the glare's;
    // AllocateTexture(shared pool, w, h, format, shareable, flags, mask 0).
    reduce_.clear();
    {
        std::uint32_t w = p_.effectWidth, h = p_.effectHeight;
        for (std::int32_t i = 0; i < reduceLevels_; ++i) {
            const float ratio = static_cast<float>(p_.reduceRatio);
            w = truncToU32(static_cast<float>(w) / ratio + kRoundUp);
            h = truncToU32(static_cast<float>(h) / ratio + kRoundUp);
            const d3d::Format f = p_.lightShaft ? p_.effectFormat : p_.format;
            // Here the parity is the other way round: 0x1000000 on even
            // levels (0x140414294: CMOVNZ to 0x2000000 for odd).
            const std::uint32_t fl = (p_.flags & 0x10000000u) ? ((i % 2) != 0 ? 0x2000000u : 0x1000000u) : 0;
            reduce_.push_back(pool.allocateOne(w, h, f, true, fl, 0));
        }
    }
    star_.reset();
    star288_.reset();
    star290_.reset();
    if (p_.starMaxStreaks > 0) {
        star_ = std::make_unique<RenderTextureArray>();
        star288_ = std::make_unique<RenderTexture>();
        star290_ = std::make_unique<RenderTexture>();
    }
    ghost_.reset();
    if (p_.ghost) ghost_ = std::make_unique<RenderTextureArray>();
    shaft2d8_.reset();
    shaft2e0_.reset();
    if (p_.lightShaft) {
        shaft2d8_ = std::make_unique<RenderTexture>();
        shaft2e0_ = std::make_unique<RenderTexture>();
    }
    afterimage_.clear();
    if (p_.afterimage)
        for (std::int32_t i = 0; i < p_.effectViews; ++i) afterimage_.push_back(std::make_unique<RenderTextureArray>());
    afterimageScale_.assign(static_cast<std::size_t>(p_.effectViews), kOne);

    const std::uint32_t f0 = (p_.flags & 1u) ? 1u : 0u;
    const std::uint32_t f8 = f0 | 8u;
    const d3d::Format glareFmt = p_.format, partialFmt = p_.partialFormat;
    const d3d::Format sourceFmt = p_.lightShaft ? p_.effectFormat : glareFmt;
    const std::uint32_t w = p_.width, h = p_.height;
    const bool alt = (p_.flags & 0x10000000u) != 0;

    // +0x248: the source {f0}, the modulator's {f0 | 8} (else unused, bit
    // 31), {f0 | 8}, and with a star softness {f0 | 8} in the glare format.
    {
        RenderTexParam e[4];
        e[0] = {f0, w, h, sourceFmt, 1, 0, 0, 0};
        if (p_.glareModulator) e[1] = {f8, w, h, sourceFmt, 1, 0, 0, 0};
        else e[1].flags = 0x80000000u;
        e[2] = {f8, w, h, sourceFmt, 1, 0, 0, 0};
        int n = 3;
        if (0.0f < p_.starSoftness) {
            n = 4;
            e[3] = {f8, w, h, glareFmt, 1, 0, 0, 0};
        }
        if (alt)
            for (int i = 0; i < n; ++i) e[i].flags |= alternate(static_cast<std::uint32_t>(i));
        work_->initialize(n, e, 0, false, 0);
    }
    partial_->initialize({f0, w, h, partialFmt, 1, 0, 0, 0});
    if (t2c0_) t2c0_->initialize({f0, w, h, partialFmt, 1, 0, 0, 0});
    if (t2c8_) t2c8_->initialize({f0, w, h, partialFmt, 1, 0, 0, 0});
    if (blur_) {
        // min(2w, max width) × (int64)(that / (w / h)).
        const std::uint32_t bw = std::min(w * 2, p_.resultBlurMaxWidth);
        const float aspect = static_cast<float>(w) / static_cast<float>(h);
        const std::uint32_t bh = truncToU32(static_cast<float>(bw) / aspect);
        blur_->initialize({f0, bw, bh, partialFmt, 1, 0, 0, 0});
    }
    const std::uint32_t fAlt = alt ? (f0 | 0x1000000u) : f0;
    composite_->initialize({fAlt, w, h, partialFmt, 1, 0, 0, 0});
    if (star288_) {
        star288_->initialize({fAlt, w, h, partialFmt, 1, 0, 0, 0});
        if (star290_) star290_->initialize({fAlt, w, h, partialFmt, 1, 0, 0, 0});
    }

    // The bloom levels (+0x268, +0x278): level i is reduced by
    // r = i − fullSizeLevels + 1 when r ≥ 1 (scale powf(2, −r), three
    // textures), else full size (two); each (int64)(size·scale + 0.99),
    // 3 below 4; a fourth texture of twice the size when reduced and
    // (no wider than the effect width / 16, or the last level).
    levels_.assign(static_cast<std::size_t>(p_.bloomLevels), BloomLevel{});
    for (std::int32_t i = 0; i < p_.bloomLevels; ++i) {
        const std::int32_t r = i - p_.fullSizeLevels + 1;
        const bool reduced = r >= 1;
        float scale = kOne;
        int n = 2;
        if (reduced) {
            scale = crt::powf(kTwo, static_cast<float>(-r));
            n = 3;
        }
        std::uint32_t lw = truncToU32(static_cast<float>(w) * scale + kRoundUp);
        std::uint32_t lh = truncToU32(static_cast<float>(h) * scale + kRoundUp);
        if (lw <= 3) lw = 3;
        if (lh <= 3) lh = 3;
        const bool doubled = reduced && (lw <= (p_.effectWidth >> 4) || i == p_.bloomLevels - 1);
        if (reduced && doubled) n = 4;
        RenderTexParam e[4];
        for (int k = 0; k < n; ++k) {
            e[k] = {f8, lw, lh, glareFmt, 1, 0, 0, 0};
            if (alt) e[k].flags = f0 | 8u | alternate(static_cast<std::uint32_t>(k));
        }
        if (doubled) {
            e[3].width *= 2;
            e[3].height *= 2;
        }
        RenderTextureArray& a = *bloom_[static_cast<std::size_t>(i)];
        a.initialize(n, e, 0, false, 0);
        BloomLevel& b = levels_[static_cast<std::size_t>(i)];
        b.reduction = r;
        b.scale = scale;
        b.t0 = a.count() >= 1 ? &a.texture(0) : nullptr;
        b.t1 = a.count() >= 2 ? &a.texture(1) : nullptr;
        b.doubled = doubled && a.count() >= 4 ? &a.texture(3) : nullptr;
        b.radius = crt::powf(kTwo, static_cast<float>(i)) * scale;
        if (reduced) b.source = a.count() >= 3 ? &a.texture(2) : nullptr;
        else b.source = work_->count() > 2 ? &work_->texture(2) : nullptr;
    }

    // +0x280: streaks + 2 textures {f0 | 8} in the partial format.
    if (star_) {
        const int n = p_.starMaxStreaks + 2;
        std::vector<RenderTexParam> e(static_cast<std::size_t>(std::max(n, 18)));
        for (int k = 0; k < n; ++k) {
            e[static_cast<std::size_t>(k)] = {f8, w, h, partialFmt, 1, 0, 0, 0};
            if (alt) e[static_cast<std::size_t>(k)].flags = f0 | 8u | alternate(static_cast<std::uint32_t>(k));
        }
        star_->initialize(n, e.data(), 0, false, 0);
    }
    // +0x298: two of one param {f0 | 8}.
    if (ghost_) {
        RenderTexParam g{f8, w, h, partialFmt, 1, 0, 0, 0};
        ghost_->initialize(2, &g, 0, true, 0);
    }
    // +0x2a8: per effect view two of {f0 | 0x408}.
    for (auto& a : afterimage_) {
        RenderTexParam g{f0 | 0x408u, w, h, partialFmt, 1, 0, 0, 0};
        a->initialize(2, &g, 0, true, 0);
    }
    if (shaft2d8_ || shaft2e0_) {
        shaft2d8_->initialize({fAlt, w, h, partialFmt, 1, 0, 0, 0});
        shaft2e0_->initialize({f0, w, h, partialFmt, 1, 0, 0, 0});
    }

    state_.u234 = p_.u34;
    state_.u238 = p_.u38;
    state_.u23c = p_.u3c;
    state_.f32c = blur_ ? p_.resultBlur : 0.0f;
    state_.f20c = p_.imageAspect / p_.eclipseAspect;
    return true;
}

bool RenderGlare::initializeDevice(GPUDevice& device) { return createDeviceResources(device); }

// ClearAllGPUResources (0x14041c400), in its order: +0x288, +0x280, +0x298,
// +0x2d8, +0x2e0, +0x270, +0x2a8 per view, +0x248, +0x2b8, +0x2c0, +0x2c8,
// +0x2d0, the bloom levels, the reduce chain — arrays with depth 1.0
// (0x3f800000), stencil 0. Every result is ignored but the arrays'.
bool RenderGlare::clearAllGPUResources(const float* colour) {
    constexpr float kDepth = 1.0f;
    if (star288_) star288_->clearAllGPUResources(colour);
    if (star_) star_->clearAllGPUResources(colour, kDepth, 0);
    if (ghost_) ghost_->clearAllGPUResources(colour, kDepth, 0);
    if (shaft2d8_) shaft2d8_->clearAllGPUResources(colour);
    if (shaft2e0_) shaft2e0_->clearAllGPUResources(colour);
    composite_->clearAllGPUResources(colour);
    for (auto& a : afterimage_) a->clearAllGPUResources(colour, kDepth, 0);
    work_->clearAllGPUResources(colour, kDepth, 0);
    partial_->clearAllGPUResources(colour);
    if (t2c0_) t2c0_->clearAllGPUResources(colour);
    if (t2c8_) t2c8_->clearAllGPUResources(colour);
    if (blur_) blur_->clearAllGPUResources(colour);
    for (auto& a : bloom_) a->clearAllGPUResources(colour, kDepth, 0);
    for (RenderTexture* t : reduce_) t->clearAllGPUResources(colour);
    return true;
}

// CRenderGlare::CreateDeviceResources (0x140415520): InitializeDevice of
// each member in this order; the star textures' filter (1 for the first
// `streaks`, else 0), the ghost textures' address (0, then 1 for the
// first); with the ghost, the 64×64 A8_UNORM radial fade (+0x2a0).
bool RenderGlare::createDeviceResources(GPUDevice& device) {
    if (!work_->initializeDevice(device)) return false;
    if (!partial_->initializeDevice(device)) return false;
    if (blur_ && !blur_->initializeDevice(device)) return false;
    if (t2c8_ && !t2c8_->initializeDevice(device)) return false;
    if (t2c0_ && !t2c0_->initializeDevice(device)) return false;
    for (auto& a : bloom_)
        if (!a->initializeDevice(device)) return false;
    if (!composite_->initializeDevice(device)) return false;
    if (star_) {
        if (!star_->initializeDevice(device)) return false;
        for (int i = 0; i < star_->count(); ++i)
            if (GPUTexture* t = star_->texture(i).texture())
                t->setSamplerStateModeFilter(static_cast<std::uint32_t>(i) < static_cast<std::uint32_t>(p_.starMaxStreaks) ? 1 : 0);
    }
    if (star288_ && !star288_->initializeDevice(device)) return false;
    if (star290_ && !star290_->initializeDevice(device)) return false;
    if (ghost_) {
        if (!ghost_->initializeDevice(device)) return false;
        for (int i = 0; i < ghost_->count(); ++i)
            if (GPUTexture* t = ghost_->texture(i).texture()) t->setSamplerStateModeAddress(0);
        if (ghost_->count() > 0)
            if (GPUTexture* t = ghost_->texture(0).texture()) t->setSamplerStateModeAddress(1);
    }
    for (auto& a : afterimage_)
        if (!a->initializeDevice(device)) return false;
    if (shaft2d8_ && !shaft2d8_->initializeDevice(device)) return false;
    if (shaft2e0_ && !shaft2e0_->initializeDevice(device)) return false;
    if (ghost_) {
        // CreateTexture(64, 64, 1, 0, A8_UNORM); texel (x, y) = GetARGB8 of
        // RadiusFade(((x + 0.5)·(1/64), (y + 0.5)·(1/64)), (1/64, 1/64),
        // 0.5) >> 24 (0x140415838..0x1404159d0); SetImage2D(level 0,
        // flag 1); SetSamplerStateMode(0).
        radiusFade_ = device.createTexture(64, 64, 1, 0, 0x41, 0, 0, 0);
        if (!radiusFade_) return false;
        constexpr float kTexel = 0.015625f; // 0x3c800000
        std::vector<std::uint8_t> texels(64 * 64);
        for (std::uint32_t y = 0; y < 64; ++y)
            for (std::uint32_t x = 0; x < 64; ++x) {
                const float px = (static_cast<float>(x) + kHalf) * kTexel;
                const float py = (static_cast<float>(y) + kHalf) * kTexel;
                const float g = radiusFade(px, py, kTexel, kTexel, kHalf);
                texels[y * 64 + x] = static_cast<std::uint8_t>(argb8({g, g, g, g}) >> 24);
            }
        radiusFade_->setImage2D(texels.data(), 0, 0, true);
        radiusFade_->setSamplerStateMode(0);
    }
    return true;
}

void RenderGlare::setPerspectiveByFrustum(float tanHalfFov, float offX, float offY) {
    // tanf(0.392699093 (0x3ec90fdb)) for a tangent ≤ 0 (0x14041d360).
    if (tanHalfFov <= 0.0f) tanHalfFov = crt::tanf(0.392699093f);
    frame_.tanHalfFov = tanHalfFov;
    frame_.offX = offX;
    frame_.offY = offY;
    frame_.fov = crt::atanf(tanHalfFov) * kTwo;
}

} // namespace oac::yebis
