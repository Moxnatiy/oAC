#include "yebis/texture_luminance.h"

#include "core/crt.h"

#include <algorithm>
#include <cmath>

namespace oac::yebis {

namespace {

constexpr float kOne = 1.0f;            // 0x3f800000 (0x1414196f0)
constexpr float kRoundUp = 0.99000001f; // 0x3f7d70a4 (0x1404e0fcc)
constexpr double kTwo = 2.0;            // 0x4000000000000000

} // namespace

std::int32_t adjustTextureSizeRoundDown(std::int32_t n) {
    const double l = crt::log(static_cast<double>(n));
    const double l2 = crt::log(kTwo);
    return static_cast<std::int32_t>(crt::pow(kTwo, static_cast<double>(static_cast<std::int32_t>(l / l2))));
}

bool TextureLuminance::createSystemObjects(const RenderTexture& source, std::uint32_t ratio, std::uint32_t mode,
                                           TexturePool& pool) {
    target_ = std::make_unique<RenderTexture>();
    mode_ = mode;
    target_->initialize({0x1400, 1, 1, 0x1c, 1, 0, 0, 0});
    if (ratio < 2) ratio = 2;
    // The source's used size rounded down to a power of two (the same
    // double log/pow as GPUMath_AdjustTextureSizeRoundDown, inline).
    std::uint32_t w = static_cast<std::uint32_t>(adjustTextureSizeRoundDown(static_cast<std::int32_t>(source.usedWidth())));
    std::uint32_t h = static_cast<std::uint32_t>(adjustTextureSizeRoundDown(static_cast<std::int32_t>(source.usedHeight())));
    const float iw = kOne / static_cast<float>(w), ih = kOne / static_cast<float>(h);
    const float m = iw <= ih ? ih : iw;
    const float lm = crt::logf(m);
    const float lr = crt::logf(kOne / static_cast<float>(ratio));
    reduceLevels_ = std::max(0, static_cast<std::int32_t>(std::ceil(lm / lr)) - 1);
    reduce_.clear();
    for (std::int32_t i = 0; i < reduceLevels_; ++i) {
        w = static_cast<std::uint32_t>(static_cast<std::int64_t>(static_cast<float>(w) / static_cast<float>(ratio) + kRoundUp));
        h = static_cast<std::uint32_t>(static_cast<std::int64_t>(static_cast<float>(h) / static_cast<float>(ratio) + kRoundUp));
        reduce_.push_back(pool.allocateOne(w, h, 0x1c, true, 0, 0));
    }
    return true;
}

// CreateDeviceResources (0x140431ed0): the 1×1 target, sampler mode 5;
// mode 0 becomes 2 with the device byte +0x8c6, else 4 with occlusion
// queries (+0x8c8), else 1; modes 3 and 4 make occlusion queries
// (CreateQueryOcclusion, vtable +0x238: one for 3, +0x40 for 4 — not
// ported); modes 1..3 the staging surface (+0x98: CreateSurface(the
// target's used size and format, flags 1), vtable +0x218).
bool TextureLuminance::initializeDevice(GPUDevice& device) {
    if (!target_->initializeDevice(device)) return false;
    if (GPUTexture* t = target_->texture()) t->setSamplerStateMode(5);
    if (mode_ == 0) {
        if (device.capabilityByte(0x8c6) == 0) mode_ = device.capabilityByte(0x8c8) != 0 ? 4 : 1;
        else mode_ = 2;
    }
    queries44_ = mode_ == 4 ? queries40_ : (mode_ == 3 ? 1 : 0);
    if (queries44_ > 0 && mode_ - 3u < 2) return false; // occlusion queries: not ported
    if (mode_ - 1u < 3) {
        system_ = device.createSystemSurface(target_->usedWidth(), target_->usedHeight(), target_->param().format, 1);
        if (!system_) return false;
    }
    u7c_ = 0;
    return true;
}

bool TextureLuminanceManage::initialize(const TexLumManageParam& p, TexturePool& pool) {
    p_ = p;
    target_ = std::make_unique<RenderTexture>();
    target_->initialize({0x400, p.width, p.height, 0x1c, 1, 0, 0, 0});
    const std::int32_t q = p.kind == 0 ? 0 : (p.kind == 1 ? 3 : p.kind - 1);
    luminance_.setQueryCount40(q);
    return luminance_.createSystemObjects(*target_, p.ratio, 0, pool);
}

bool TextureLuminanceManage::initializeDevice(GPUDevice& device) {
    if (!target_->initializeDevice(device)) return false;
    return luminance_.initializeDevice(device);
}

} // namespace oac::yebis
