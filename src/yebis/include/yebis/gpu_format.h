#pragma once

// YEBIS's format helpers (GPUUTIL, in GPUUtil.cpp of its tree;
// docs/functions/yebis.md, "Formats").

#include "yebis/d3d.h"

#include <cstdint>

namespace oac::yebis {

// GPUUtil_GetTypelessFormat (0x1403cfff0): the TYPELESS member of the
// format's family; a format outside every family is returned as it is.
d3d::Format typelessFormat(d3d::Format f);
// GPUUtil_IsTypelessFormat (0x1403d0260), its two bit masks as written.
bool isTypelessFormat(d3d::Format f);
// GPUUtil_GetPixelFormatSize (0x1403cef60): bytes per pixel, 0 when not listed.
std::uint32_t pixelFormatSize(d3d::Format f);
// GPUUtil_IsForceSrgbWriteFormat (0x1403cf070): R8G8B8A8_UNORM_SRGB (29),
// or 72 + a bit of 0x8280049 (72, 75, 78, 91, 93, 99).
bool isSrgbFormat(d3d::Format f);
// GPUUtil_GetNumMultisamples (0x1403d0460): 0 → 1, else the type.
std::uint32_t numMultisamples(std::uint32_t multisampleType);
// GPUFMT_GetLinearColorSpaceFormat (0x1403cda90): an sRGB format's linear twin.
d3d::Format linearColorSpaceFormat(d3d::Format f);
// GPUUtil_IsFP10Format (0x1403cdf80): R11G11B10_FLOAT (linearised).
bool isFP10Format(d3d::Format f);
// GPUUtil_IsAlphaFormat (0x1403cdf30): the three bit masks as written.
bool isAlphaFormat(d3d::Format f);
// GPUUtil_IsFX8Format (0x1403ce000): 8-bit fixed formats (linearised; the
// mask 0x1800003e01e0001f from R8G8B8A8_UNORM).
bool isFX8Format(d3d::Format f);
// GPUUtil_IsFX16Format (0x1403cdfc0): 16-bit fixed formats (linearised;
// the mask 0xf80007800007800 below R8_TYPELESS).
bool isFX16Format(d3d::Format f);
// GPUUtil_IsFloatingPointFormat (0x1403ce040): linearised, a bit of
// 0x30000310044 below R32_UINT, or of 0x200100001000001 from
// R16G16B16A16_FLOAT (58 wide), or R11G11B10_FLOAT.
bool isFloatingPointFormat(d3d::Format f);
// GPUUtil_IsMultisample (0x1403d05a0) of an init param's (count, quality).
bool isMultisample(std::int32_t count, std::int32_t quality);
// GPUUtil_GetGPUMultisampleTypeAndQuality (0x1403d04e0).
void multisampleTypeAndQuality(std::int32_t count, std::int32_t quality, std::uint32_t* type, std::uint32_t* q);

} // namespace oac::yebis
