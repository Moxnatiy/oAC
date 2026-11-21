#include "yebis/d3d_views.h"

namespace oac::yebis::d3d {

std::uint32_t fullMipChain(std::uint32_t a, std::uint32_t b, std::uint32_t c) {
    std::uint32_t m = a > b ? a : b;
    m = m > c ? m : c;
    std::uint32_t n = 1;
    while (m > 1) {
        m >>= 1;
        ++n;
    }
    return n;
}

RtvDesc normalise(const RtvDesc* given, const ResourceInfo& r) {
    RtvDesc v{};
    if (given) {
        v = *given;
        if (v.viewDimension == kRtvTexture2DArray && v.u[2] == ~0u) v.u[2] = r.arraySize - v.u[1];
        return v;
    }
    v.format = r.format;
    if (r.dimension == kResourceTexture3D) {
        v.viewDimension = kRtvTexture3D;
        v.u[2] = r.depth; // WSize
    } else if (r.samples > 1) {
        v.viewDimension = r.arraySize > 1 ? kRtvTexture2DMSArray : kRtvTexture2DMS;
        if (r.arraySize > 1) v.u[1] = r.arraySize; // Texture2DMSArray.ArraySize
    } else if (r.arraySize > 1) {
        v.viewDimension = kRtvTexture2DArray;
        v.u[2] = r.arraySize;
    } else {
        v.viewDimension = kRtvTexture2D;
    }
    return v;
}

SrvDesc normalise(const SrvDesc* given, const ResourceInfo& r) {
    SrvDesc v{};
    if (given) {
        v = *given;
    } else {
        v.format = r.format;
        if (r.dimension == kResourceTexture1D) v.viewDimension = r.arraySize > 1 ? kSrvTexture1DArray : kSrvTexture1D;
        else if (r.dimension == kResourceTexture3D) v.viewDimension = kSrvTexture3D;
        else if (r.samples > 1) v.viewDimension = r.arraySize > 1 ? kSrvTexture2DMSArray : kSrvTexture2DMS;
        else v.viewDimension = r.arraySize > 1 ? kSrvTexture2DArray : kSrvTexture2D;
        v.u[1] = ~0u; // MipLevels (and Texture2DMSArray.ArraySize)
        v.u[3] = ~0u; // ArraySize of the arrays
        if (v.viewDimension == kSrvTexture2DMSArray) v.u[1] = r.arraySize;
    }
    switch (v.viewDimension) {
    case kSrvTexture1D: case kSrvTexture2D: case kSrvTexture3D: case kSrvTextureCube:
        if (v.u[1] == ~0u) v.u[1] = r.mips - v.u[0];
        break;
    case kSrvTexture1DArray: case kSrvTexture2DArray:
        if (v.u[1] == ~0u) v.u[1] = r.mips - v.u[0];
        if (v.u[3] == ~0u) v.u[3] = r.arraySize - v.u[2];
        break;
    default: break;
    }
    return v;
}

} // namespace oac::yebis::d3d
