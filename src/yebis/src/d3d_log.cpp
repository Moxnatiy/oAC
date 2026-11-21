#include "yebis/d3d_log.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>

namespace oac::yebis::d3d {

std::string fmt(const char* format, ...) {
    char b[1024];
    va_list a;
    va_start(a, format);
    std::vsnprintf(b, sizeof b, format, a);
    va_end(a);
    return b;
}

std::uint64_t fnv1a(const void* data, std::size_t size) {
    std::uint64_t h = 0xcbf29ce484222325ull;
    const auto* p = static_cast<const unsigned char*>(data);
    for (std::size_t i = 0; i < size; ++i) h = (h ^ p[i]) * 0x100000001b3ull;
    return h;
}

std::string blobTag(std::uint32_t index, const void* data, std::size_t size) {
    if (!data) return "nodata";
    return fmt("blob#%u:%u:%016llx", index, static_cast<unsigned>(size),
               static_cast<unsigned long long>(fnv1a(data, size)));
}

std::string floatBits(float f) {
    std::uint32_t u;
    std::memcpy(&u, &f, 4);
    return fmt("%08x(%g)", u, static_cast<double>(f));
}

std::string describe(const BlendDesc& d) {
    std::string s = fmt("a2c=%d indep=%d", d.alphaToCoverageEnable, d.independentBlendEnable);
    const int n = d.independentBlendEnable ? 8 : 1;
    for (int i = 0; i < n; ++i) {
        const auto& r = d.renderTarget[i];
        s += fmt(" [%d:%d %u,%u,%u %u,%u,%u m=0x%x]", i, r.blendEnable, r.srcBlend, r.destBlend, r.blendOp,
                 r.srcBlendAlpha, r.destBlendAlpha, r.blendOpAlpha, r.renderTargetWriteMask);
    }
    return s;
}

std::string describe(const DepthStencilDesc& d) {
    return fmt("depth=%d write=%u func=%u stencil=%d rm=0x%x wm=0x%x front=%u,%u,%u,%u back=%u,%u,%u,%u",
               d.depthEnable, d.depthWriteMask, d.depthFunc, d.stencilEnable, d.stencilReadMask, d.stencilWriteMask,
               d.frontFace.stencilFailOp, d.frontFace.stencilDepthFailOp, d.frontFace.stencilPassOp,
               d.frontFace.stencilFunc, d.backFace.stencilFailOp, d.backFace.stencilDepthFailOp,
               d.backFace.stencilPassOp, d.backFace.stencilFunc);
}

std::string describe(const RasterizerDesc& d) {
    return fmt("fill=%u cull=%u ccw=%d bias=%d,%s,%s clip=%d scissor=%d ms=%d aa=%d", d.fillMode, d.cullMode,
               d.frontCounterClockwise, d.depthBias, floatBits(d.depthBiasClamp).c_str(),
               floatBits(d.slopeScaledDepthBias).c_str(), d.depthClipEnable, d.scissorEnable, d.multisampleEnable,
               d.antialiasedLineEnable);
}

std::string describe(const SamplerDesc& d) {
    return fmt("filter=0x%x addr=%u,%u,%u bias=%s aniso=%u cmp=%u border=%s,%s,%s,%s lod=%s..%s", d.filter,
               d.addressU, d.addressV, d.addressW, floatBits(d.mipLODBias).c_str(), d.maxAnisotropy, d.comparisonFunc,
               floatBits(d.borderColor[0]).c_str(), floatBits(d.borderColor[1]).c_str(),
               floatBits(d.borderColor[2]).c_str(), floatBits(d.borderColor[3]).c_str(), floatBits(d.minLOD).c_str(),
               floatBits(d.maxLOD).c_str());
}

std::string describe(const Texture2DDesc& d) {
    return fmt("%ux%u mips=%u arr=%u fmt=%u ms=%u/%u usage=%u bind=0x%x cpu=0x%x misc=0x%x", d.width, d.height,
               d.mipLevels, d.arraySize, d.format, d.sampleDesc.count, d.sampleDesc.quality, d.usage, d.bindFlags,
               d.cpuAccessFlags, d.miscFlags);
}

std::string describe(const RtvDesc& n) {
    std::string f = fmt("fmt=%u dim=%u", n.format, n.viewDimension);
    switch (n.viewDimension) {
    case kRtvTexture1D: case kRtvTexture2D: f += fmt(" mip=%u", n.u[0]); break;
    case kRtvTexture1DArray: case kRtvTexture2DArray:
        f += fmt(" mip=%u slice=%u slices=%u", n.u[0], n.u[1], n.u[2]);
        break;
    case kRtvTexture3D: f += fmt(" mip=%u w=%u..+%u", n.u[0], n.u[1], n.u[2]); break;
    default: break;
    }
    return f;
}

std::string describe(const SrvDesc& n) {
    std::string f = fmt("fmt=%u dim=%u", n.format, n.viewDimension);
    switch (n.viewDimension) {
    case kSrvBuffer: f += fmt(" first=%u num=%u", n.u[0], n.u[1]); break;
    case kSrvTexture1D: case kSrvTexture2D: case kSrvTexture3D: case kSrvTextureCube:
        f += fmt(" mip=%u mips=%u", n.u[0], n.u[1]);
        break;
    case kSrvTexture1DArray: case kSrvTexture2DArray:
        f += fmt(" mip=%u mips=%u slice=%u slices=%u", n.u[0], n.u[1], n.u[2], n.u[3]);
        break;
    case kSrvTexture2DMSArray: f += fmt(" slice=%u slices=%u", n.u[0], n.u[1]); break;
    default: break;
    }
    return f;
}

std::string describe(const BufferDesc& d) {
    return fmt("size=%u usage=%u bind=0x%x cpu=0x%x misc=0x%x stride=%u", d.byteWidth, d.usage, d.bindFlags,
               d.cpuAccessFlags, d.miscFlags, d.structureByteStride);
}

std::string describe(const DsvDesc& d) { return fmt("fmt=%u dim=%u flags=%u", d.format, d.viewDimension, d.flags); }

std::string describe(std::uint32_t n, const Viewport* v) {
    std::string s;
    for (std::uint32_t i = 0; i < n; ++i)
        s += " " + floatBits(v[i].topLeftX) + "," + floatBits(v[i].topLeftY) + "," + floatBits(v[i].width) + "," +
             floatBits(v[i].height) + "," + floatBits(v[i].minDepth) + "," + floatBits(v[i].maxDepth);
    return s;
}

} // namespace oac::yebis::d3d
