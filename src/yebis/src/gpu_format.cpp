#include "yebis/gpu_format.h"

namespace oac::yebis {

d3d::Format typelessFormat(d3d::Format f) {
    switch (f) {
    case 1: case 2: case 3: case 4: return 1;              // R32G32B32A32
    case 5: case 6: case 7: case 8: return 5;              // R32G32B32
    case 9: case 10: case 11: case 12: case 13: case 14: return 9; // R16G16B16A16
    case 15: case 16: case 17: case 18: return 15;         // R32G32
    case 19: case 20: case 21: case 22: return 19;         // R32G8X24
    case 23: case 24: case 25: return 23;                  // R10G10B10A2 (not R11G11B10)
    case 27: case 28: case 29: case 30: case 31: case 32: return 27; // R8G8B8A8
    case 33: case 34: case 35: case 36: case 37: case 38: return 33; // R16G16
    case 39: case 40: case 41: case 42: case 43: return 39;          // R32 (with D32_FLOAT)
    case 44: case 45: case 46: case 47: return 44;                   // R24G8
    case 48: case 49: case 50: case 51: case 52: return 48;          // R8G8
    case 53: case 54: case 55: case 56: case 57: case 58: case 59: return 53; // R16 (with D16_UNORM)
    case 60: case 61: case 62: case 63: case 64: case 65: return 60;          // R8, A8_UNORM
    default: return f;
    }
}

bool isTypelessFormat(d3d::Format f) {
    if (f <= 16 && ((0x8202u >> (f & 0x1f)) & 1u)) return true;
    const std::uint32_t d = f - 19u;
    return d <= 0x3f && ((0x9248020422104111ull >> (d & 0x3f)) & 1ull);
}

std::uint32_t pixelFormatSize(d3d::Format f) {
    switch (f) {
    case 1: case 2: case 3: case 4: return 16;
    case 5: case 6: case 7: case 8: return 12;
    case 9: case 10: case 11: case 12: case 13: case 14:
    case 15: case 16: case 17: case 18:
    case 19: case 20: case 21: case 22: return 8;
    case 23: case 24: case 25: case 26:
    case 27: case 28: case 29: case 30: case 31: case 32:
    case 33: case 34: case 35: case 36: case 37: case 38:
    case 39: case 40: case 41: case 42: case 43:
    case 44: case 45: case 46: case 47:
    case 67: // R9G9B9E5_SHAREDEXP
    case 87: case 88: case 91: case 93: // B8G8R8A8/X8 UNORM, their sRGB
        return 4;
    case 48: case 49: case 50: case 51: case 52:
    case 53: case 54: case 55: case 56: case 57: case 58: case 59:
    case 85: case 86: // B5G6R5, B5G5R5A1
        return 16 >> 3;
    case 60: case 61: case 62: case 63: case 64: case 65: return 1;
    default: return 0;
    }
}

bool isSrgbFormat(d3d::Format f) {
    return f == 29 || (f - 72u < 0x1c && ((0x8280049u >> ((f - 72u) & 0x1f)) & 1u));
}

std::uint32_t numMultisamples(std::uint32_t multisampleType) { return multisampleType ? multisampleType : 1; }

} // namespace oac::yebis
