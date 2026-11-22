#pragma once

// PPFX::CTextureUtil — YEBIS's pass library and its constant textures
// (GPUTextureUtil.cpp; docs/functions/yebis.md, "CTextureUtil"). Ported so
// far: the textures InitializeDevice (0x1403e6890) makes on the CPU.

#include "yebis/acs_image.h"
#include "yebis/gpu_device.h"
#include "yebis/gpu_math.h"
#include "yebis/render_texture.h"
#include "yebis/texture_pool.h"

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

namespace oac::yebis {

// The 4×4 ordered-dither texture (CTextureUtil +0x21620): the Bayer matrix
// {0 8 2 10 / 12 4 14 6 / 3 11 1 9 / 15 7 13 5} (the constants at
// 0x140529390, 0x140529370, 0x140529380, 0x140529360), each value
// v·(1/16) + 1/32 (0x3d800000, 0x3d000000); texel j of row r holds
// (M[r][j], M[r][0], M[r][0], M[r][j]) — the first column's value in green
// and blue — as bytes (int)(v · 255.99989) (0x437ffff9, CVTTSS2SI).
std::array<std::uint8_t, 64> ditherTexels();

// CreateTexture(4, 4, 1, usage 0, R8G8B8A8_UNORM), SetImage2D of the
// texels at level 0, sampler mode 0xd (point, wrap).
GPUTexture* createDitherTexture(GPUDevice& device);

// PPFX::GPUTexUtil_Build2DMipmaps (0x1403de7e0): level 0 = `pixels`
// (width × height × pixel size of the texture's format, as the texture's
// level 0); each further level a 2×2 box of the one above (a pair of
// columns / rows where that side halves, else the same one): per channel
// (uchar)(int64)((bias + (float)(sum of the four)) · 0.25). The bias is
// 2.0 (0x40000000), or — with `ditherColour` for R, G, B, `ditherAlpha`
// for A, and the level's larger side ≥ 4 — the entry [x & 3][y & 3] of
// {0 2 0.5 2.5 / 3 1 3.5 1.5 / 0.75 2.75 0.25 2.25 / 3.75 1.75 3.25 1.25}
// (0x140529350, 0x140529320, 0x140529340, 0x140529310). Every level then
// goes to SetImage2D (vtable +0x30). `gamma` is taken and not used.
// Returns the levels made (the original frees them unless asked).
std::vector<std::vector<std::uint8_t>> build2DMipmaps(GPUTexture& texture, const std::uint8_t* pixels, float gamma,
                                                      bool ditherColour, bool ditherAlpha);

// The VA of ppfx_GaussianNoise (acs.pdb `?ppfx_GaussianNoise@PPFX@@3QBEB`):
// 256 × 256 RGBA8 (GaussianNoise.obj).
constexpr std::uint64_t kGaussianNoiseVA = 0x140530e20;
constexpr std::size_t kGaussianNoiseBytes = 256 * 256 * 4;

// The noise texture (CTextureUtil +0x21668, made when +0x21660 is set —
// who sets it is not read): CreateTexture(256, 256, 0, 0, R8G8B8A8_UNORM,
// 0, 0, flags 4), Build2DMipmaps(noise, 2.2 (0x400ccccd), true, true),
// sampler mode 0xf (trilinear, wrap) (CTextureUtil::InitializeDevice
// 0x1403e6d50..0x1403e6e0e).
GPUTexture* createGaussianNoiseTexture(GPUDevice& device, const std::uint8_t* noise);

// The spectrum texture (CTextureUtil +0x21670; 0x1403e6e10..0x1403e6fd4):
// CreateTexture(256, 1, 0 levels, 0, R8G8B8A8_UNORM, 0, 0, flags 4); texel
// i = ABGR8 of Wavelength_to_RGB((float)i · 1.4901961 (0x3fbebebf) + 350
// (0x43af0000), sRGB, gamma 2.2, normalise, soft clip, softness 0.2
// (0x3e4ccccd)), texels 0 and 255 black and transparent;
// Build2DMipmaps(…, 2.2, true, true); sampler mode 3 (trilinear, border).
GPUTexture* createSpectrumTexture(GPUDevice& device, const SpectrumTables& tables);

// The radial falloff (CTextureUtil +0x21678; 0x1403e700f..0x1403e73ec):
// CreateTexture(64, 64, GPUUtil_LevelsFromDimension(64) − 2 = 5, 0,
// A8_UNORM); per level of w × h (max(1, 64 >> n)), pw = 1/w, ph = 1/h,
// zero when pw ≥ 1 or ph ≥ 1, else
//   u = ((((x + 0.5)/w − pw·0.5)·(1/pw)) / ((1/pw) − 1))·2 − 1 (v alike),
//   d = √(v² + u²) (the square root skipped at 0 and 1),
//   g = expf(d·d / −0.346020728 (0xbeb129a1)), times (1 − d)·4 above
//   d = 0.75 and 0 from d = 1;
// the byte GetARGB8(g, g, g, g) >> 24; SetImage2D per level; sampler mode
// 3 (trilinear, border).
GPUTexture* createFalloffTexture(GPUDevice& device);
std::vector<std::uint8_t> falloffLevel(std::uint32_t level);

// Three 1×1 R8G8B8A8_UNORM textures filled with memset — 0x00
// (+0x21630), 0x7f (+0x21638), 0xff (+0x21640) — sampler mode 5 (point,
// clamp) (0x1403e73ef..0x1403e7739).
GPUTexture* createSolidTexture(GPUDevice& device, std::uint8_t fill);

// The 16×16 ramp (CTextureUtil +0x21658; 0x1403e77dd..0x1403e78ff):
// CreateTexture(16, 16, 1, 0, R8G8B8A8_UNORM), texel i = (i, i, i, i),
// sampler mode 5 (point, clamp). Before it, the depth surface +0x21650:
// CreateDepthStencilSurface(the 16×16 render texture's level-0 size,
// D24_UNORM_S8_UINT (0x2d), 0, 0, flags 0) (0x1403e773c).
GPUTexture* createRampTexture(GPUDevice& device);

// CTextureUtil's draw buffers (0x1403e7902..0x1403e79f4): the rectangle
// vertices — CreateVertexBuffer(192, 768, dynamic 0x200) (+0x216f8; the
// fields +0x216e8.. = 0, 192, 0, 32 beside it) —, the strip's indices —
// CreateIndexBuffer(8, 1, R16_UINT (0x39), immutable 0x800, data
// {0, 1, 2, 3} at 0x1405232a0) (+0x21700; an immutable one is not mapped
// again) — and CreateIndexBuffer(32, 768, R16_UINT, dynamic) (+0x21708).
// With heat-shimmer particles (+0x21680 ≠ 0) more follow (not ported).
struct DrawBuffers {
    GPUBuffer* rectVertices = nullptr;
    GPUBuffer* stripIndices = nullptr;
    GPUBuffer* dynamicIndices = nullptr;
};
constexpr std::uint64_t kStripIndicesVA = 0x1405232a0;
DrawBuffers createDrawBuffers(GPUDevice& device, const std::uint8_t* stripIndices);

// CTextureUtil::InitializeDevice's device resources in its order (the
// 16×16 render texture's RENDERTEXPARAM {0, 16, 16, R8G8B8A8_UNORM, 1}
// comes from CTextureUtil::CreateSystemObjects, measured with `watch`;
// that function itself is not ported). The tables come from acs.exe.
struct TextureUtilResources {
    std::unique_ptr<RenderTexture> small;
    GPUTexture *dither = nullptr, *noise = nullptr, *spectrum = nullptr, *falloff = nullptr;
    GPUTexture *black = nullptr, *grey = nullptr, *white = nullptr, *ramp = nullptr;
    GPUSurface* depth = nullptr;
    DrawBuffers buffers;
    // The shared render-texture pool (+0x21608), filled by the effects'
    // CreateSystemObjects, made by InitializeDeviceSharedTexturePool.
    std::unique_ptr<TexturePool> pool = std::make_unique<TexturePool>();
};
bool initializeTextureUtil(GPUDevice& device, const AcsImage& acs, TextureUtilResources& out);

} // namespace oac::yebis
