// CPostEffect::UpdateParameters (0x1403b9d70): the effective parameters
// derived from the set ones, run at the end of Initialize (0x1403c06a4) and
// in the frame (docs/functions/yebis.md, "UpdateParameters"). Ported along
// the path the parameter defaults and Kunos's settings take; the falloffs,
// the light shaft, the motion blur, the heat shimmer particles and the
// vignetting modes are refused (`notPorted()`).

#include "yebis/post_effect.h"

#include "yebis/gpu_format.h"

#include <cstring>

namespace oac::yebis {

namespace {

float B(std::uint32_t bits) {
    float f;
    std::memcpy(&f, &bits, 4);
    return f;
}

constexpr std::uint32_t kOne = 0x3f800000;  // 0x1414196f0
constexpr std::uint32_t kHalf = 0x3f000000; // 0x1414196ec

// FUN_1403cbe60's table (built at 0x14155df18 on first use from the
// constants at 0x14051db50 and 0x14051dba0, then 1): a tonemap format's
// low half → its shader index.
constexpr std::uint32_t kTonemapShader[9] = {0, 1, 0xa, 2, 4, 6, 8, 0xe, 1};

// FUN_1403cbef0(format, ldr) (0x1403cbef0). With `ldr` and a format whose
// halves differ and whose low half is not 8: 0x30001 → 0xc, 0x30002 → 0xd,
// else −1. Otherwise the table's entry, and with `ldr` the even ones
// 2, 4, 6, 8, 10, 14 move to the next.
std::uint32_t tonemapShader(std::uint32_t format, bool ldr, bool& ok) {
    const std::uint32_t lo = format & 0xffffu;
    const std::int32_t hi = static_cast<std::int32_t>(format) >> 16;
    if (ldr && lo != static_cast<std::uint32_t>(hi) && lo != 8) {
        if (format == 0x30001) return 0xc;
        if (format == 0x30002) return 0xd;
        return 0xffffffffu;
    }
    if (lo >= 9) { // past the table: what the binary reads there is not established
        ok = false;
        return 0;
    }
    std::uint32_t r = kTonemapShader[lo];
    if (ldr) {
        switch (r) {
        case 2: return 3;
        case 4: return 5;
        case 6: return 7;
        case 8: return 9;
        case 10: return 0xb;
        case 0xe: return 0xf;
        default: break;
        }
    }
    return r;
}

// The resolve indices: 1 → 2, 4 → 5, 7 → 8, 10 → 11, 13 → 14
// (0x1403b9190..).
std::int32_t resolveIndex(std::int32_t i) {
    switch (i) {
    case 1: return 2;
    case 4: return 5;
    case 7: return 8;
    case 10: return 0xb;
    case 0xd: return 0xe;
    default: return i;
    }
}

} // namespace

const RenderTexture* PostEffect::renderBufferTexture(std::size_t indexOffset) const {
    std::int32_t i = img_.i32(indexOffset);
    if (i == -1) i = renderBuffer_.currentIndex();
    if (i >= renderBuffer_.count()) return nullptr;
    return &renderBuffer_.texture(i);
}

// UpdateParameters_ChangeFormat (0x1403b8f00).
void PostEffect::updateChangeFormat() {
    PostEffectImage& m = img_;
    std::uint32_t f = m.u32(0x6fc);
    if (f == 0xffffffffu) { // PFXTM_AUTO
        f = 2;
        if (m.u8(0x428) != 0) {
            f = 0x50005;
            if (m.u8(0x424) != 0) f = 0x30002;
        } else if (m.u8(0x422) != 0) {
            f = m.u8(0x424) != 0 ? 0x30002 : 0x50008;
        }
    }
    m.u32(0x6fc, f);
    if (m.u8(0x423) != 0 && (f & 0xffffu) == 8)
        m.u32(0x6fc, static_cast<std::uint32_t>(static_cast<std::int32_t>(f) >> 16) | (f & 0xffff0000u));
    f = m.u32(0x6fc);
    m.u8(0xba3, 0);
    const std::uint32_t hi = f & 0xffff0000u;
    m.u8(0xba2, static_cast<std::int32_t>(f & 0xffffu) == (static_cast<std::int32_t>(f) >> 16));
    if (m.u8(0x427) != 0 && (f & 0xffffu) != 8) m.u8(0xba3, 1);
    bool ok = true;
    m.u32(0x50c, tonemapShader(f, m.u8(0xba3) != 0, ok));
    if (!ok) refuse("UpdateParameters_ChangeFormat: a tonemap format past FUN_1403cbe60's table");
    m.u64(0x4f0, 0);
    m.u32(0x4f8, 0);
    bool tail = true;
    if (hi == 0) {
        m.u64(0x4e8, 0);
        m.u64(0x4f0, 0);
        m.u32(0x4fc, 0);
        tail = false;
    } else {
        const bool b85 = m.u8(0xb85) != 0;
        switch (hi) {
        case 0x30000: m.u32(0x4f4, 3); m.u32(0x4f8, 0x10); m.i32(0x4f0, 2 - b85); break;
        case 0x40000: m.u32(0x4f4, 6); m.u32(0x4f8, 0x11); m.i32(0x4f0, 5 - b85); break;
        case 0x50000: m.u32(0x4f4, 9); m.u32(0x4f8, 0x12); m.i32(0x4f0, 8 - b85); break;
        case 0x60000: m.u32(0x4f4, 0xc); m.u32(0x4f8, 0x13); m.i32(0x4f0, 0xb - b85); break;
        case 0x70000: m.u64(0x4f4, 0xf); m.i32(0x4f0, 0xe - b85); break;
        default: break;
        }
    }
    if (tail) {
        const std::uint32_t v = m.u32(0x4f0);
        m.u32(0x4fc, v);
        if (m.u8(0x427) == 0) {
            m.u32(0x4e8, v);
            m.u32(0x4ec, 0);
        } else {
            m.u32(0x4ec, v);
            m.u32(0x4e8, 0);
        }
        if (m.u8(0x422) != 0) {
            if (hi == 0x70000) {
                m.u32(0x4e8, v);
            } else {
                m.u64(0x4ec, 0);
                m.u32(0x4e8, 0);
                m.u32(0x4f4, 0);
            }
        }
        if (m.u8(0x424) != 0) {
            m.u32(0x4e8, 3);
            m.u32(0x4f0, 3);
            m.u64(0x4f4, 1);
        }
    }
    m.i32(0x500, resolveIndex(m.i32(0x4e8)));
    m.i32(0x504, resolveIndex(m.i32(0x4ec)));
    m.i32(0x508, resolveIndex(m.i32(0x4f0)));
    // +0xb0c = +0x700 / +0x704 clamped to [0.1 (0x3dcccccd), 32 (0x42000000),
    // or 16 (0x41800000) with +0x426].
    const float r = m.f32(0x700) / m.f32(0x704);
    const float lim = m.u8(0x426) != 0 ? B(0x41800000) : B(0x42000000);
    if (B(0x3dcccccd) <= r) m.f32(0xb0c, r <= lim ? r : lim);
    else m.f32(0xb0c, B(0x3dcccccd));
}

// UpdateParameters_DepthOfFieldFactorStore (0x1403b8df0): the smallest
// fixed-point width (FX8 → 8, FX16 → 16; FUN_1403cc3e0) among the copy's
// format (+0x460; else +0x510; the depth-factor source's when there is
// one), the effect buffer's (+0x468) and the aperture filter's (the depth
// of field's +0xd0), 0 when none is fixed point.
void PostEffect::updateDofFactorStore() {
    if (!d_.dof128) return;
    d3d::Format formats[3];
    const RenderTexture* copy = renderBufferTexture(0x460);
    formats[0] = copy ? copy->param().format : img_.u32(0x510);
    const RenderTexture* effect = renderBufferTexture(0x468);
    formats[1] = effect ? effect->param().format : 0; // the binary reads +0x44 of a null pointer here
    formats[2] = dof_.param().filterFormat;
    if (depthFactor_.renderTexture) formats[0] = depthFactor_.renderTexture->param().format;
    else if (depthFactor_.texture) formats[0] = depthFactor_.texture->pixelDesc().format;
    std::uint32_t best = 0xffffffffu;
    for (d3d::Format f : formats) {
        if (f == 0) continue;
        std::uint32_t w;
        if (isFX8Format(f)) w = 8;
        else if (isFX16Format(f)) w = 0x10;
        else continue;
        if (!(best <= w)) best = w;
    }
    dof_.setFactorStore(best == 0xffffffffu ? 0 : static_cast<std::int32_t>(best));
}

// UpdateParameters_DepthOfFieldOpticalParameters (0x1403b92f0).
bool PostEffect::updateDofOptical() {
    PostEffectImage& m = img_;
    m.u8(0x6c9, 0);
    m.u8(0xb88, 0);
    const float nearZ = m.f32(0x52c), farZ = m.f32(0x530);
    // The focus range +0x724..+0x728 from +0x71c..+0x720: into (near,
    // far·0.99 (0x3f7d70a4)) and (.., far); a far end ≤ 0 is the far
    // plane; one not past the near end moves 1 % (0x3c23d70a) of the way.
    float a = m.f32(0x71c);
    float b = m.f32(0x720);
    const float lim = farZ * B(0x3f7d70a4);
    if (!(a > nearZ)) a = nearZ;
    if (!(a < lim)) a = lim;
    if (!(b < farZ)) b = farZ;
    if (b <= 0.0f) b = farZ;
    if (b <= a) b = (farZ - a) * B(0x3c23d70a) + a;
    m.f32(0x724, a);
    m.f32(0x728, b);
    if (m.u8(0x9d1) != 0) return refuse("UpdateParameters_DepthOfFieldOpticalParameters: the motion blur");
    if (m.u8(0xaf8) != 0 && m.f32(0xb00) > 0.0f && m.f32(0xafc) > 0.0f)
        return refuse("UpdateParameters_DepthOfFieldOpticalParameters: the antialias falloff");
    if (m.u8(0x671) != 0) return refuse("UpdateParameters_DepthOfFieldOpticalParameters: the light shaft");
    if (m.u8(0xa40) != 0) return refuse("UpdateParameters_DepthOfFieldOpticalParameters: the heat shimmer");
    m.u8(0x9ac, 0);
    updateDofFactorStore();
    m.i32(0xbb0, -1);
    // Without the falloffs the depth range is the scene's.
    const float farUsed = farZ;
    if (d_.dof128) {
        // EDEPTHOFFIELDAPERTUREPARAM through {0, 1, 2, 3} (0x14155dfa0 from
        // 0x140513b90).
        const std::int32_t ap = m.i32(0x6d4);
        if (ap < 0 || ap > 3) return refuse("UpdateParameters_DepthOfFieldOpticalParameters: an aperture param past 3");
        dof_.setDepthOfFieldParameters(nearZ, farZ, m.f32(0x538), m.f32(0x53c), m.f32(0x540), m.f32(0x6cc),
                                       m.f32(0x6d0), m.f32(0x6d8), ap, m.f32(0x6dc), m.f32(0x6e0), m.f32(0x6ec),
                                       m.f32(0x6f0), 0.0f);
        dof_.params().u8(0x380, 0);
        if (m.i32(0x730) == 2) return refuse("UpdateParameters_DepthOfFieldOpticalParameters: the optical vignetting");
        m.u8(0xb88, dof_.params().u8(0x164));
        m.f32(0xba8, dof_.getAiryDiscDiameterToScreenRatio(m.f32(0x9b0), B(kOne)) * B(kHalf));
    }
    const bool b87 = !(m.f32(0x6d8) <= 0.0f || nearZ <= 0.0f || farZ <= nearZ || m.u8(0xb88) == 0 ||
                       m.u8(0x930) == 0);
    m.u8(0xb87, b87);
    if (!b87) {
        m.f32(0xb9c, farUsed);
        m.u64(0xb8c, 0x3f800000);
        if (m.u8(0x72c) != 0)
            return refuse("UpdateParameters_DepthOfFieldOpticalParameters: the float-format depth factor range");
    } else {
        m.f32(0xb9c, m.f32(0x6cc));
        const Bytes<0x478>& o = dof_.params();
        m.u64(0xb8c, o.u64(0x1b4));
        m.u64(0xb94, o.u64(0x1bc));
    }
    m.f32(0xb94, B(kOne) / m.f32(0xb8c));
    m.f32(0xb98, -(m.f32(0xb90) / m.f32(0xb8c)));
    return true;
}

// UpdateParameters_Base (0x1403b46c0).
bool PostEffect::updateBase() {
    PostEffectImage& m = img_;
    const bool off = m.u8(0x6ea) != 0;
    // UpdateParameters_EffectiveApertureAiryDiscEnable (0x1403ba090).
    if (m.u8(0x9ad) != 0) {
        if (!(off || m.u8(0xb88) == 0 || (m.u8(0x9b5) == 0 && m.u8(0xb87) == 0)))
            return refuse("UpdateParameters_EffectiveApertureAiryDiscEnable: the Airy disc");
    }
    m.u8(0xba5, 0);
    // The ambient occlusion (0x1403ba040's rule, inline).
    std::uint8_t ao = m.u8(0xab9);
    if (m.f32(0xac8) <= 0.0f || m.f32(0xacc) <= 0.0f || m.f32(0xad0) <= 0.0f) ao = 0;
    else if (ao != 0 && off) ao = 0;
    m.u8(0xbcc, ao);
    std::uint8_t g = 0;
    if (m.u8(0x9b6) != 0) {
        g = off ? 0 : m.u8(0x9b6);
        if (m.f32(0x9b8) == 0.0f && m.f32(0x9bc) == 0.0f && m.f32(0x9c0) == 0.0f) g = 0;
    }
    m.u8(0xbac, g);
    const std::uint8_t c990 = m.u8(0x990);
    g = 0;
    if (c990 != 0) {
        g = off ? 0 : c990;
        if (m.f32(0x99c) == 0.0f && m.f32(0x9a0) == 0.0f && m.f32(0x9a4) == 0.0f && m.f32(0x9a8) == 0.0f) g = 0;
    }
    m.u8(0x991, g);
    m.u8(0x999, c990 != 0 && m.u8(0x998) != 0);
    m.u8(0xaf9, off ? 0 : m.u8(0xaf8));
    // UpdateParameters_EffectiveHeatShimmerParticleEnable (0x1403ba2e0).
    m.u16(0xbc4, 0);
    if (m.u8(0xa40) != 0 && !off && m.i32(0xa44) >= 0 && m.u64(0xa48) != 0)
        return refuse("UpdateParameters_EffectiveHeatShimmerParticleEnable: the particles");
    const std::uint8_t bc7 = off ? 0 : m.u8(0x948);
    m.u8(0xbc7, bc7);
    m.u8(0xbc6, off ? 0 : (bc7 != 0 || m.u8(0x950) != 0));
    m.u8(0xbc8, off ? 0 : (m.u8(0xf0) != 0 && m.u64(0xe8) != 0));
    const bool hasDepth = m.i32(0x408) == 8 || depthFactor_.renderTexture || depthFactor_.texture;
    m.u8(0xbc9, m.u8(0x70) != 0 && m.u8(0xb87) != 0 && m.u64(0x68) != 0 && hasDepth);
    if (m.u8(0x9ac) != 0) return refuse("UpdateParameters_Base: the light shaft");
    glare_.disableLightShaft();
    m.u8(0xbad, 0);
    m.u32(0xbb4, 0);
    m.i32(0xbb0, -1);
    if (m.u8(0x9d1) != 0 && !off) return refuse("UpdateParameters_Base: the motion blur");
    m.u8(0xbb8, 0);
    if (m.u8(0x427) != 0 && (m.u32(0x6fc) & 0xffff0000u) == 0x70000) m.u8(0xb87, 0);
    // GetAntialiasFalloffEnable (0x1403baba0).
    bool aaFalloff = false;
    if (m.u8(0xaf8) != 0) {
        const float f1 = m.f32(0xb00), f2 = m.f32(0xafc);
        aaFalloff = 0.0f < f1 && 0.0f < f2 && f1 != f2 && (f2 <= f1 || m.f32(0x52c) < f2) &&
                    (f1 <= f2 || f2 < m.f32(0x530));
    }
    const bool bca = m.u8(0xbb8) != 0 || m.u8(0xbc4) != 0 || m.u8(0x9ac) != 0 || aaFalloff;
    m.u8(0xbca, bca);
    const bool bcb = bca || m.u8(0xb87) != 0;
    m.u8(0xbcb, bcb);
    m.u64(0x98, 0);
    m.u8(0xbcd, m.u8(0xbcc) != 0);
    bool b89 = bcb;
    if (bcb) {
        if (m.i32(0x408) != 8) b89 = false;
        if (depthFactor_.renderTexture || depthFactor_.texture) b89 = false;
    }
    m.u8(0xb89, b89);
    if (m.u8(0x9) == 0 && b89 && effectSource_ != nullptr && m.i32(0x408) == 8)
        return refuse("UpdateParameters_Base: the depth texture as the effect source (returns 0x80004005)");
    m.u8(0xbce, 0);
    m.u16(0xb8a, 0);
    if (bcb && !b89 && !depthFactor_.renderTexture && !depthFactor_.texture) m.u16(0xb8a, 0x101);
    const bool ba0 = m.u8(0xb87) || m.u8(0xbcc) || m.u8(0xaf9) || m.u8(0x991) || m.u8(0x999) || m.u8(0xbc7) ||
                     m.u8(0xba5) || m.u8(0xbac) || m.u8(0xbad) || m.u8(0xbc4);
    m.u8(0xba0, ba0);
    m.u8(0xba1, b89 || m.u8(0xb84) != 0);
    return true;
}

// UpdateParameters_TonemapDestination (0x1403b9cd0): +0xbd0 the tonemap's
// target — +0xd0, else +0xd8's level surface (vtable +0xa0), else +0xe0's
// current one, else the device's back buffer (+0x20).
bool PostEffect::updateTonemapDestination() {
    PostEffectImage& m = img_;
    if (m.u64(0xd0) != 0 || m.u64(0xd8) != 0 || m.u64(0xe0) != 0)
        return refuse("UpdateParameters_TonemapDestination: a tonemap destination");
    m.u64(0xbd0, reinterpret_cast<std::uintptr_t>(device_.backBuffer()));
    return true;
}

// UpdateParameters (0x1403b9d70).
bool PostEffect::updateParameters() {
    PostEffectImage& m = img_;
    updateChangeFormat();
    if (!notPorted_.empty()) return false;
    if (!updateDofOptical()) return false;
    if (!updateBase()) return false;
    glare_.setPerspectiveByFrustum(m.f32(0x538), m.f32(0x53c), m.f32(0x540));
    glare_.setVignettingOn(m.i32(0x730) != 0);
    if (m.i32(0x730) != 0) return refuse("UpdateParameters: the vignetting modes");
    if (!updateTonemapDestination()) return false;
    // CTextureUtil::SetRenderSceneHeightReverse_Gcm(+0xa) (0x14040d930):
    // CTextureUtil +0x2161c = 0 whatever the argument (not kept: nothing
    // reads it on this platform's path).
    return true;
}

} // namespace oac::yebis
