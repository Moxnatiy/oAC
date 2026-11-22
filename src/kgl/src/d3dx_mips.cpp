#include "kgl/d3dx_mips.h"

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

std::vector<std::uint8_t> triangleDownsampleRGBA32F(const std::vector<std::uint8_t>& src, std::uint32_t sw, std::uint32_t sh,
                                                    std::uint32_t dw, std::uint32_t dh) {
    std::vector<float> in(src.size() / 4);
    std::memcpy(in.data(), src.data(), in.size() * 4);
    const std::vector<float> f = triangleFilterRGBA(in, sw, sh, dw, dh, false);
    std::vector<std::uint8_t> out(f.size() * 4);
    std::memcpy(out.data(), f.data(), out.size());
    return out;
}

std::vector<std::uint8_t> triangleDownsampleRGBA8(const std::vector<std::uint8_t>& src, std::uint32_t sw, std::uint32_t sh,
                                                  std::uint32_t dw, std::uint32_t dh) {
    const float inv255 = B(0x3b808081); // Decode: byte · 0.00392156886
    const float k255 = B(0x437f0000);   // Encode: 255
    std::vector<float> in(src.size());
    for (std::size_t i = 0; i < src.size(); ++i) in[i] = static_cast<float>(src[i]) * inv255;
    const std::vector<float> f = triangleFilterRGBA(in, sw, sh, dw, dh);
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
