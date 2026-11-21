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

} // namespace oac::yebis
