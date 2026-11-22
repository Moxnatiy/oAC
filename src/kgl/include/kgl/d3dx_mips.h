#pragma once

// The mip levels d3dx11_43.dll generates for a texture loaded with
// KGLTexture(data, size)'s load info (MipLevels default, MipFilter 4 =
// D3DX11_FILTER_TRIANGLE; docs/functions/kgl.md "Textures as D3DX makes
// them"): each missing level from the one before through CBlt::BltTriangle2D
// (d3dx11_43 0x180019dd8) with the triangle-filter weights of 0x180019a84,
// between the format's codec decode and encode: R8G8B8A8_UNORM
// (0x180027430 / 0x18001f990) and BC1/BC2/BC3 (CCodecDXT, D3DX11DecodeDXTn /
// D3DX11EncodeDXTn without dithering).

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

// BltTriangle2D on decoded colours (RGBA floats, sw × sh): the filtered
// dw × dh image, each row clamped to [0, 1] (the UNORM type).
std::vector<float> triangleFilterRGBA(const std::vector<float>& src, std::uint32_t sw, std::uint32_t sh, std::uint32_t dw,
                                      std::uint32_t dh, bool clamp = true);

// R32G32B32A32_FLOAT: the codec copies (0x180026804 / 0x18001d254) and the
// float type is not clamped.
std::vector<std::uint8_t> triangleDownsampleRGBA32F(const std::vector<std::uint8_t>& src, std::uint32_t sw, std::uint32_t sh,
                                                    std::uint32_t dw, std::uint32_t dh);

// R8G8B8A8_UNORM: decode, filter, encode.
std::vector<std::uint8_t> triangleDownsampleRGBA8(const std::vector<std::uint8_t>& src, std::uint32_t sw, std::uint32_t sh,
                                                  std::uint32_t dw, std::uint32_t dh);

// BC1 (1), BC2 (2), BC3 (3): the level's blocks decoded, filtered and
// encoded again as D3DX does.
std::vector<std::uint8_t> triangleDownsampleBC(int bc, const std::vector<std::uint8_t>& src, std::uint32_t sw, std::uint32_t sh,
                                               std::uint32_t dw, std::uint32_t dh);

// The block codecs (16 RGBA floats per block, row-major).
void decodeDXT1(float out[16][4], const std::uint8_t* block);
void decodeDXT3(float out[16][4], const std::uint8_t* block);
void decodeDXT5(float out[16][4], const std::uint8_t* block);
void encodeDXT1(std::uint8_t* block, const float in[16][4]);
void encodeDXT3(std::uint8_t* block, const float in[16][4]);
void encodeDXT5(std::uint8_t* block, const float in[16][4]);

} // namespace oac::kgl
