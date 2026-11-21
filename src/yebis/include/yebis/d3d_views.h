#pragma once

// A view's description as the D3D11 runtime reports it through GetDesc: a
// null description derived from the resource, MipLevels and ArraySize of
// −1 resolved to what remains. YEBIS loops over what GetDesc reports, so
// both sides of the comparison normalise the same way (the oracle's
// recording device calls this too). Without it YEBIS creates one view per
// "mip" forever (docs/functions/yebis.md, the first oracle run).

#include "yebis/d3d.h"

namespace oac::yebis::d3d {

struct ResourceInfo {
    std::uint32_t dimension = kResourceUnknown;
    Format format = 0;
    std::uint32_t mips = 1, arraySize = 1, samples = 1, depth = 1;
};

// The full mip chain of a texture: 1 + floor(log2(largest side)).
std::uint32_t fullMipChain(std::uint32_t a, std::uint32_t b = 1, std::uint32_t c = 1);

RtvDesc normalise(const RtvDesc* given, const ResourceInfo& r);
SrvDesc normalise(const SrvDesc* given, const ResourceInfo& r);

} // namespace oac::yebis::d3d
