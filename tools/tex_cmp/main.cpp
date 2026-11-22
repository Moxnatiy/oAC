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
                    const std::int32_t k = kind;
                    out.write(reinterpret_cast<const char*>(&k), 4);
                    out.write(reinterpret_cast<const char*>(px), sizeof px);
                }
        }
        prev = oac::kgl::triangleDownsampleBC(kind == 1 ? 1 : kind == 3 ? 2 : 3, prev, w, h, nw, nh);
        w = nw;
        h = nh;
        std::printf(", %u: %s", static_cast<unsigned>(l), fnv(prev) == theirs[l] ? "same" : "DIFFERS");
    }
    std::printf("\n");
    return 0;
}

int main(int argc, char** argv) {
    if (argc >= 6 && std::strcmp(argv[1], "--synth") == 0)
        return synthCmp(std::atoi(argv[2]), static_cast<std::uint32_t>(std::atoi(argv[3])), static_cast<std::uint32_t>(std::atoi(argv[4])),
                        argv[5], argc >= 8 ? static_cast<std::size_t>(std::atoi(argv[6])) : 0, argc >= 8 ? argv[7] : nullptr);
    if (argc >= 4 && std::strcmp(argv[1], "--bc-gen") == 0) return bcGen(std::atoi(argv[2]), argv[3]);
    if (argc >= 4 && std::strcmp(argv[1], "--bc-cmp") == 0) return bcCmp(argv[2], argv[3]);
    if (argc < 3) {
        std::fprintf(stderr, "usage: tex_cmp <file.kn5> <d3dx_probe.log> | --bc-gen <n> <cases> | --bc-cmp <cases> <results>\n");
        return 2;
    }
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
        const auto img = oac::kgl::decodeImage(bytes.data() + t.dataOffset, static_cast<std::size_t>(t.size), &error);
        if (!img) {
            std::printf("%s: ours cannot decode (%s); theirs fmt %d, %u levels\n", t.name.c_str(), error.c_str(), it->second.format,
                        it->second.mips);
            continue;
        }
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
