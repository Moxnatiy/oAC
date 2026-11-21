#pragma once

// PPFX::IGPUBuffer with IGPUVertexBuffer / IGPUIndexBuffer
// (GPUInterfaceBuffer.cpp; docs/functions/yebis.md, "IGPUBuffer"): a ring
// of `count` D3D buffers of one size, so a dynamic buffer can be written
// every draw without waiting for the GPU.

#include "yebis/d3d.h"

#include <cstdint>
#include <vector>

namespace oac::yebis {

class GPUDevice;

class GPUBuffer {
public:
    // Kind (+0x10): 8 vertex buffer, 9 index buffer.
    enum Kind : std::uint32_t { kVertex = 8, kIndex = 9 };

    // IGPUVertexBuffer::CreateVertexBuffer (0x140437e60: 0xe0 bytes, kind
    // 8, object type 6) / IGPUIndexBuffer::CreateIndexBuffer (0x140438090:
    // 0xe8 bytes, kind 9, object type 7, the index format at +0xe0): the
    // usage flags at +0x24, the flags at +0x28, then BuildBuffer.
    static GPUBuffer* create(GPUDevice& device, Kind kind, std::uint32_t size, std::uint32_t count,
                             std::uint32_t usage, std::uint32_t flags, const void* init,
                             d3d::Format indexFormat = 0);

    std::uint32_t size() const { return size_; }
    std::uint32_t count() const { return static_cast<std::uint32_t>(buffers_.size()); }
    std::uint32_t usage() const { return usage_; }
    d3d::Buffer* buffer(std::uint32_t i) const { return buffers_[i]; }
    std::uint32_t current() const { return current_; }
    d3d::Format indexFormat() const { return indexFormat_; }

private:
    explicit GPUBuffer(GPUDevice& device) : device_(device) {}
    bool build(std::uint32_t size, std::uint32_t count, const void* init);

    GPUDevice& device_;
    Kind kind_ = kVertex;              // +0x10
    std::uint32_t usage_ = 0;          // +0x24: 0x200 dynamic, 0x800 immutable
    std::uint32_t flags_ = 0;          // +0x28: bit 0 staging
    std::uint32_t size_ = 0;           // +0xa8
    std::vector<d3d::Buffer*> buffers_; // +0xb0 (count at +0xac)
    std::uint32_t current_ = 0;        // +0xb8: count − 1 after BuildBuffer
    bool mapped_ = false;              // +0xbc
    d3d::Format indexFormat_ = 0;      // +0xe0 (index buffers)
};

} // namespace oac::yebis
