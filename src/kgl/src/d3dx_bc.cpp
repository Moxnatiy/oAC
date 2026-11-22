// d3dx11_43.dll's BC1/BC2/BC3 block codecs and the BC path of its mip
// generation (docs/functions/kgl.md "Textures as D3DX makes them"). Ported
// from the decompilation of D3DX11DecodeDXT1/3/5 (0x18002e4d0, 0x18002e72c,
// 0x18002e7b8), D3DX11EncodeDXT1/3/5 (0x18002e960, 0x18002ead8,
// 0x18002ec44), the colour core FUN_18002dabc, its endpoint search
// FUN_18002d368, the 5:6:5 packing FUN_18002d248 and the alpha endpoints
// FUN_18002fb74 — without the dither paths (the mip filter has no DITHER
// bit). The float grouping is the decompiler's; tex_cmp checks the result.

#include "kgl/d3dx_mips.h"

#include <cstring>

namespace oac::kgl {

namespace {

float B(std::uint32_t bits) {
    float f;
    std::memcpy(&f, &bits, 4);
    return f;
}

const float kHalf = B(0x3f000000), kOne = B(0x3f800000);
const float k1_31 = B(0x3d042108), k1_63 = B(0x3c820821), k1_3 = B(0x3eaaaaab), k2_3 = B(0x3f2aaaab);
const float k1_255 = B(0x3b808081);
// The perceptual weights in .data (0x180040ed0..d8) and their inverses
// (0x180040ee0..e8), read from the DLL.
const float kLum[3] = {B(0x3e981530), B(0x3f800000), B(0x3dce6734)};
const float kLumInv[3] = {B(0x4057762e), B(0x3f800000), B(0x411ec1dd)};

std::uint16_t u16(const std::uint8_t* p) { return static_cast<std::uint16_t>(p[0] | (p[1] << 8)); }
std::uint32_t u32(const std::uint8_t* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | (static_cast<std::uint32_t>(p[3]) << 24); }
void put16(std::uint8_t* p, std::uint16_t v) {
    p[0] = static_cast<std::uint8_t>(v);
    p[1] = static_cast<std::uint8_t>(v >> 8);
}
void put32(std::uint8_t* p, std::uint32_t v) {
    for (int i = 0; i < 4; ++i) p[i] = static_cast<std::uint8_t>(v >> (8 * i));
}

// FUN_18002d248: each channel clamped to [0, 1], (int)(c · 31 + 0.5) and
// (int)(g · 63 + 0.5) packed 5:6:5.
std::uint16_t encode565(const float c[3]) {
    float r = c[0], g = c[1], b = c[2];
    r = 0.0f <= r ? (kOne < r ? kOne : r) : 0.0f;
    g = 0.0f <= g ? (kOne < g ? kOne : g) : 0.0f;
    float bb = 0.0f;
    if (0.0f <= b) bb = kOne < b ? kOne : b;
    const auto ri = static_cast<std::int64_t>(r * B(0x41f80000) + kHalf);
    const auto gi = static_cast<std::int64_t>(g * B(0x427c0000) + kHalf);
    const auto bi = static_cast<std::int64_t>(bb * B(0x41f80000) + kHalf);
    return static_cast<std::uint16_t>(((static_cast<std::uint16_t>(ri) << 6 | static_cast<std::uint16_t>(gi)) << 5) |
                                      static_cast<std::uint16_t>(bi));
}

// FUN_18002d368: the colour endpoints of 16 weighted colours (`steps` 3
// or 4).
void optimizeRGB(float a[3], float b[3], const float col[16][4], unsigned steps) {
    static const float from4[4] = {B(0x3f800000), B(0x3f2aaaab), B(0x3eaaaaab), 0.0f};
    static const float to4[4] = {0.0f, B(0x3eaaaaab), B(0x3f2aaaab), B(0x3f800000)};
    static const float from3[3] = {B(0x3f800000), B(0x3f000000), 0.0f};
    static const float to3[3] = {0.0f, B(0x3f000000), B(0x3f800000)};
    const float* from = steps == 3 ? from3 : from4;
    const float* to = steps == 3 ? to3 : to4;
    float minR = kLum[0], minG = kLum[1], minB = kLum[2];
    float maxR = 0.0f, maxG = 0.0f, maxB = 0.0f;
    for (int i = 0; i < 16; ++i) {
        const float r = col[i][0], g = col[i][1], bl = col[i][2];
        if (r < minR) minR = r;
        if (g < minG) minG = g;
        if (bl < minB) minB = bl;
        if (maxR < r) maxR = r;
        if (maxG < g) maxG = g;
        if (maxB < bl) maxB = bl;
    }
    float dr = maxR - minR, dg = maxG - minG, db = maxB - minB;
    const float len = dg * dg + dr * dr + db * db;
    if (B(0x00800000) <= len) {
        const float inv = kOne / len;
        // The factors inv · d are formed once (the disassembly, 0x18002d4f0..):
        // (c − mid) · (inv · d), not ((c − mid) · inv) · d.
        const float fr = inv * dr, fg = inv * dg, fb = inv * db;
        const float midR = (maxR + minR) * kHalf, midG = (maxG + minG) * kHalf, midB = (maxB + minB) * kHalf;
        float d0 = 0.0f, d1 = 0.0f, d2 = 0.0f, d3 = 0.0f;
        for (int i = 0; i < 16; ++i) {
            float x = (col[i][0] - midR) * fr;
            const float z = (col[i][2] - midB) * fb;
            float y = (col[i][1] - midG) * fg;
            float s = y + x;
            x = x - y;
            y = s + z;
            s = s - z;
            d0 = d0 + y * y;
            d1 = d1 + s * s;
            float t = x + z;
            x = x - z;
            d2 = d2 + t * t;
            d3 = d3 + x * x;
        }
        // The diagonal with the largest spread: 0 keeps, 1 swaps blue, 2
        // swaps green, 3 both.
        float best = d0;
        unsigned which = 0;
        const float rest[3] = {d1, d2, d3};
        for (unsigned k = 1; k < 4; ++k) {
            if (best < rest[k - 1]) {
                best = rest[k - 1];
                which = k;
            }
        }
        if ((which & 2) != 0) {
            const float t = minG;
            minG = maxG;
            maxG = t;
        }
        if ((which & 1) != 0) {
            const float t = minB;
            minB = maxB;
            maxB = t;
        }
        if (B(0x39800000) <= len) {
            const float fs = static_cast<float>(steps - 1);
            for (unsigned pass = 0;;) {
                float pal[4][3];
                for (unsigned s = 0; s < steps; ++s) {
                    pal[s][0] = to[s] * maxR + from[s] * minR;
                    pal[s][1] = to[s] * maxG + from[s] * minG;
                    pal[s][2] = to[s] * maxB + from[s] * minB;
                }
                const float er = maxR - minR, eg = maxG - minG, eb = maxB - minB;
                float l = eg * eg + er * er + eb * eb;
                if (l < B(0x39800000)) break;
                l = fs / l;
                // Again the factors e · l formed once (0x18002d7a0..).
                const float kr = er * l, kg = eg * l, kb = eb * l;
                float a2 = 0.0f, b2 = 0.0f;
                float ar = 0.0f, ag = 0.0f, ab = 0.0f, br = 0.0f, bg = 0.0f, bb = 0.0f;
                for (int i = 0; i < 16; ++i) {
                    const float dot = (col[i][1] - minG) * kg + (col[i][0] - minR) * kr + (col[i][2] - minB) * kb;
                    unsigned idx = steps - 1;
                    if (dot < fs) idx = static_cast<unsigned>(static_cast<std::int64_t>(dot + kHalf));
                    // The original reads past its tables for dot < −0.5
                    // (no lower bound); ours stops at the last entry.
                    if (idx >= steps) idx = steps - 1;
                    const float wa = from[idx] * B(0x3e000000);
                    const float wb = to[idx] * B(0x3e000000);
                    a2 = a2 + from[idx] * wa;
                    ar = ar + wa * (pal[idx][0] - col[i][0]);
                    ag = ag + wa * (pal[idx][1] - col[i][1]);
                    ab = ab + wa * (pal[idx][2] - col[i][2]);
                    b2 = b2 + to[idx] * wb;
                    bb = bb + wb * (pal[idx][2] - col[i][2]);
                    bg = bg + wb * (pal[idx][1] - col[i][1]);
                    br = br + wb * (pal[idx][0] - col[i][0]);
                }
                if (0.0f < a2) {
                    a2 = B(0xbf800000) / a2;
                    minB = minB + a2 * ab;
                    minR = minR + a2 * ar;
                    minG = minG + a2 * ag;
                }
                if (0.0f < b2) {
                    b2 = B(0xbf800000) / b2;
                    maxB = maxB + b2 * bb;
                    maxR = maxR + b2 * br;
                    maxG = maxG + b2 * bg;
                }
                const float eps = B(0x37800000);
                if ((ar * ar < eps && ag * ag < eps && ab * ab < eps && br * br < eps && bg * bg < eps && bb * bb < eps) ||
                    ++pass > 7)
                    break;
            }
        }
    }
    a[0] = minR;
    a[1] = minG;
    a[2] = minB;
    b[0] = maxR;
    b[1] = maxG;
    b[2] = maxB;
}

// FUN_18002dabc without dithering: 8 bytes of colour.
void encodeColour(std::uint8_t* out, const float in[16][4], bool allow3) {
    unsigned steps = 4;
    if (allow3) {
        int transparent = 0;
        for (int i = 0; i < 16; ++i)
            if (in[i][3] < kHalf) ++transparent;
        if (transparent == 16) {
            put16(out, 0);
            put16(out + 2, 0xffff);
            put16(out + 4, 0xffff);
            put16(out + 6, 0xffff);
            return;
        }
        steps = transparent != 0 ? 3 : 4;
    }
    float col[16][4];
    for (int i = 0; i < 16; ++i) {
        const float r = static_cast<float>(static_cast<int>(in[i][0] * B(0x41f80000) + kHalf)) * k1_31;
        const float g = static_cast<float>(static_cast<int>(in[i][1] * B(0x427c0000) + kHalf)) * k1_63;
        const float b = static_cast<float>(static_cast<int>(in[i][2] * B(0x41f80000) + kHalf)) * k1_31;
        col[i][0] = r * kLum[0];
        col[i][1] = g * kLum[1];
        col[i][2] = b * kLum[2];
        col[i][3] = kOne;
    }
    float a[3], b[3];
    optimizeRGB(a, b, col, steps);
    const float ua[3] = {kLumInv[0] * a[0], a[1] * kLumInv[1], a[2] * kLumInv[2]};
    const float ub[3] = {b[0] * kLumInv[0], b[1] * kLumInv[1], b[2] * kLumInv[2]};
    const std::uint16_t wa = encode565(ua), wb = encode565(ub);
    if (steps == 4 && wa == wb) {
        put16(out, wa);
        put16(out + 2, wb);
        put16(out + 4, 0);
        put16(out + 6, 0);
        return;
    }
    // Each channel (v · 1/31 or 1/63) · weight (the disassembly after the
    // second FUN_18002d248: the decompiler printed r as weight · v · k).
    float ca[3] = {static_cast<float>(wa >> 11) * k1_31 * kLum[0], static_cast<float>((wa >> 5) & 0x3f) * k1_63 * kLum[1],
                   static_cast<float>(wa & 0x1f) * k1_31 * kLum[2]};
    float cb[3] = {static_cast<float>(wb >> 11) * k1_31 * kLum[0], static_cast<float>((wb >> 5) & 0x3f) * k1_63 * kLum[1],
                   static_cast<float>(wb & 0x1f) * k1_31 * kLum[2]};
    float c0[3], c1[3];
    if ((steps == 3) == (wa <= wb)) {
        put16(out, wa);
        put16(out + 2, wb);
        std::memcpy(c0, ca, sizeof c0);
        std::memcpy(c1, cb, sizeof c1);
    } else {
        put16(out, wb);
        put16(out + 2, wa);
        std::memcpy(c0, cb, sizeof c0);
        std::memcpy(c1, ca, sizeof c1);
    }
    const float dx = c1[0] - c0[0], dy = c1[1] - c0[1], dz = c1[2] - c0[2];
    static const unsigned map3[3] = {0, 2, 1}, map4[4] = {0, 2, 3, 1};
    const unsigned* map = steps == 3 ? map3 : map4;
    const float step = wa == wb ? 0.0f : static_cast<float>(steps - 1) / (dy * dy + dx * dx + dz * dz);
    // d · step formed once (0x18002e153..): the projection is
    // (c − c0) · (d · step).
    const float sx = dx * step, sy = dy * step, sz = dz * step;
    std::uint32_t bits = 0;
    for (int i = 0; i < 16; ++i) {
        std::uint32_t idx;
        if (steps == 3 && !(kHalf <= in[i][3])) {
            idx = 3;
        } else {
            const float r = kLum[0] * in[i][0], g = kLum[1] * in[i][1], bl = kLum[2] * in[i][2];
            const float dot = (g - c0[1]) * sy + (r - c0[0]) * sx + (bl - c0[2]) * sz;
            if (0.0f < dot) idx = dot < static_cast<float>(steps - 1) ? map[static_cast<int>(dot + kHalf)] : 1u;
            else idx = 0;
        }
        bits = (idx << 30) | (bits >> 2);
    }
    put32(out + 4, bits);
}

// FUN_18002fb74: the alpha endpoints (`steps` 6 or 8).
void optimizeAlpha(float& lo, float& hi, const float a[16], unsigned steps) {
    static const float from6[6] = {B(0x3f800000), B(0x3f4ccccd), B(0x3f19999a), B(0x3ecccccd), B(0x3e4ccccd), 0.0f};
    static const float to6[6] = {0.0f, B(0x3e4ccccd), B(0x3ecccccd), B(0x3f19999a), B(0x3f4ccccd), B(0x3f800000)};
    static const float from8[8] = {B(0x3f800000), B(0x3f5b6db7), B(0x3f36db6e), B(0x3f124925),
                                   B(0x3edb6db7), B(0x3e924925), B(0x3e124925), 0.0f};
    static const float to8[8] = {0.0f, B(0x3e124925), B(0x3e924925), B(0x3edb6db7),
                                 B(0x3f124925), B(0x3f36db6e), B(0x3f5b6db7), B(0x3f800000)};
    const float* from = steps == 6 ? from6 : from8;
    const float* to = steps == 6 ? to6 : to8;
    float mn = kOne, mx = 0.0f;
    if (steps == 8) {
        for (int i = 0; i < 16; ++i) {
            if (a[i] < mn) mn = a[i];
            if (mx < a[i]) mx = a[i];
        }
    } else {
        for (int i = 0; i < 16; ++i) {
            if (a[i] < mn && 0.0f < a[i]) mn = a[i];
            if (mx < a[i] && a[i] < kOne) mx = a[i];
        }
        if (mn == mx) mx = kOne;
    }
    const float fs = static_cast<float>(steps - 1);
    for (unsigned pass = 0; B(0x3b800000) <= mx - mn;) {
        float pal[8];
        for (unsigned s = 0; s < steps; ++s) pal[s] = mx * to[s] + mn * from[s];
        if (steps == 6) {
            pal[6] = 0.0f;
            pal[7] = kOne;
        }
        float da = 0.0f, db = 0.0f, a2 = 0.0f, b2 = 0.0f;
        for (int i = 0; i < 16; ++i) {
            const float v = a[i];
            const float s = (v - mn) * (fs / (mx - mn));
            unsigned idx;
            bool use = true;
            if (0.0f < s) {
                if (s < fs) idx = static_cast<unsigned>(static_cast<std::int64_t>(s + kHalf));
                else if (steps == 6 && (mx + kOne) * kHalf <= v) use = false, idx = 0;
                else idx = steps - 1;
            } else if (steps != 6 || mn * kHalf < v) {
                idx = 0;
            } else {
                use = false;
                idx = 0;
            }
            if (use && idx < steps) {
                const float f = from[idx], t = to[idx];
                da = da + f * (v - pal[idx]);
                a2 = a2 + f * f;
                db = db + t * (v - pal[idx]);
                b2 = b2 + t * t;
            }
        }
        float nmn = mn;
        if (0.0f < a2) nmn = mn - da / a2;
        if (0.0f < b2) mx = mx - db / b2;
        mn = nmn;
        if (mx < nmn) {
            mn = mx;
            mx = nmn;
        }
        if ((da * da < B(0x3c800000) && db * db < B(0x3c800000)) || ++pass > 7) break;
    }
    lo = 0.0f <= mn ? (kOne < mn ? kOne : mn) : 0.0f;
    float h = 0.0f;
    if (0.0f <= mx) h = kOne < mx ? kOne : mx;
    hi = h;
}

} // namespace

void decodeDXT1(float out[16][4], const std::uint8_t* block) {
    const std::uint16_t w0 = u16(block), w1 = u16(block + 2);
    float pal[4][4];
    pal[0][0] = static_cast<float>(w0 >> 11) * k1_31;
    pal[0][1] = static_cast<float>((w0 >> 5) & 0x3f) * k1_63;
    pal[0][2] = static_cast<float>(w0 & 0x1f) * k1_31;
    pal[0][3] = kOne;
    pal[1][0] = static_cast<float>(w1 >> 11) * k1_31;
    pal[1][1] = static_cast<float>((w1 >> 5) & 0x3f) * k1_63;
    pal[1][2] = static_cast<float>(w1 & 0x1f) * k1_31;
    pal[1][3] = kOne;
    const float d[3] = {pal[1][0] - pal[0][0], pal[1][1] - pal[0][1], pal[1][2] - pal[0][2]};
    if (w1 < w0) {
        for (int c = 0; c < 3; ++c) {
            pal[2][c] = d[c] * k1_3 + pal[0][c];
            pal[3][c] = d[c] * k2_3 + pal[0][c];
        }
        pal[2][3] = k1_3 * 0.0f + kOne;
        pal[3][3] = k2_3 * 0.0f + kOne;
    } else {
        for (int c = 0; c < 3; ++c) pal[2][c] = d[c] * kHalf + pal[0][c];
        pal[2][3] = kHalf * 0.0f + kOne;
        pal[3][0] = pal[3][1] = pal[3][2] = pal[3][3] = 0.0f;
    }
    std::uint32_t idx = u32(block + 4);
    for (int i = 0; i < 16; ++i, idx >>= 2) std::memcpy(out[i], pal[idx & 3], sizeof pal[0]);
}

void decodeDXT3(float out[16][4], const std::uint8_t* block) {
    decodeDXT1(out, block + 8);
    std::uint32_t a = u32(block);
    for (int i = 0; i < 8; ++i, a >>= 4) out[i][3] = static_cast<float>(a & 0xf) * B(0x3d888889);
    a = u32(block + 4);
    for (int i = 8; i < 16; ++i, a >>= 4) out[i][3] = static_cast<float>(a & 0xf) * B(0x3d888889);
}

void decodeDXT5(float out[16][4], const std::uint8_t* block) {
    decodeDXT1(out, block + 8);
    float pal[8];
    pal[0] = static_cast<float>(block[0]) * k1_255;
    pal[1] = static_cast<float>(block[1]) * k1_255;
    if (block[1] < block[0]) {
        for (unsigned i = 1; i < 7; ++i)
            pal[i + 1] = (static_cast<float>(7 - i) * pal[0] + static_cast<float>(i) * pal[1]) * B(0x3e124925);
    } else {
        for (unsigned i = 1; i < 5; ++i)
            pal[i + 1] = (static_cast<float>(5 - i) * pal[0] + static_cast<float>(i) * pal[1]) * B(0x3e4ccccd);
        pal[6] = 0.0f;
        pal[7] = kOne;
    }
    std::uint32_t a = block[2] | (block[3] << 8) | (block[4] << 16);
    for (int i = 0; i < 8; ++i, a >>= 3) out[i][3] = pal[a & 7];
    a = block[5] | (block[6] << 8) | (block[7] << 16);
    for (int i = 8; i < 16; ++i, a >>= 3) out[i][3] = pal[a & 7];
}

void encodeDXT1(std::uint8_t* block, const float in[16][4]) { encodeColour(block, in, true); }

void encodeDXT3(std::uint8_t* block, const float in[16][4]) {
    std::uint32_t words[2] = {0, 0};
    for (unsigned i = 0; i < 16; ++i) {
        const auto v = static_cast<std::uint32_t>(static_cast<std::uint64_t>(in[i][3] * B(0x41700000) + kHalf));
        words[i >> 3] = (words[i >> 3] >> 4) | (v << 28);
    }
    put32(block, words[0]);
    put32(block + 4, words[1]);
    encodeColour(block + 8, in, false);
}

void encodeDXT5(std::uint8_t* block, const float in[16][4]) {
    float q[16];
    float mn = in[0][3], mx = in[0][3];
    for (int i = 0; i < 16; ++i) {
        q[i] = static_cast<float>(static_cast<int>(in[i][3] * B(0x437f0000) + kHalf)) * k1_255;
        float m = q[i];
        if (mn <= q[i]) {
            m = mn;
            if (mx < q[i]) mx = q[i];
        }
        mn = m;
    }
    encodeColour(block + 8, in, false);
    if (kOne == mn) {
        block[0] = block[1] = 0xff;
        std::memset(block + 2, 0, 6);
        return;
    }
    const unsigned steps = (mn == 0.0f || kOne == mx) ? 6 : 8;
    float lo, hi;
    optimizeAlpha(lo, hi, q, steps);
    const auto ilo = static_cast<std::int64_t>(lo * B(0x437f0000) + kHalf);
    const auto ihi = static_cast<std::int64_t>(hi * B(0x437f0000) + kHalf);
    const auto blo = static_cast<std::uint8_t>(ilo), bhi = static_cast<std::uint8_t>(ihi);
    float flo = static_cast<float>(static_cast<std::uint32_t>(ilo) & 0xff) * k1_255;
    float fhi = static_cast<float>(static_cast<std::uint32_t>(ihi) & 0xff) * k1_255;
    float pal[8];
    static const unsigned map8[8] = {0, 2, 3, 4, 5, 6, 7, 1}, map6[6] = {0, 2, 3, 4, 5, 1};
    const unsigned* map;
    if (steps == 8) {
        if (blo == bhi) {
            block[0] = blo;
            block[1] = bhi;
            std::memset(block + 2, 0, 6);
            return;
        }
        block[0] = bhi;
        block[1] = blo;
        pal[0] = fhi;
        pal[1] = flo;
        for (unsigned i = 1; i < 7; ++i) pal[i + 1] = (static_cast<float>(7 - i) * fhi + static_cast<float>(i) * flo) * B(0x3e124925);
        map = map8;
    } else {
        block[0] = blo;
        block[1] = bhi;
        pal[0] = flo;
        pal[1] = fhi;
        for (unsigned i = 1; i < 5; ++i) pal[i + 1] = (static_cast<float>(5 - i) * flo + static_cast<float>(i) * fhi) * B(0x3e4ccccd);
        pal[6] = 0.0f;
        pal[7] = kOne;
        map = map6;
    }
    const float p0 = pal[0];
    const float scale = pal[0] == pal[1] ? 0.0f : static_cast<float>(steps - 1) / (pal[1] - pal[0]);
    for (unsigned half = 0; half < 2; ++half) {
        std::uint32_t bits = 0;
        for (unsigned i = half * 8; i < half * 8 + 8; ++i) {
            const float v = in[i][3];
            const float s = (v - p0) * scale;
            std::uint32_t idx;
            if (0.0f < s) {
                if (s < static_cast<float>(steps - 1)) idx = map[static_cast<int>(s + kHalf)];
                else if (steps != 6 || v < (pal[1] + kOne) * kHalf) idx = 1;
                else idx = 7;
            } else if (steps != 6 || p0 * kHalf < v) {
                idx = 0;
            } else {
                idx = 6;
            }
            bits = (idx << 21) | (bits >> 3);
        }
        block[2 + half * 3] = static_cast<std::uint8_t>(bits);
        block[3 + half * 3] = static_cast<std::uint8_t>(bits >> 8);
        block[4 + half * 3] = static_cast<std::uint8_t>(bits >> 16);
    }
}

std::vector<std::uint8_t> triangleDownsampleBC(int bc, const std::vector<std::uint8_t>& src, std::uint32_t sw, std::uint32_t sh,
                                               std::uint32_t dw, std::uint32_t dh, MipFilter filter) {
    const std::size_t blockBytes = bc == 1 ? 8 : 16;
    // Decode the whole level.
    std::vector<float> img(static_cast<std::size_t>(sw) * sh * 4);
    const std::uint32_t sbw = (sw + 3) / 4, sbh = (sh + 3) / 4;
    for (std::uint32_t by = 0; by < sbh; ++by)
        for (std::uint32_t bx = 0; bx < sbw; ++bx) {
            float px[16][4];
            const std::uint8_t* blk = src.data() + (static_cast<std::size_t>(by) * sbw + bx) * blockBytes;
            if (bc == 1) decodeDXT1(px, blk);
            else if (bc == 2) decodeDXT3(px, blk);
            else decodeDXT5(px, blk);
            for (std::uint32_t y = 0; y < 4; ++y)
                for (std::uint32_t x = 0; x < 4; ++x) {
                    const std::uint32_t X = bx * 4 + x, Y = by * 4 + y;
                    if (X < sw && Y < sh) std::memcpy(&img[(static_cast<std::size_t>(Y) * sw + X) * 4], px[y * 4 + x], 16);
                }
        }
    const std::vector<float> f =
        filter == MipFilter::Linear ? linearFilterRGBA(img, sw, sh, dw, dh) : triangleFilterRGBA(img, sw, sh, dw, dh);
    // Encode, a partial block filled from columns and rows {0, 0, 0, 1}
    // (CCodecDXT::Encode's table at the block's edge).
    static const std::uint32_t pat[4] = {0, 0, 0, 1};
    const std::uint32_t dbw = (dw + 3) / 4, dbh = (dh + 3) / 4;
    std::vector<std::uint8_t> out(static_cast<std::size_t>(dbw) * dbh * blockBytes);
    for (std::uint32_t by = 0; by < dbh; ++by)
        for (std::uint32_t bx = 0; bx < dbw; ++bx) {
            float px[16][4] = {};
            const std::uint32_t vw = std::min<std::uint32_t>(4, dw - bx * 4), vh = std::min<std::uint32_t>(4, dh - by * 4);
            for (std::uint32_t y = 0; y < vh; ++y)
                for (std::uint32_t x = 0; x < vw; ++x)
                    std::memcpy(px[y * 4 + x], &f[(static_cast<std::size_t>(by * 4 + y) * dw + bx * 4 + x) * 4], 16);
            for (std::uint32_t y = 0; y < vh; ++y)
                for (std::uint32_t x = vw; x < 4; ++x) std::memcpy(px[y * 4 + x], px[y * 4 + pat[x]], 16);
            for (std::uint32_t y = vh; y < 4; ++y)
                for (std::uint32_t x = 0; x < 4; ++x) std::memcpy(px[y * 4 + x], px[pat[y] * 4 + x], 16);
            std::uint8_t* blk = out.data() + (static_cast<std::size_t>(by) * dbw + bx) * blockBytes;
            if (bc == 1) encodeDXT1(blk, px);
            else if (bc == 2) encodeDXT3(blk, px);
            else encodeDXT5(blk, px);
        }
    return out;
}

} // namespace oac::kgl
