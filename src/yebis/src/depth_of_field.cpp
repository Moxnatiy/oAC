#include "yebis/depth_of_field.h"

#include "yebis/gpu_format.h"

#include "core/crt.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace oac::yebis {

namespace {

constexpr float kOne = 1.0f;            // 0x3f800000 (0x1414196f0)
constexpr float kHalf = 0.5f;           // 0x3f000000 (0x1414196ec)
constexpr float kTwo = 2.0f;            // 0x40000000 (0x1404a6864)
constexpr float kRoundUp = 0.99000001f; // 0x3f7d70a4 (0x1404e0fcc)

std::uint32_t truncToU32(float v) { return static_cast<std::uint32_t>(static_cast<std::int64_t>(v)); }

// The widening factors by "small level" count (0x14052dce8).
constexpr float kWiden[4] = {0.0f, 0.5f, 0.75f, 1.0f};

// The diameters by shape type and the level's b (SetApertureFilterDiameter
// 0x14041e5f0: ten 16-byte constants it lays on its stack, read as
// [shape · 5 + b]; the values from its decompilation's xmm literals).
constexpr std::int32_t kDiameter[8][5] = {
    {3, 5, 9, 17, -1}, {2, 3, 5, 9, -1}, {3, 5, 9, 15, -1}, {1, 2, 3, 4, -1},
    {3, 5, 9, 17, -1}, {0, 1, 2, 3, 4},  {3, 5, 9, -1, -1}, {3, 5, 9, -1, -1}};

// DOFLEVELPARAM::SetApertureFilterDiameter (0x14041e5f0).
void setApertureFilterDiameter(DofLevel& l) {
    l.diameter = kDiameter[l.shapeType][l.combination];
    const float f = static_cast<float>(l.diameter);
    switch (l.shapeType) {
    case 0:
        l.radius = f * 1.04999995f; // 0x3f866666 (0x1404f959c)
        l.diameterInt = static_cast<std::int32_t>(f);
        break;
    case 1: {
        const std::int32_t i = static_cast<std::int32_t>(f * kTwo - kOne);
        l.diameterInt = i;
        l.radius = static_cast<float>(i) * 0.949999988f; // 0x3f733333 (0x1404b5a28)
        break;
    }
    case 2: {
        const float v = std::sqrt(kTwo) * f;
        l.diameterInt = static_cast<std::int32_t>(v);
        l.radius = v;
        break;
    }
    case 3: {
        const float v = crt::powf(kTwo, f) * kTwo - kOne;
        l.diameterInt = static_cast<std::int32_t>(v);
        l.radius = v;
        break;
    }
    case 4:
        l.radius = f;
        l.diameterInt = static_cast<std::int32_t>(f);
        break;
    case 6:
    case 7:
        l.radius = std::sqrt(kTwo) * f;
        break;
    default: // 5: FUN_140431620 (composite scatter) — refused before here
        break;
    }
    l.radiusTotal = l.radius;
    if (l.widened == 1 && l.shapeType != 5) l.radiusTotal = l.radius + l.widenFactor;
}

// DOFLEVELPARAM::Initialize (0x14041e420).
void initializeLevel(DofLevel& l, std::uint32_t edge, bool b128) {
    setApertureFilterDiameter(l);
    l.radiusPerHeight = l.radiusTotal / static_cast<float>(l.height);
    l.own = nullptr;
    l.sharedCount = 0;
    l.filterSharedCount = 0;
    const std::int32_t shape = l.shapeType;
    switch (shape) {
    case 0:
        if (l.diameter == 17) l.sharedCount = 2 - (b128 ? 1 : 0);
        break;
    case 1: l.sharedCount = 1 < l.diameter ? 1 : 0; break;
    case 2:
    case 5: l.sharedCount = 1; break;
    case 3: l.sharedCount = std::min(l.diameter - 1, 2); break;
    case 4: l.sharedCount = l.diameter < 4 ? 0 : 4; break;
    case 6: l.sharedCount = 3; break;
    case 7: l.sharedCount = 4; break;
    default: break;
    }
    if (l.width != l.filterWidth) {
        if ((shape == 0 && l.diameter > 16) || static_cast<std::uint32_t>(shape - 1) < 3 ||
            (shape == 4 && l.diameter > 8) || shape == 5)
            l.sharedCount += 1;
        else if (l.sharedCount == 0)
            l.sharedCount = 1;
    }
    if ((edge & 2) && !(edge & 4)) l.sharedCount += 1;
    if (l.widened == 0) l.filterSharedCount = 0;
    else if (l.widened == 1) l.filterSharedCount = 1;
}

} // namespace

void dofLevelCombination(int index, bool narrowEffect, std::int32_t out[7][2]) {
    static constexpr std::int32_t kTable[7][7][2] = {
        {{0, 0}, {1, 1}, {2, 1}, {2, 2}, {-1, -1}, {-1, -1}, {-1, -1}},
        {{0, 0}, {1, 1}, {1, 2}, {2, 2}, {-1, -1}, {-1, -1}, {-1, -1}},
        {{0, 0}, {0, 1}, {1, 1}, {1, 2}, {-1, -1}, {-1, -1}, {-1, -1}},
        {{0, 0}, {0, 2}, {1, 2}, {2, 2}, {-1, -1}, {-1, -1}, {-1, -1}},
        {{0, 0}, {0, 1}, {0, 2}, {1, 2}, {-1, -1}, {-1, -1}, {-1, -1}},
        {{0, 0}, {0, 1}, {0, 2}, {1, 2}, {1, 3}, {-1, -1}, {-1, -1}},
        {{0, 0}, {0, 1}, {0, 2}, {0, 3}, {-1, -1}, {-1, -1}, {-1, -1}}};
    std::memcpy(out, kTable[index], sizeof kTable[index]);
    if (index == 3) out[0][1] = narrowEffect ? 1 : 0;
}

RenderTexture* DepthOfField::member(const RenderTexParam& p) {
    members_.push_back(std::make_unique<RenderTexture>());
    members_.back()->initialize(p);
    return members_.back().get();
}

// SetDepthOfFieldFactorStore (0x14042bd90): a negative argument takes 16
// for an FX16 filter format, 8 for FX8, else 0; +0x154 = (store ≠ 0) or
// +0x1ac (0 here).
void DepthOfField::setDepthOfFieldFactorStore(std::int32_t v) {
    if (v < 0) {
        factorStore_ = 0;
        if (isFX16Format(p_.filterFormat)) factorStore_ = 0x10;
        else if (isFX8Format(p_.filterFormat)) factorStore_ = 8;
    } else {
        factorStore_ = v;
    }
    factorStoreOn_ = factorStore_ != 0 ? 1 : 0;
}

// SetResultBlurScale (0x14042bcd0): with the result blur modify, a level's
// result is +0x88 (else +0x80 for 0) and +0xa8 is +0x98 (else +0x90).
void DepthOfField::setResultBlurScale(float v) {
    resultBlurScale_ = v;
    if (!p_.resultBlurModify) return;
    for (DofLevel& l : levels_) {
        RenderTexture* a = v == 0.0f ? l.m80 : l.m88;
        if (a) l.result = a;
        RenderTexture* b = v == 0.0f ? l.m90 : l.m98;
        if (b) l.ma8 = b;
    }
}

bool DepthOfField::initialize(RenderTexture& effect, const DofParam& p, GPUDevice& device, TexturePool& sharedPool) {
    notPorted_.clear();
    // ValidateInitParam (0x14041f1c0): at least 16×16, 1..7 levels; the
    // custom level table (combination < 0) is checked there (not ported).
    if (p.width < 16 || p.height < 16 || static_cast<std::uint32_t>(p.levels - 1) > 6) return false;
    if (p.compositeScatter) return refuse("the composite scatter (aperture shape 5)");
    if (p.levelCombination < 0) return refuse("a custom aperture level table (ValidateInitParam)");
    effect_ = &effect;
    given_ = p;
    p_ = p;
    return createSystemObjects(device, sharedPool);
}

// CreateApertureFilterLevelParams (0x14041f750), the path without the
// composite scatter.
void DepthOfField::createApertureFilterLevelParams() {
    std::int32_t comb[7][2];
    const float ratio = static_cast<float>(effectWidth_) / static_cast<float>(p_.width);
    dofLevelCombination(std::min(p_.levelCombination, 6), 1.20000005f > ratio, comb); // 0x3f99999a (0x1404ae7ec)
    std::uint32_t w = p_.width, h = p_.height;
    std::int32_t small = 0, b = 0;
    levels_.assign(static_cast<std::size_t>(p_.levels), DofLevel{});
    auto isSmall = [&](std::uint32_t lw) {
        return lw <= p_.smallWidth || static_cast<float>(effectWidth_) * p_.smallScale >= static_cast<float>(lw);
    };
    for (std::int32_t i = 0; i < p_.levels; ++i) {
        const int idx = i >= 6 ? 6 : i;
        bool missing = true;
        if (i < 7 && comb[idx][0] >= 0) {
            b = comb[idx][1];
            missing = false;
        }
        if (i <= 0) {
            if (isSmall(w)) small = 1;
        } else if (missing || comb[i - 1][0] != comb[i][0]) {
            w = truncToU32(static_cast<float>(w) * kHalf + kRoundUp);
            if (w <= 3) w = 3;
            h = truncToU32(static_cast<float>(h) * kHalf + kRoundUp);
            if (h <= 3) h = 3;
            if (isSmall(w)) small = std::min(small + 1, 3);
        }
        DofLevel& l = levels_[static_cast<std::size_t>(i)];
        const float f = kWiden[small];
        l.width = w;
        l.height = h;
        l.filterWidth = w;
        l.filterHeight = h;
        if (f > 0.0f) {
            l.filterWidth = std::min(w * 2, effectWidth_);
            l.filterHeight = std::min(h * 2, effectHeight_);
        }
        l.shapeType = p_.shapeType;
        l.combination = b;
        l.widened = f > 0.0f ? 1 : 0;
        l.widenFactor = f;
        initializeLevel(l, p_.edgeType, p_.b6c);
    }
    // UpdateApertureFilterLevelParams (0x14041fdb0): the pass constants —
    // not ported.
}

// CDepthOfField::CreateSystemObjects (0x1404200a0), the path without the
// composite scatter.
bool DepthOfField::createSystemObjects(GPUDevice& device, TexturePool& sharedPool) {
    if (p_.levels == 0) p_.levels = 2;
    if (p_.smallWidth == 0) p_.smallWidth = 0xa0;
    if (p_.smallScale <= 0.0f) p_.smallScale = 0.125f; // 0x3e000000
    if (p_.aspect <= 0.0f) p_.aspect = static_cast<float>(p_.width) / static_cast<float>(p_.height);
    if (p_.eclipseAspect <= 0.0f) p_.eclipseAspect = kOne;
    f160_ = 0.25f;
    // No filter format: the first of {R16G16B16A16_FLOAT ×2,
    // R16G16B16A16_UNORM, R8G8B8A8_UNORM, R32G32B32A32_FLOAT} supported for
    // 0x20001 (the global device), else R16G16B16A16_FLOAT.
    if (p_.filterFormat == 0) {
        static constexpr d3d::Format kList[5] = {10, 10, 11, 28, 2};
        p_.filterFormat = device.getDeviceFormatUsageSupported(0x20001, 3, kList, 5, 10);
    }
    effectWidth_ = effect_->usedWidth();
    effectHeight_ = effect_->usedHeight();
    effectFormat_ = effect_->param().format;
    filterFormat150_ = p_.filterFormat;
    setDepthOfFieldFactorStore(p_.factorStore);
    const std::uint32_t f0 = (p_.flags & 1u) ? 1u : 0u;
    reduceLevels_ = 0;
    if (p_.reduce) {
        const float rw = static_cast<float>(p_.width + 1) / static_cast<float>(effectWidth_);
        const float rh = static_cast<float>(p_.height + 1) / static_cast<float>(effectHeight_);
        const float r = rw <= rh ? rh : rw;
        const float inv = kOne / static_cast<float>(p_.reduceRatio);
        const float lr = crt::logf(r);
        const float li = crt::logf(inv);
        reduceLevels_ = std::max(0, static_cast<std::int32_t>(std::ceil(lr / li)) - 1);
    }
    pool_ = TexturePool{};
    members_.clear();

    createApertureFilterLevelParams();

    // The effect buffer joins the pool at the front when a level could
    // share it (edge type bit 3 clear).
    const bool shareable = ((p_.edgeType >> 3) & 1) == 0;
    effectPosted_ = false;
    if (shareable && TexturePool::canBeShared(*effect_, p_.width, p_.height, p_.filterFormat, f0, 0)) {
        effectPosted_ = true;
        pool_.post(effect_, true);
    }

    for (DofLevel& l : levels_) {
        const bool filterDiffers = l.width != l.filterWidth;
        l.b40 = false;
        l.own = pool_.allocateOne(l.width, l.height, p_.filterFormat, shareable, f0, 0);
        if (l.sharedCount != 0)
            l.shared = sharedPool.allocate(l.sharedCount, l.width, l.height, p_.filterFormat, true, f0, 1);
        if (l.filterSharedCount != 0)
            l.filterShared = sharedPool.allocate(l.filterSharedCount, l.filterWidth, l.filterHeight, filterFormat150_,
                                                 true, f0, 1);
        if (!p_.resultBlurModify) {
            l.result = member({f0, l.filterWidth, l.filterHeight, filterFormat150_, 1, 0, 0, 0});
        } else {
            l.m80 = member({f0, l.width, l.height, filterFormat150_, 1, 0, 0, 0});
            if (filterDiffers) {
                l.m88 = member({f0, l.filterWidth, l.filterHeight, filterFormat150_, 1, 0, 0, 0});
                l.result = l.m88;
            } else {
                l.result = l.m80;
            }
        }
        if (p_.edgeType & 4) {
            for (auto& e : l.edge) e = member({f0, l.width, l.height, p_.filterFormat, 1, 0, 0, 0});
            l.p58 = l.edge[1];
            const bool same = l.filterWidth == l.width && l.filterHeight == l.height && filterFormat150_ == p_.filterFormat;
            if (!p_.resultBlurModify) {
                if (same) {
                    l.ma8 = l.edge[0];
                    l.edge[0]->addReference();
                } else {
                    l.ma8 = member({f0, l.filterWidth, l.filterHeight, filterFormat150_, 1, 0, 0, 0});
                }
            } else {
                if (same) {
                    l.m90 = l.edge[0];
                    l.edge[0]->addReference();
                    l.ma8 = l.m90;
                } else {
                    l.m90 = member({f0, l.width, l.height, filterFormat150_, 1, 0, 0, 0});
                    if (filterDiffers) {
                        l.m98 = member({f0, l.filterWidth, l.filterHeight, filterFormat150_, 1, 0, 0, 0});
                        l.ma8 = l.m98;
                    } else {
                        l.ma8 = l.m90;
                    }
                }
            }
        }
    }

    // +0x220: its own texture with edge type bit 2 and +0x1f0 (0 here, set
    // by CreateSystemObjects itself before), else the effect buffer.
    t220_ = effect_;
    effect_->addReference();

    // The reduce chain from the effect buffer's used size in CTextureUtil's
    // pool: (int64)(size / ratio + 0.99), the effect buffer's format.
    reduce_.clear();
    {
        std::uint32_t w = effectWidth_, h = effectHeight_;
        for (std::int32_t i = 0; i < reduceLevels_; ++i) {
            const float ratio = static_cast<float>(p_.reduceRatio);
            w = truncToU32(static_cast<float>(w) / ratio + kRoundUp);
            h = truncToU32(static_cast<float>(h) / ratio + kRoundUp);
            reduce_.push_back(sharedPool.allocateOne(w, h, effectFormat_, true, 0, 0));
        }
    }
    f194_ = -3.40282347e+38f; // 0xff7fffff
    activeEdge_ = p_.edgeType;
    setResultBlurScale(kOne);
    return true;
}

bool DepthOfField::initializeDevice(GPUDevice& device) {
    // CreateDeviceResources (0x140422750): the pool, then per level the
    // result (+0xa0; with the blur modify +0x80 and +0x88), the edge pair,
    // +0xa8 unless it is the first edge texture (with the blur modify +0x90
    // and +0x98), then +0x220 unless it is the effect buffer.
    if (!pool_.initializeDevice(device)) return false;
    for (DofLevel& l : levels_) {
        if (!p_.resultBlurModify) {
            if (!l.result->initializeDevice(device)) return false;
        } else {
            if (l.m80 && !l.m80->initializeDevice(device)) return false;
            if (l.m88 && !l.m88->initializeDevice(device)) return false;
        }
        for (RenderTexture* e : l.edge)
            if (e && !e->initializeDevice(device)) return false;
        if (l.ma8 && l.ma8 != l.edge[0]) {
            if (p_.resultBlurModify) {
                if (l.m90 && !l.m90->initializeDevice(device)) return false;
                if (l.m98 && !l.m98->initializeDevice(device)) return false;
            } else if (!l.ma8->initializeDevice(device)) {
                return false;
            }
        }
    }
    if (t220_ && t220_ != effect_ && !t220_->initializeDevice(device)) return false;
    return true;
}

// ClearAllGPUResources (0x14042b930): its pool; +0x220 unless it is the
// effect texture; (the composite scatter's arrays: none here); the reduce
// chain; per level the result (+0xa0) and +0xa8 (with the modify +0x80,
// +0x88, +0x90, +0x98), +0x48, +0x50 — and +0x50 again when +0x58 is set,
// as the binary does —, +0xb0, +0xb8.
bool DepthOfField::clearAllGPUResources(const float* colour) {
    pool_.clearAllGPUResources(colour);
    if (t220_ && t220_ != effect_) t220_->clearAllGPUResources(colour);
    for (RenderTexture* t : reduce_) t->clearAllGPUResources(colour);
    for (DofLevel& l : levels_) {
        RenderTexture* last;
        if (!p_.resultBlurModify) {
            l.result->clearAllGPUResources(colour);
            last = l.ma8;
        } else {
            if (l.m80) l.m80->clearAllGPUResources(colour);
            if (l.m88) l.m88->clearAllGPUResources(colour);
            if (l.m90) l.m90->clearAllGPUResources(colour);
            last = l.m98;
        }
        if (last) last->clearAllGPUResources(colour);
        if (l.edge[0]) l.edge[0]->clearAllGPUResources(colour);
        if (l.edge[1]) l.edge[1]->clearAllGPUResources(colour);
        if (l.p58) l.edge[1]->clearAllGPUResources(colour);
    }
    return true;
}

} // namespace oac::yebis
