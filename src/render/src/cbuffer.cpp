#include "render/cbuffer.h"

#include <cstring>

namespace oac::render {

CBuffer::CBuffer(int slot_, int size_) { init(slot_, size_); }

CBuffer::~CBuffer() {
    if (!data.empty() && kid != nullptr) kgl::kglDestroyCBuffer(kid);
    kid = nullptr;
}

void CBuffer::init(int slot_, int size_) {
    isSystem = false;
    size = size_;
    data.assign(static_cast<std::size_t>(size_), 0);
    isPS = false;
    isVS = false;
    slot = slot_;
    kid = kgl::kglCreateCBuffer(static_cast<unsigned>(size_));
    touched = true;
}

void CBuffer::set(const void* src, int offset, int bytes) {
    std::memcpy(data.data() + offset, src, static_cast<std::size_t>(bytes));
    touched = true;
}

void CBuffer::get(void* out, int offset, int bytes) const {
    std::memcpy(out, data.data() + offset, static_cast<std::size_t>(bytes));
}

void CBuffer::map(const void* src, int bytes) {
    kgl::kglCBufferMap(kid, src, static_cast<unsigned>(bytes));
    touched = false;
}

void CBuffer::commit() {
    // 0x140219920: touched → map, and a system buffer binds; an untouched
    // system buffer does not; a non-system buffer binds either way.
    if (touched) {
        kgl::kglCBufferMap(kid, data.data(), static_cast<unsigned>(size));
        kgl::kglCBufferBind(kid, static_cast<unsigned>(slot));
    } else if (!isSystem) {
        kgl::kglCBufferBind(kid, static_cast<unsigned>(slot));
    }
    touched = false;
}

} // namespace oac::render
