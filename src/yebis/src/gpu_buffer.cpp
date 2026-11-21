#include "yebis/gpu_buffer.h"

#include "yebis/gpu_device.h"

namespace oac::yebis {

using namespace d3d;

GPUBuffer* GPUBuffer::create(GPUDevice& device, Kind kind, std::uint32_t size, std::uint32_t count,
                             std::uint32_t usage, std::uint32_t flags, const void* init, Format indexFormat) {
    auto* b = new GPUBuffer(device);
    device.own(b);
    b->kind_ = kind;
    b->usage_ = usage;
    b->flags_ = flags;
    b->indexFormat_ = kind == kIndex ? indexFormat : 0;
    return b->build(size, count, init) ? b : nullptr;
}

// IGPUBuffer::BuildBuffer (0x140437730): `count` D3D buffers of `size`
// bytes — usage STAGING for flags bit 0, DYNAMIC for usage 0x200,
// IMMUTABLE for 0x800 (the later test wins), DEFAULT otherwise; bind
// VERTEX for kind 8, INDEX otherwise; CPU write (0x10000) above DEFAULT
// and IMMUTABLE; `init` for every one. A failure retries once as DYNAMIC
// (not ported: our devices do not fail). The current buffer is the last.
// The Map/memcpy/Unmap of the immutable data after the loop runs only for
// a count of 0 (the loop clears its flag), so never.
bool GPUBuffer::build(std::uint32_t size, std::uint32_t count, const void* init) {
    size_ = size;
    buffers_.clear();
    if (size == 0 || count == 0) return false;
    std::uint32_t u = 0;
    if (flags_ & 1) u = 3;
    if (flags_ & 2) u = 0;
    if (flags_ & 4) u = 0;
    if (usage_ & 0x200) u = 2;
    if (usage_ & 0x800) u = 1;
    for (std::uint32_t i = 0; i < count; ++i) {
        BufferDesc d{};
        d.byteWidth = size;
        d.usage = u;
        d.bindFlags = kind_ != kVertex ? 2 : 1;
        d.cpuAccessFlags = u > 1 ? 0x10000 : 0;
        buffers_.push_back(device_.d3d().createBuffer(d, init));
    }
    mapped_ = false;
    current_ = count - 1;
    return true;
}

} // namespace oac::yebis
