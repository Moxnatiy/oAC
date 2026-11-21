#pragma once

// The text of the YEBIS call log, one formatter for both sides: the
// oracle's recording D3D11 device running acs.exe's YEBIS
// (tools/yebis_oracle/fake_d3d11.cpp) and our Recorder (d3d_recorder.h).
// Floats are written as their bits with the value beside them, so two logs
// compare bit for bit. docs/functions/yebis.md, "The measure".

#include "yebis/d3d.h"

#include <string>

namespace oac::yebis::d3d {

std::string fmt(const char* format, ...);
std::uint64_t fnv1a(const void* data, std::size_t size);
// A blob in the log: "blob#<index>:<size>:<FNV-1a 64>"; null data is "nodata".
std::string blobTag(std::uint32_t index, const void* data, std::size_t size);
std::string floatBits(float f); // "3f800000(1)"

std::string describe(const BlendDesc& d);
std::string describe(const DepthStencilDesc& d);
std::string describe(const RasterizerDesc& d);
std::string describe(const SamplerDesc& d);
std::string describe(const Texture2DDesc& d);
// Views: only the union's fields of the view's dimension (the rest is
// whatever the caller's stack held).
std::string describe(const RtvDesc& d);
std::string describe(const SrvDesc& d);
std::string describe(const DsvDesc& d); // "fmt=… dim=… flags=…"
std::string describe(const BufferDesc& d); // "size=… usage=… bind=… cpu=… misc=… stride=…"
std::string describe(std::uint32_t n, const Viewport* v); // " x,y,w,h,min,max" per viewport

} // namespace oac::yebis::d3d
