#include "yebis/post_effect_image.h"

#include <cstdio>

namespace oac::yebis {

namespace {

// The pointer fields (8 bytes each): the constructor's (0x1403bb820) and
// those Initialize and the setters store objects in.
constexpr std::size_t kPointers[] = {
    0x10,  0x18,  0x20,  0x28,  0x30,  0x38,  0x40,  0x48,  0x50,  0x58,  0x68,  0x88,  0xa0,  0xa8,
    0xb0,  0xc0,  0xe8,  0x100, 0x108, 0x110, 0x118, 0x120, 0x140, 0x148, 0x150, 0x158, 0x160, 0x168,
    0x170, 0x178, 0x180, 0x188, 0x190, 0x1a0, 0x1b0, 0x1b8, 0x1c8, 0x1d0, 0x3e0, 0x3f0, 0x400, 0x440,
    0x448, 0xbd0,
};

} // namespace

bool PostEffectImage::isPointer(std::size_t off) {
    for (std::size_t p : kPointers)
        if (off >= p && off < p + 8) return true;
    return false;
}

std::vector<std::string> PostEffectImage::diff(const std::vector<std::uint8_t>& other) const {
    std::vector<std::string> out;
    for (std::size_t off = 0; off + 4 <= kSize && off + 4 <= other.size(); off += 4) {
        if (isPointer(off)) continue;
        std::uint32_t a, b;
        std::memcpy(&a, bytes().data() + off, 4);
        std::memcpy(&b, other.data() + off, 4);
        if (a != b) {
            char line[64];
            std::snprintf(line, sizeof line, "%03zx: %08x -> %08x", off, a, b);
            out.emplace_back(line);
        }
    }
    return out;
}

} // namespace oac::yebis
