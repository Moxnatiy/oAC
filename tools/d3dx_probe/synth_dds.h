#pragma once

// A synthetic DDS shared by d3dx_probe (in the bottle) and tex_cmp (ours):
// `w` × `h` blocks of DXT1 (kind 1), DXT3 (3) or DXT5 (5), one level,
// random bytes from a fixed seed — test data made by us (rule 5).

#include <cstdint>
#include <cstring>
#include <vector>

inline std::vector<std::uint8_t> makeSyntheticDds(int kind, std::uint32_t w, std::uint32_t h, std::uint32_t seed) {
    const std::uint32_t blockBytes = kind == 1 ? 8 : 16;
    const std::uint32_t blocks = ((w + 3) / 4) * ((h + 3) / 4);
    std::vector<std::uint8_t> d(128 + static_cast<std::size_t>(blocks) * blockBytes, 0);
    auto put = [&](std::size_t off, std::uint32_t v) { std::memcpy(&d[off], &v, 4); };
    std::memcpy(&d[0], "DDS ", 4);
    put(4, 124);
    put(8, 0x1 | 0x2 | 0x4 | 0x1000 | 0x80000); // CAPS HEIGHT WIDTH PIXELFORMAT LINEARSIZE
    put(12, h);
    put(16, w);
    put(20, blocks * blockBytes);
    put(28, 1);
    put(76, 32);
    put(80, 0x4); // DDPF_FOURCC
    std::memcpy(&d[84], kind == 1 ? "DXT1" : kind == 3 ? "DXT3" : "DXT5", 4);
    put(108, 0x1000); // DDSCAPS_TEXTURE
    std::uint32_t s = seed;
    for (std::size_t i = 128; i < d.size(); ++i) {
        s = s * 1664525u + 1013904223u;
        d[i] = static_cast<std::uint8_t>(s >> 24);
    }
    // seed ≥ 1000: structured — every block one of the first four, in runs
    // (flat areas as real textures have).
    if (seed >= 1000) {
        for (std::uint32_t b = 4; b < blocks; ++b) {
            s = s * 1664525u + 1013904223u;
            const std::uint32_t pick = ((b / 7) + (s >> 30)) % 4;
            std::memcpy(&d[128 + static_cast<std::size_t>(b) * blockBytes], &d[128 + static_cast<std::size_t>(pick) * blockBytes], blockBytes);
        }
    }
    return d;
}
