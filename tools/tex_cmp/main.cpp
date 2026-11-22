// tex_cmp: kgl's texture decoding (kgl/image.h) against the original's,
// measured in the bottle by d3dx_probe.exe (d3dx11_43.dll's own result, as
// KGLTexture(data, size) loads it). For every active texture of a kn5:
// the format both make and, level by level, the FNV-1a 64 hash of the
// tightly packed rows — which levels agree, which the original has and
// ours does not.
//
//   tex_cmp <file.kn5> <d3dx_probe.log>

#include "kgl/image.h"
#include "model/kn5.h"

#include <cstdint>
#include <cstdio>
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

int main(int argc, char** argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: tex_cmp <file.kn5> <d3dx_probe.log>\n");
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
        // Experiment: the first missing level of an RGBA8 texture from the
        // last stored one by 2×2 averages, three roundings.
        if (img->format == SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM && !img->cube && same == img->levels.size() &&
            same < it->second.hashes.size()) {
            const std::uint32_t lw = std::max(1u, img->width >> (same - 1)), lh = std::max(1u, img->height >> (same - 1));
            const std::uint32_t nw = std::max(1u, lw / 2), nh = std::max(1u, lh / 2);
            const auto& src = img->levels[same - 1];
            for (int mode = 0; mode < 3; ++mode) {
                std::vector<std::uint8_t> dst(static_cast<std::size_t>(nw) * nh * 4);
                for (std::uint32_t y = 0; y < nh; ++y)
                    for (std::uint32_t x = 0; x < nw; ++x)
                        for (int c = 0; c < 4; ++c) {
                            const std::uint32_t x0 = std::min(lw - 1, x * 2), x1 = std::min(lw - 1, x * 2 + 1);
                            const std::uint32_t y0 = std::min(lh - 1, y * 2), y1 = std::min(lh - 1, y * 2 + 1);
                            const unsigned s = src[(y0 * lw + x0) * 4 + c] + src[(y0 * lw + x1) * 4 + c] + src[(y1 * lw + x0) * 4 + c] +
                                               src[(y1 * lw + x1) * 4 + c];
                            unsigned v = 0;
                            if (mode == 0) v = (s + 2) / 4;
                            else if (mode == 1) v = s / 4;
                            else v = static_cast<unsigned>((static_cast<float>(s) / 4.0f / 255.0f) * 255.0f + 0.5f);
                            dst[(y * nw + x) * 4 + c] = static_cast<std::uint8_t>(v);
                        }
                if (fnv(dst) == it->second.hashes[same]) std::printf("%s: level %u = 2x2 average, rounding mode %d\n", t.name.c_str(), same, mode);
            }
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
