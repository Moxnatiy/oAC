// tex_cmp: kgl's texture decoding (kgl/image.h) against the original's,
// measured in the bottle by d3dx_probe.exe (d3dx11_43.dll's own result, as
// KGLTexture(data, size) loads it). For every active texture of a kn5:
// the format both make and, level by level, the FNV-1a 64 hash of the
// tightly packed rows — which levels agree, which the original has and
// ours does not.
//
//   tex_cmp <file.kn5> <d3dx_probe.log>

#include "kgl/d3dx_mips.h"
#include "kgl/image.h"
#include "model/kn5.h"

#include "../d3dx_probe/synth_dds.h"

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace {

struct Theirs {
    int format = 0;
    unsigned mips = 0;
    std::vector<std::uint64_t> hashes;
};

std::uint64_t fnv(const std::vector<std::uint8_t>& v) {
    std::uint64_t h = 1469598103934665603ull;
    for (std::uint8_t c : v) {
        h ^= c;
        h *= 1099511628211ull;
    }
    return h;
}

// The DXGI format ours corresponds to.
int dxgiOf(SDL_GPUTextureFormat f) {
    switch (f) {
    case SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM: return 28;
    case SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM: return 87;
    case SDL_GPU_TEXTUREFORMAT_BC1_RGBA_UNORM: return 71;
    case SDL_GPU_TEXTUREFORMAT_BC2_RGBA_UNORM: return 74;
    case SDL_GPU_TEXTUREFORMAT_BC3_RGBA_UNORM: return 77;
    case SDL_GPU_TEXTUREFORMAT_BC4_R_UNORM: return 80;
    case SDL_GPU_TEXTUREFORMAT_BC5_RG_UNORM: return 83;
    case SDL_GPU_TEXTUREFORMAT_R32G32B32A32_FLOAT: return 2;
    case SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT: return 10;
    case SDL_GPU_TEXTUREFORMAT_R8_UNORM: return 61;
    case SDL_GPU_TEXTUREFORMAT_A8_UNORM: return 65;
    default: return -1;
    }
}

} // namespace

// Synthetic blocks for the encoder oracle (d3dx_probe.exe bc): per kind
// (1, 3, 5) `n` blocks — random colours, few-colour blocks, and alphas
// drawn from {0, 1, random} — from a fixed seed.
static int bcGen(int n, const char* path) {
    std::ofstream out(path, std::ios::binary);
    std::uint32_t s = 12345;
    auto rnd = [&]() {
        s = s * 1664525u + 1013904223u;
        return static_cast<float>(s >> 8) / 16777216.0f;
    };
    for (std::int32_t kind : {1, 3, 5}) {
        for (int b = 0; b < n; ++b) {
            float px[64];
            const int style = b % 8;
            float base[4][4];
            for (auto& c : base)
                for (float& v : c) v = rnd();
            // A value on the 5-, 6- or 8-bit lattice, as decoded BC is.
            auto lattice = [&](int bits) {
                const int m = (1 << bits) - 1;
                return static_cast<float>(static_cast<int>(rnd() * static_cast<float>(m + 1)) % (m + 1)) / static_cast<float>(m);
            };
            float lat[4][4];
            for (auto& c : lat) {
                c[0] = lattice(5);
                c[1] = lattice(6);
                c[2] = lattice(5);
                c[3] = lattice(8);
            }
            for (int i = 0; i < 16; ++i) {
                const float r = rnd();
                for (int c = 0; c < 4; ++c) {
                    float v;
                    switch (style) {
                    case 0: v = rnd(); break;
                    case 4: v = lat[0][c]; break;                                   // uniform
                    case 5: v = lat[i % 2][c]; break;                               // two colours
                    case 6: v = (lat[0][c] + lat[1][c] + lat[2][c] + lat[3][c]) * 0.25f + (i % 3) * 0.01f; break; // averages
                    case 7: v = i == 5 ? lat[1][c] : lat[0][c]; break;              // one pixel apart
                    default: v = base[i % (style + 1)][c];
                    }
                    px[i * 4 + c] = v;
                }
                if (style == 1) px[i * 4 + 3] = r < 0.3f ? 0.0f : r < 0.6f ? 1.0f : rnd();
                else if (style == 2 || style == 7) px[i * 4 + 3] = 1.0f;
                else if (style == 3 || style == 0) px[i * 4 + 3] = rnd();
            }
            out.write(reinterpret_cast<const char*>(&kind), 4);
            out.write(reinterpret_cast<const char*>(px), sizeof px);
        }
    }
    return 0;
}

static int bcCmp(const char* casesPath, const char* resultsPath) {
    std::ifstream in(casesPath, std::ios::binary), res(resultsPath, std::ios::binary);
    std::int32_t kind;
    float px[16][4];
    int total[6] = {}, bad[6] = {};
    while (in.read(reinterpret_cast<char*>(&kind), 4) && in.read(reinterpret_cast<char*>(px), sizeof px)) {
        std::uint8_t theirs[16], ours[16] = {};
        if (!res.read(reinterpret_cast<char*>(theirs), 16)) break;
        if (kind == 1) oac::kgl::encodeDXT1(ours, px);
        else if (kind == 3) oac::kgl::encodeDXT3(ours, px);
        else oac::kgl::encodeDXT5(ours, px);
        const int n = kind == 1 ? 8 : 16;
        ++total[kind];
        if (std::memcmp(ours, theirs, static_cast<std::size_t>(n)) != 0) {
            if (bad[kind]++ < 4) {
                std::printf("DXT%d block %d differs:\n  ours  ", kind, total[kind] - 1);
                for (int k = 0; k < n; ++k) std::printf("%02x", ours[k]);
                std::printf("\n  theirs");
                for (int k = 0; k < n; ++k) std::printf("%02x", theirs[k]);
                std::printf("\n");
            }
        }
    }
    for (int k : {1, 3, 5}) std::printf("DXT%d: %d of %d blocks differ\n", k, bad[k], total[k]);
    return 0;
}

// The synthetic DDS d3dx_probe.exe synth made (same kind, size, seed): its
// generated levels against the original's hashes in that log.
static int synthCmp(int kind, std::uint32_t n, std::uint32_t seed, const char* logPath, std::size_t dumpLevel = 0,
                    const char* dumpPath = nullptr) {
    const std::vector<std::uint8_t> dds = makeSyntheticDds(kind, n, n, seed);
    const auto img = oac::kgl::decodeImage(dds.data(), dds.size());
    std::vector<std::uint64_t> theirs;
    std::ifstream log(logPath);
    std::string line;
    while (std::getline(log, line))
        if (line.find(" hash ") != std::string::npos) {
            unsigned long long h = 0;
            std::sscanf(line.c_str() + line.find(" hash ") + 6, "%llx", &h);
            theirs.push_back(h);
        }
    if (!img || theirs.empty()) return 1;
    std::vector<std::uint8_t> prev = img->levels[0];
    std::uint32_t w = n, h = n;
    std::printf("synth DXT%d %ux%u: level 0 %s", kind, n, n, fnv(prev) == theirs[0] ? "same" : "DIFFERS");
    for (std::size_t l = 1; l < theirs.size(); ++l) {
        const std::uint32_t nw = std::max(1u, w / 2), nh = std::max(1u, h / 2);
        if (dumpLevel == l && dumpPath != nullptr) {
            // The filtered blocks of this level as encoder-oracle cases.
            std::vector<float> img(static_cast<std::size_t>(w) * h * 4);
            const std::uint32_t bw = (w + 3) / 4, bh = (h + 3) / 4, bb = kind == 1 ? 8 : 16;
            for (std::uint32_t by = 0; by < bh; ++by)
                for (std::uint32_t bx = 0; bx < bw; ++bx) {
                    float px[16][4];
                    const std::uint8_t* blk = prev.data() + (static_cast<std::size_t>(by) * bw + bx) * bb;
                    if (kind == 1) oac::kgl::decodeDXT1(px, blk);
                    else if (kind == 3) oac::kgl::decodeDXT3(px, blk);
                    else oac::kgl::decodeDXT5(px, blk);
                    for (std::uint32_t y = 0; y < 4; ++y)
                        for (std::uint32_t x = 0; x < 4; ++x)
                            if (bx * 4 + x < w && by * 4 + y < h)
                                std::memcpy(&img[((by * 4 + y) * static_cast<std::size_t>(w) + bx * 4 + x) * 4], px[y * 4 + x], 16);
                }
            const std::vector<float> f = oac::kgl::triangleFilterRGBA(img, w, h, nw, nh);
            std::ofstream out(dumpPath, std::ios::binary);
            for (std::uint32_t by = 0; by < (nh + 3) / 4; ++by)
                for (std::uint32_t bx = 0; bx < (nw + 3) / 4; ++bx) {
                    float px[16][4] = {};
                    for (std::uint32_t y = 0; y < 4; ++y)
                        for (std::uint32_t x = 0; x < 4; ++x)
                            if (bx * 4 + x < nw && by * 4 + y < nh)
                                std::memcpy(px[y * 4 + x], &f[((by * 4 + y) * static_cast<std::size_t>(nw) + bx * 4 + x) * 4], 16);
                    // The edge filled as triangleDownsampleBC fills it.
                    static const std::uint32_t pat[4] = {0, 0, 0, 1};
                    const std::uint32_t vw = std::min<std::uint32_t>(4, nw - bx * 4), vh = std::min<std::uint32_t>(4, nh - by * 4);
                    for (std::uint32_t y = 0; y < vh; ++y)
                        for (std::uint32_t x = vw; x < 4; ++x) std::memcpy(px[y * 4 + x], px[y * 4 + pat[x]], 16);
                    for (std::uint32_t y = vh; y < 4; ++y)
                        for (std::uint32_t x = 0; x < 4; ++x) std::memcpy(px[y * 4 + x], px[pat[y] * 4 + x], 16);
                    const std::int32_t k = kind;
                    out.write(reinterpret_cast<const char*>(&k), 4);
                    out.write(reinterpret_cast<const char*>(px), sizeof px);
                }
        }
        const std::vector<std::uint8_t> prevAbove = prev;
        prev = oac::kgl::triangleDownsampleBC(kind == 1 ? 1 : kind == 3 ? 2 : 3, prev, w, h, nw, nh);
        w = nw;
        h = nh;
        std::printf(", %u: %s", static_cast<unsigned>(l), fnv(prev) == theirs[l] ? "same" : "DIFFERS");
        if (fnv(prev) != theirs[l] && l >= 2) {
            // Experiment: the level from the level two above (one filter
            // over both halvings), encoded the same way.
            std::vector<std::uint8_t> twoUp = img->levels[0];
            std::uint32_t tw = n, th = n;
            for (std::size_t k = 1; k + 1 < l; ++k) {
                twoUp = oac::kgl::triangleDownsampleBC(kind == 1 ? 1 : kind == 3 ? 2 : 3, twoUp, tw, th, std::max(1u, tw / 2),
                                                        std::max(1u, th / 2));
                tw = std::max(1u, tw / 2);
                th = std::max(1u, th / 2);
            }
            const auto alt = oac::kgl::triangleDownsampleBC(kind == 1 ? 1 : kind == 3 ? 2 : 3, twoUp, tw, th, w, h);
            std::printf(" [from two up: %s", fnv(alt) == theirs[l] ? "same" : "differs");
            {
                // Block-aligned sizes: the level above decoded whole (its
                // padding pixels too) and filtered between sizes rounded up
                // to 4.
                const std::uint32_t pw = std::max(1u, w * 2), ph = std::max(1u, h * 2); // the level above
                const std::uint32_t apw = (pw + 3) / 4 * 4, aph = (ph + 3) / 4 * 4, aw4 = (w + 3) / 4 * 4, ah4 = (h + 3) / 4 * 4;
                const auto& above = prevAbove;
                std::vector<float> fimg(static_cast<std::size_t>(apw) * aph * 4);
                const std::uint32_t bbytes = kind == 1 ? 8 : 16;
                for (std::uint32_t by = 0; by < aph / 4; ++by)
                    for (std::uint32_t bx = 0; bx < apw / 4; ++bx) {
                        float px[16][4];
                        const std::uint8_t* blk = above.data() + (static_cast<std::size_t>(by) * (apw / 4) + bx) * bbytes;
                        if (kind == 1) oac::kgl::decodeDXT1(px, blk);
                        else if (kind == 3) oac::kgl::decodeDXT3(px, blk);
                        else oac::kgl::decodeDXT5(px, blk);
                        for (std::uint32_t y = 0; y < 4; ++y)
                            for (std::uint32_t x = 0; x < 4; ++x)
                                std::memcpy(&fimg[((by * 4 + y) * static_cast<std::size_t>(apw) + bx * 4 + x) * 4], px[y * 4 + x], 16);
                    }
                const auto f = oac::kgl::triangleFilterRGBA(fimg, apw, aph, aw4, ah4);
                std::vector<std::uint8_t> enc;
                for (std::uint32_t by = 0; by < ah4 / 4; ++by)
                    for (std::uint32_t bx = 0; bx < aw4 / 4; ++bx) {
                        float px[16][4];
                        for (std::uint32_t y = 0; y < 4; ++y)
                            for (std::uint32_t x = 0; x < 4; ++x)
                                std::memcpy(px[y * 4 + x], &f[((by * 4 + y) * static_cast<std::size_t>(aw4) + bx * 4 + x) * 4], 16);
                        std::uint8_t blk[16] = {};
                        if (kind == 1) oac::kgl::encodeDXT1(blk, px);
                        else if (kind == 3) oac::kgl::encodeDXT3(blk, px);
                        else oac::kgl::encodeDXT5(blk, px);
                        enc.insert(enc.end(), blk, blk + bbytes);
                    }
                std::printf("; aligned: %s", fnv(enc) == theirs[l] ? "same" : "differs");
            }
            if (w <= 4 && h <= 4) {
                // Edge-fill variants of the single block: column and row
                // source tables.
                const std::uint32_t pw = std::max(1u, w * 2), ph = std::max(1u, h * 2);
                std::vector<float> img2(static_cast<std::size_t>(pw) * ph * 4);
                const std::uint32_t bb2 = kind == 1 ? 8 : 16;
                for (std::uint32_t by = 0; by < (ph + 3) / 4; ++by)
                    for (std::uint32_t bx = 0; bx < (pw + 3) / 4; ++bx) {
                        float px[16][4];
                        const std::uint8_t* blk = prevAbove.data() + (static_cast<std::size_t>(by) * ((pw + 3) / 4) + bx) * bb2;
                        if (kind == 1) oac::kgl::decodeDXT1(px, blk);
                        else if (kind == 3) oac::kgl::decodeDXT3(px, blk);
                        else oac::kgl::decodeDXT5(px, blk);
                        for (std::uint32_t y = 0; y < 4; ++y)
                            for (std::uint32_t x = 0; x < 4; ++x)
                                if (bx * 4 + x < pw && by * 4 + y < ph)
                                    std::memcpy(&img2[((by * 4 + y) * static_cast<std::size_t>(pw) + bx * 4 + x) * 4], px[y * 4 + x], 16);
                    }
                const auto f = oac::kgl::triangleFilterRGBA(img2, pw, ph, w, h);
                const std::uint32_t tables[4][4] = {{0, 0, 0, 1}, {0, 1, 0, 1}, {0, 0, 1, 1}, {0, 1, 1, 1}};
                for (int tc = 0; tc < 4; ++tc)
                    for (int tr = 0; tr < 4; ++tr) {
                        float px[16][4];
                        for (std::uint32_t y = 0; y < 4; ++y)
                            for (std::uint32_t x = 0; x < 4; ++x) {
                                std::uint32_t sx = x, sy = y;
                                while (sx >= w) sx = tables[tc][sx];
                                while (sy >= h) sy = tables[tr][sy];
                                std::memcpy(px[y * 4 + x], &f[(sy * w + sx) * 4], 16);
                            }
                        std::uint8_t blk[16] = {};
                        if (kind == 1) oac::kgl::encodeDXT1(blk, px);
                        else if (kind == 3) oac::kgl::encodeDXT3(blk, px);
                        else oac::kgl::encodeDXT5(blk, px);
                        std::vector<std::uint8_t> v(blk, blk + bb2);
                        if (fnv(v) == theirs[l]) std::printf("; fill tables %d/%d match", tc, tr);
                    }
            }
            // The level above as floats before its encoding: decoded two up,
            // filtered twice, encoded once.
            std::vector<float> fimg(static_cast<std::size_t>(tw) * th * 4);
            const std::uint32_t bw = (tw + 3) / 4, bbytes = kind == 1 ? 8 : 16;
            for (std::uint32_t by = 0; by < (th + 3) / 4; ++by)
                for (std::uint32_t bx = 0; bx < bw; ++bx) {
                    float px[16][4];
                    const std::uint8_t* blk = twoUp.data() + (static_cast<std::size_t>(by) * bw + bx) * bbytes;
                    if (kind == 1) oac::kgl::decodeDXT1(px, blk);
                    else if (kind == 3) oac::kgl::decodeDXT3(px, blk);
                    else oac::kgl::decodeDXT5(px, blk);
                    for (std::uint32_t y = 0; y < 4; ++y)
                        for (std::uint32_t x = 0; x < 4; ++x)
                            if (bx * 4 + x < tw && by * 4 + y < th)
                                std::memcpy(&fimg[((by * 4 + y) * static_cast<std::size_t>(tw) + bx * 4 + x) * 4], px[y * 4 + x], 16);
                }
            const auto f1 = oac::kgl::triangleFilterRGBA(fimg, tw, th, std::max(1u, tw / 2), std::max(1u, th / 2));
            const auto f2 = oac::kgl::triangleFilterRGBA(f1, std::max(1u, tw / 2), std::max(1u, th / 2), w, h);
            float px[16][4] = {};
            static const std::uint32_t pat[4] = {0, 0, 0, 1};
            for (std::uint32_t y = 0; y < 4; ++y)
                for (std::uint32_t x = 0; x < 4; ++x) std::memcpy(px[y * 4 + x], &f2[(pat[y] % h * w + pat[x] % w) * 4], 16);
            for (std::uint32_t y = 0; y < h && y < 4; ++y)
                for (std::uint32_t x = 0; x < w && x < 4; ++x) std::memcpy(px[y * 4 + x], &f2[(y * w + x) * 4], 16);
            std::vector<std::uint8_t> blk(bbytes);
            if (kind == 1) oac::kgl::encodeDXT1(blk.data(), px);
            else if (kind == 3) oac::kgl::encodeDXT3(blk.data(), px);
            else oac::kgl::encodeDXT5(blk.data(), px);
            std::printf("; from unencoded floats: %s]", w <= 4 && h <= 4 && fnv(blk) == theirs[l] ? "same" : "differs");
        }
        if (fnv(prev) != theirs[l]) {
            std::printf(" (ours");
            for (std::size_t k = 0; k < 16 && k < prev.size(); ++k) std::printf(" %02x", prev[k]);
            std::printf(")");
        }
    }
    std::printf("\n");
    return 0;
}

// The blocks a BC level is encoded from: the level above decoded, filtered
// to w × h and filled at the edges, as triangleDownsampleBC does.
static std::vector<std::array<float, 64>> filteredBlocks(int kind, const std::vector<std::uint8_t>& above, std::uint32_t aw,
                                                         std::uint32_t ah, std::uint32_t w, std::uint32_t h) {
    std::vector<float> img(static_cast<std::size_t>(aw) * ah * 4);
    const std::uint32_t bb = kind == 1 ? 8 : 16, abw = (aw + 3) / 4;
    for (std::uint32_t by = 0; by < (ah + 3) / 4; ++by)
        for (std::uint32_t bx = 0; bx < abw; ++bx) {
            float px[16][4];
            const std::uint8_t* blk = above.data() + (static_cast<std::size_t>(by) * abw + bx) * bb;
            if (kind == 1) oac::kgl::decodeDXT1(px, blk);
            else if (kind == 3) oac::kgl::decodeDXT3(px, blk);
            else oac::kgl::decodeDXT5(px, blk);
            for (std::uint32_t y = 0; y < 4; ++y)
                for (std::uint32_t x = 0; x < 4; ++x)
                    if (bx * 4 + x < aw && by * 4 + y < ah)
                        std::memcpy(&img[((by * 4 + y) * static_cast<std::size_t>(aw) + bx * 4 + x) * 4], px[y * 4 + x], 16);
        }
    const std::vector<float> f = oac::kgl::triangleFilterRGBA(img, aw, ah, w, h);
    std::vector<std::array<float, 64>> out;
    static const std::uint32_t pat[4] = {0, 0, 0, 1};
    for (std::uint32_t by = 0; by < (h + 3) / 4; ++by)
        for (std::uint32_t bx = 0; bx < (w + 3) / 4; ++bx) {
            float px[16][4] = {};
            const std::uint32_t vw = std::min<std::uint32_t>(4, w - bx * 4), vh = std::min<std::uint32_t>(4, h - by * 4);
            for (std::uint32_t y = 0; y < vh; ++y)
                for (std::uint32_t x = 0; x < vw; ++x)
                    std::memcpy(px[y * 4 + x], &f[((by * 4 + y) * static_cast<std::size_t>(w) + bx * 4 + x) * 4], 16);
            for (std::uint32_t y = 0; y < vh; ++y)
                for (std::uint32_t x = vw; x < 4; ++x) std::memcpy(px[y * 4 + x], px[y * 4 + pat[x]], 16);
            for (std::uint32_t y = vh; y < 4; ++y)
                for (std::uint32_t x = 0; x < 4; ++x) std::memcpy(px[y * 4 + x], px[pat[y] * 4 + x], 16);
            std::array<float, 64> a;
            std::memcpy(a.data(), px, sizeof px);
            out.push_back(a);
        }
    return out;
}

// `--kn5-blocks <kn5> <texture> <level> emit|cmp`: emit writes the blocks of
// that generated level (from our level above) to stdout as encoder-oracle
// cases; cmp reads the oracle's blocks from stdin and compares them with
// ours — a pipe, nothing on disk.
static int kn5Blocks(const char* kn5, const std::string& name, std::size_t level, bool emit) {
    std::ifstream in(kn5, std::ios::binary);
    const std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    const oac::model::Kn5Result parsed = oac::model::parseKn5(bytes);
    if (!parsed.file) return 1;
    for (const auto& t : parsed.file->textures) {
        if (t.active == 0 || t.name != name) continue;
        const auto img = oac::kgl::decodeImage(bytes.data() + t.dataOffset, static_cast<std::size_t>(t.size));
        if (!img || level == 0) return 1;
        int kind = img->format == SDL_GPU_TEXTUREFORMAT_BC1_RGBA_UNORM ? 1 : img->format == SDL_GPU_TEXTUREFORMAT_BC2_RGBA_UNORM ? 3 : 5;
        std::vector<std::uint8_t> above = img->levels[std::min(level - 1, img->levels.size() - 1)];
        std::uint32_t aw = std::max(1u, img->width >> std::min(level - 1, img->levels.size() - 1));
        std::uint32_t ah = std::max(1u, img->height >> std::min(level - 1, img->levels.size() - 1));
        for (std::size_t l = img->levels.size(); l < level; ++l) {
            above = oac::kgl::triangleDownsampleBC(kind == 1 ? 1 : kind == 3 ? 2 : 3, above, aw, ah, std::max(1u, aw / 2), std::max(1u, ah / 2));
            aw = std::max(1u, aw / 2);
            ah = std::max(1u, ah / 2);
        }
        const auto blocks = filteredBlocks(kind, above, aw, ah, std::max(1u, aw / 2), std::max(1u, ah / 2));
        if (emit) {
            for (const auto& b : blocks) {
                std::fwrite(&kind, 4, 1, stdout);
                std::fwrite(b.data(), 256, 1, stdout);
            }
            return 0;
        }
        int bad = 0;
        for (std::size_t i = 0; i < blocks.size(); ++i) {
            std::uint8_t theirs[16], ours[16] = {};
            if (std::fread(theirs, 16, 1, stdin) != 1) break;
            float px[16][4];
            std::memcpy(px, blocks[i].data(), 256);
            if (kind == 1) oac::kgl::encodeDXT1(ours, px);
            else if (kind == 3) oac::kgl::encodeDXT3(ours, px);
            else oac::kgl::encodeDXT5(ours, px);
            if (std::memcmp(ours, theirs, kind == 1 ? 8 : 16) != 0 && bad++ < 2) {
                std::printf("block %zu\n  ours  ", i);
                for (int k = 0; k < (kind == 1 ? 8 : 16); ++k) std::printf("%02x", ours[k]);
                std::printf("\n  theirs");
                for (int k = 0; k < (kind == 1 ? 8 : 16); ++k) std::printf("%02x", theirs[k]);
                std::printf("\n  input (hex floats):");
                for (int k = 0; k < 64; ++k) {
                    std::uint32_t u;
                    std::memcpy(&u, &blocks[i][static_cast<std::size_t>(k)], 4);
                    std::printf("%s%08x", k % 4 == 0 ? "  " : " ", u);
                }
                std::printf("\n");
            }
        }
        std::printf("%s level %zu: %d of %zu blocks encode differently from the oracle on the same input\n", name.c_str(), level, bad,
                    blocks.size());
        return 0;
    }
    return 1;
}

int main(int argc, char** argv) {
    if (argc >= 6 && std::strcmp(argv[1], "--kn5-blocks") == 0)
        return kn5Blocks(argv[2], argv[3], static_cast<std::size_t>(std::atoi(argv[4])), std::strcmp(argv[5], "emit") == 0);
    if (argc >= 6 && std::strcmp(argv[1], "--synth") == 0)
        return synthCmp(std::atoi(argv[2]), static_cast<std::uint32_t>(std::atoi(argv[3])), static_cast<std::uint32_t>(std::atoi(argv[4])),
                        argv[5], argc >= 8 ? static_cast<std::size_t>(std::atoi(argv[6])) : 0, argc >= 8 ? argv[7] : nullptr);
    if (argc >= 4 && std::strcmp(argv[1], "--bc-gen") == 0) return bcGen(std::atoi(argv[2]), argv[3]);
    if (argc >= 4 && std::strcmp(argv[1], "--bc-cmp") == 0) return bcCmp(argv[2], argv[3]);
    if (argc < 3) {
        std::fprintf(stderr, "usage: tex_cmp <file.kn5> <d3dx_probe.log> | --bc-gen <n> <cases> | --bc-cmp <cases> <results>\n");
        return 2;
    }
    const bool linear = argc >= 4 && std::strcmp(argv[3], "defaults") == 0;
    std::ifstream in(argv[1], std::ios::binary);
    const std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    const oac::model::Kn5Result parsed = oac::model::parseKn5(bytes);
    if (!parsed.file) return 1;
    std::map<std::string, Theirs> theirs;
    std::ifstream log(argv[2]);
    std::string line, current;
    while (std::getline(log, line)) {
        if (line.empty()) continue;
        if (line[0] != ' ') {
            const std::size_t colon = line.find(": info");
            if (colon == std::string::npos) {
                current.clear();
                continue;
            }
            current = line.substr(0, colon);
            Theirs t;
            const std::size_t tex = line.find("texture ");
            std::sscanf(line.c_str() + tex, "texture %*ux%*u fmt %d mips %u", &t.format, &t.mips);
            theirs[current] = t;
        } else if (!current.empty() && line.find(" hash ") != std::string::npos) {
            unsigned long long h = 0;
            std::sscanf(line.c_str() + line.find(" hash ") + 6, "%llx", &h);
            theirs[current].hashes.push_back(h);
        }
    }
    int textures = 0, formatSame = 0, level0Same = 0, allSame = 0;
    for (const auto& t : parsed.file->textures) {
        if (t.active == 0) continue;
        auto it = theirs.find(t.name);
        if (it == theirs.end()) continue;
        ++textures;
        std::string error;
        auto img = oac::kgl::decodeImage(bytes.data() + t.dataOffset, static_cast<std::size_t>(t.size), &error);
        if (!img) {
            std::printf("%s: ours cannot decode (%s); theirs fmt %d, %u levels\n", t.name.c_str(), error.c_str(), it->second.format,
                        it->second.mips);
            continue;
        }
        // The chain as kgl's loader makes it: TRIANGLE for a buffer,
        // LINEAR for the default load info (`defaults`, as from a file).
        oac::kgl::completeMipChain(*img, linear ? oac::kgl::MipFilter::Linear : oac::kgl::MipFilter::Triangle);
        const int ours = dxgiOf(img->format);
        unsigned same = 0;
        const std::size_t n = std::min(img->levels.size(), it->second.hashes.size());
        for (std::size_t l = 0; l < n && !img->cube; ++l) {
            if (fnv(img->levels[l]) == it->second.hashes[l]) ++same;
            else break;
        }
        // The missing levels of an RGBA8 texture through D3DX's triangle
        // filter (kgl/d3dx_mips.h), each from the one before.
        int bc = 0;
        if (img->format == SDL_GPU_TEXTUREFORMAT_BC1_RGBA_UNORM) bc = 1;
        if (img->format == SDL_GPU_TEXTUREFORMAT_BC2_RGBA_UNORM) bc = 2;
        if (img->format == SDL_GPU_TEXTUREFORMAT_BC3_RGBA_UNORM) bc = 3;
        if ((img->format == SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM || bc != 0) && !img->cube && same == img->levels.size() &&
            same < it->second.hashes.size()) {
            std::vector<std::uint8_t> prev = img->levels[same - 1];
            std::uint32_t lw = std::max(1u, img->width >> (same - 1)), lh = std::max(1u, img->height >> (same - 1));
            unsigned generated = 0;
            for (std::size_t l = same; l < it->second.hashes.size(); ++l) {
                const std::uint32_t nw = std::max(1u, lw / 2), nh = std::max(1u, lh / 2);
                prev = bc != 0 ? oac::kgl::triangleDownsampleBC(bc, prev, lw, lh, nw, nh)
                               : oac::kgl::triangleDownsampleRGBA8(prev, lw, lh, nw, nh);
                lw = nw;
                lh = nh;
                if (fnv(prev) != it->second.hashes[l]) {
                    std::printf("%s: level %zu differs; ours first", t.name.c_str(), l);
                    for (std::size_t k = 0; k < 16 && k < prev.size(); ++k) std::printf(" %02x", prev[k]);
                    std::printf("\n");
                    break;
                }
                ++generated;
            }
            std::printf("%s: generated levels identical %u of %zu\n", t.name.c_str(), generated, it->second.hashes.size() - same);
            same += generated;
        }
        if (ours == it->second.format) ++formatSame;
        if (same > 0) ++level0Same;
        if (same == it->second.mips) ++allSame;
        if (ours != it->second.format || same != it->second.mips) {
            std::printf("%s: ours fmt %d, %zu levels; theirs fmt %d, %u levels; first %u levels identical", t.name.c_str(), ours,
                        img->levels.size(), it->second.format, it->second.mips, same);
            if (same == 0 && !img->levels.empty()) {
                std::printf("; ours first");
                for (std::size_t k = 0; k < 16 && k < img->levels[0].size(); ++k) std::printf(" %02x", img->levels[0][k]);
            }
            std::printf("\n");
        }
    }
    std::printf("tex_cmp: %d textures; format the same %d; level 0 identical %d; every level identical %d\n", textures, formatSame,
                level0Same, allSame);
    return 0;
}
