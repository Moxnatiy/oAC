#pragma once

// The mip levels d3dx11_43.dll generates for a texture loaded with
// KGLTexture(data, size)'s load info (MipLevels default, MipFilter 4 =
// D3DX11_FILTER_TRIANGLE; docs/functions/kgl.md "Textures as D3DX makes
// them"): each missing level from the one before through CBlt::BltTriangle2D
// (d3dx11_43 0x180019dd8) with the triangle-filter weights of
// 0x180019a84, the R8G8B8A8_UNORM codec's decode (byte · 1/255,
// 0x180027430) and encode (clamped, · 255, rounded to nearest even,
// 0x18001f990). Only R8G8B8A8_UNORM is done; the BC formats (decode,
// filter, D3DX's BC encoder) are not yet.

#include <cstdint>
#include <vector>

namespace oac::kgl {

// One source pixel's contributions: (destination index, weight).
struct TriangleTap {
    std::uint32_t dst;
    float weight;
};

// 0x180019a84(source size, destination size, wrap): per source pixel its
// taps. `wrap` is 1 unless the filter's MIRROR bit for the axis is set.
std::vector<std::vector<TriangleTap>> triangleFilterTaps(std::uint32_t src, std::uint32_t dst, bool wrap);

// BltTriangle2D for R8G8B8A8_UNORM: `src` (sw × sh, tightly packed) into a
// dw × dh level.
std::vector<std::uint8_t> triangleDownsampleRGBA8(const std::vector<std::uint8_t>& src, std::uint32_t sw, std::uint32_t sh,
                                                  std::uint32_t dw, std::uint32_t dh);

} // namespace oac::kgl
