#include "kgl/d3dx_mips.h"

#include "kgl/image.h"

#include <algorithm>

#include <cmath>
#include <cstring>

namespace oac::kgl {

namespace {

float B(std::uint32_t bits) {
    float f;
    std::memcpy(&f, &bits, 4);
    return f;
}

} // namespace

// Ported from the decompilation of 0x180019a84; the float grouping is the
// decompiler's (not checked in the disassembly yet).
std::vector<std::vector<TriangleTap>> triangleFilterTaps(std::uint32_t src, std::uint32_t dst, bool wrap) {
    std::vector<std::vector<TriangleTap>> taps(src);
    if (src == 0 || dst == 0) return taps;
    const float fdst = static_cast<float>(dst);
    const float scale = fdst / static_cast<float>(src);
    const float halfInv = B(0x3f000000) / scale; // 0.5 / scale
    std::int32_t cur = 0;
    for (std::uint32_t u = 0; u < src; ++u) {
        float acc = 0.0f;
        for (std::uint32_t k = 0; k < 2; ++k) {
            const float f20 = (static_cast<float>(k) + static_cast<float>(u)) - B(0x3f000000);
            float x0 = f20 * scale;
            float x1 = x0 + scale;
            if (!wrap) {
                if (x0 < 0.0f) x0 = 0.0f;
                if (fdst < x1) x1 = fdst;
            }
            std::int32_t i = static_cast<std::int32_t>(std::floor(x0));
            float lo = static_cast<float>(i);
            std::int32_t iWrapped = i - static_cast<std::int32_t>(dst);
            while (lo < x1) {
                float hi = lo + B(0x3f800000);
                std::int32_t idx;
                if (i < 0) idx = static_cast<std::int32_t>(dst) * 2 + iWrapped;
                else idx = i >= static_cast<std::int32_t>(dst) ? iWrapped : i;
                if (idx != cur) {
                    if (B(0x3727c5ac) < acc) taps[u].push_back({static_cast<std::uint32_t>(cur), acc});
                    acc = 0.0f;
                    cur = idx;
                }
                if (lo < x0) lo = x0;
                if (x1 < hi) hi = x1;
                float w;
                bool general = wrap;
                if (!wrap) {
                    w = B(0x3f800000);
                    if (0.0f <= f20) {
                        if (f20 + B(0x3f800000) < static_cast<float>(src)) general = true;
                        else w = 0.0f;
                    }
                }
                if (general) w = (hi + lo) * halfInv - f20;
                if (k != 0) w = B(0x3f800000) - w;
                ++i;
                ++iWrapped;
                acc = acc + (hi - lo) * w;
                lo = static_cast<float>(i);
            }
        }
        if (B(0x3727c5ac) < acc) taps[u].push_back({static_cast<std::uint32_t>(cur), acc});
    }
    return taps;
}

std::vector<float> triangleFilterRGBA(const std::vector<float>& src, std::uint32_t sw, std::uint32_t sh, std::uint32_t dw,
                                      std::uint32_t dh, bool clamp) {
    const auto xt = triangleFilterTaps(sw, dw, true);
    const auto yt = triangleFilterTaps(sh, dh, true);
    // How many source rows feed each destination row (TF_Row's count).
    std::vector<int> remaining(dh, 0);
    for (const auto& row : yt)
        for (const TriangleTap& t : row) ++remaining[t.dst];
    std::vector<float> out(static_cast<std::size_t>(dw) * dh * 4, 0.0f);
    std::vector<bool> started(dh, false);
    for (std::uint32_t y = 0; y < sh; ++y) {
        for (const TriangleTap& t : yt[y]) started[t.dst] = true;
        const float* line = src.data() + static_cast<std::size_t>(y) * sw * 4;
        for (std::uint32_t x = 0; x < sw; ++x) {
            const float* p = line + static_cast<std::size_t>(x) * 4;
            for (const TriangleTap& ty : yt[y]) {
                float* a = out.data() + static_cast<std::size_t>(ty.dst) * dw * 4;
                for (const TriangleTap& tx : xt[x]) {
                    const float w = tx.weight * ty.weight;
                    float* c = a + static_cast<std::size_t>(tx.dst) * 4;
                    c[0] = w * p[0] + c[0];
                    c[1] = w * p[1] + c[1];
                    c[2] = w * p[2] + c[2];
                    c[3] = w * p[3] + c[3];
                }
            }
        }
        for (const TriangleTap& ty : yt[y]) {
            if (--remaining[ty.dst] != 0 || !clamp) continue;
            // The row clamped to [0, 1] (the UNORM type, 0x2020202).
            float* a = out.data() + static_cast<std::size_t>(ty.dst) * dw * 4;
            for (std::size_t i = 0; i < static_cast<std::size_t>(dw) * 4; ++i) {
                float v = a[i];
                if (0.0f <= v) {
                    if (B(0x3f800000) <= v) v = B(0x3f800000);
                } else {
                    v = 0.0f;
                }
                a[i] = v;
            }
        }
    }
    return out;
}

std::vector<float> linearFilterRGBA(const std::vector<float>& src, std::uint32_t sw, std::uint32_t sh, std::uint32_t dw,
                                    std::uint32_t dh) {
    struct Tap {
        std::uint32_t i0, i1;
        float w0, w1;
    };
    // 0x180018f10 (wrap: no MIRROR bit in the filter).
    auto taps = [](std::uint32_t s, std::uint32_t d) {
        std::vector<Tap> t(d);
        const float ratio = static_cast<float>(s) / static_cast<float>(d);
        for (std::uint32_t u = 0; u < d; ++u) {
            const float x = (static_cast<float>(u) + B(0x3f000000)) * ratio + B(0x3f000000);
            const auto i = static_cast<std::int32_t>(x);
            const float w0 = (static_cast<float>(i) + B(0x3f800000)) - x;
            std::int32_t i0 = i - 1;
            if (i0 < 0) i0 = static_cast<std::int32_t>(s) - 1;
            std::uint32_t i1 = static_cast<std::uint32_t>(i);
            if (i1 >= s) i1 = 0;
            t[u] = {static_cast<std::uint32_t>(i0), i1, w0, B(0x3f800000) - w0};
        }
        return t;
    };
    const auto xt = taps(sw, dw), yt = taps(sh, dh);
    std::vector<float> out(static_cast<std::size_t>(dw) * dh * 4);
    for (std::uint32_t y = 0; y < dh; ++y) {
        const float* r0 = src.data() + static_cast<std::size_t>(yt[y].i0) * sw * 4;
        const float* r1 = src.data() + static_cast<std::size_t>(yt[y].i1) * sw * 4;
        for (std::uint32_t x = 0; x < dw; ++x) {
            const Tap& tx = xt[x];
            float* o = out.data() + (static_cast<std::size_t>(y) * dw + x) * 4;
            for (int c = 0; c < 4; ++c) {
                const float a = tx.w0 * r0[tx.i0 * 4 + c] + tx.w1 * r0[tx.i1 * 4 + c];
                const float b = tx.w0 * r1[tx.i0 * 4 + c] + tx.w1 * r1[tx.i1 * 4 + c];
                o[c] = a * yt[y].w0 + b * yt[y].w1;
            }
        }
    }
    return out;
}

std::vector<std::uint8_t> triangleDownsampleRGBA32F(const std::vector<std::uint8_t>& src, std::uint32_t sw, std::uint32_t sh,
                                                    std::uint32_t dw, std::uint32_t dh, MipFilter filter) {
    std::vector<float> in(src.size() / 4);
    std::memcpy(in.data(), src.data(), in.size() * 4);
    const std::vector<float> f =
        filter == MipFilter::Linear ? linearFilterRGBA(in, sw, sh, dw, dh) : triangleFilterRGBA(in, sw, sh, dw, dh, false);
    std::vector<std::uint8_t> out(f.size() * 4);
    std::memcpy(out.data(), f.data(), out.size());
    return out;
}

void completeMipChain(Image& img, MipFilter filter) {
    int bc = 0;
    if (img.format == SDL_GPU_TEXTUREFORMAT_BC1_RGBA_UNORM) bc = 1;
    if (img.format == SDL_GPU_TEXTUREFORMAT_BC2_RGBA_UNORM) bc = 2;
    if (img.format == SDL_GPU_TEXTUREFORMAT_BC3_RGBA_UNORM) bc = 3;
    const bool f32 = img.format == SDL_GPU_TEXTUREFORMAT_R32G32B32A32_FLOAT;
    if (!(img.format == SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM || bc != 0 || f32) || img.cube || img.levels.empty()) return;
    std::uint32_t full = 1;
    for (std::uint32_t s = std::max(img.width, img.height); s > 1; s /= 2) ++full;
    std::uint32_t lw = std::max<std::uint32_t>(1, img.width >> (img.levels.size() - 1));
    std::uint32_t lh = std::max<std::uint32_t>(1, img.height >> (img.levels.size() - 1));
    while (img.levels.size() < full) {
        const std::uint32_t nw = std::max<std::uint32_t>(1, lw / 2), nh = std::max<std::uint32_t>(1, lh / 2);
        img.levels.push_back(bc != 0 ? triangleDownsampleBC(bc, img.levels.back(), lw, lh, nw, nh, filter)
                             : f32   ? triangleDownsampleRGBA32F(img.levels.back(), lw, lh, nw, nh, filter)
                                     : triangleDownsampleRGBA8(img.levels.back(), lw, lh, nw, nh, filter));
        lw = nw;
        lh = nh;
    }
    img.levelCount = static_cast<std::uint32_t>(img.levels.size());
}

std::vector<std::uint8_t> triangleDownsampleRGBA8(const std::vector<std::uint8_t>& src, std::uint32_t sw, std::uint32_t sh,
                                                  std::uint32_t dw, std::uint32_t dh, MipFilter filter) {
    const float inv255 = B(0x3b808081); // Decode: byte · 0.00392156886
    const float k255 = B(0x437f0000);   // Encode: 255
    std::vector<float> in(src.size());
    for (std::size_t i = 0; i < src.size(); ++i) in[i] = static_cast<float>(src[i]) * inv255;
    const std::vector<float> f =
        filter == MipFilter::Linear ? linearFilterRGBA(in, sw, sh, dw, dh) : triangleFilterRGBA(in, sw, sh, dw, dh);
    std::vector<std::uint8_t> out(f.size());
    for (std::size_t i = 0; i < f.size(); ++i) {
        // Encode: clamped to [0, 255]'s float range, · 255, rounded to
        // nearest even (CVTSS2SI under _controlfp's nearest).
        float v = f[i];
        float e = v < k255 ? v : k255;
        if (e <= 0.0f) v = 0.0f;
        else if (k255 <= v) v = k255;
        long r = std::lrint(v * k255);
        if (r > 255) r = 255;
        if (r < 0) r = 0;
        out[i] = static_cast<std::uint8_t>(r);
    }
    return out;
}

} // namespace oac::kgl
