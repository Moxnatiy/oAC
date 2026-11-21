#pragma once

// KunosSim's CBuffer (acs.pdb, 0x28 bytes): a constant buffer's CPU copy and
// its kgl buffer, uploaded when touched (docs/functions/KunosSim.md).

#include "kgl/kgl.h"

#include <vector>

namespace oac::render {

class CBuffer {
public:
    // CBuffer() (0x140219900): empty, for init() later.
    CBuffer() = default;
    // CBuffer(slot, size) (0x140219890): `size` zeroed bytes, a kgl buffer of
    // that size, touched.
    CBuffer(int slot, int size);
    // ~CBuffer (0x140219a10).
    ~CBuffer();
    CBuffer(const CBuffer&) = delete;
    CBuffer& operator=(const CBuffer&) = delete;

    // init(slot, size) (0x140219990): as the second ctor, isSystem false.
    void init(int slot, int size);
    // set(data, offset, size) (0x140219a50): copied in, touched.
    void set(const void* src, int offset, int bytes);
    // get(out, offset, size) (0x140219970).
    void get(void* out, int offset, int bytes) const;
    // map(data, size) (0x1402199f0): straight to the kgl buffer, untouched.
    void map(const void* src, int bytes);
    // touch() (0x140219a80).
    void touch() { touched = true; }
    // commit() (0x140219920): a touched buffer is uploaded whole
    // (kglCBufferMap); a system buffer is bound to its slot only when it was
    // touched, any other one always; then untouched.
    void commit();

    int size = 0;                        // 0x0
    int slot = 0;                        // 0x4
    bool isSystem = false;               // 0x8
    bool isPS = false;                   // 0x9: set false by the ctors; purpose not established
    bool isVS = false;                   // 0xa: set false by the ctors; purpose not established
    kgl::KGLCBuffer* kid = nullptr;      // 0x10
    std::vector<unsigned char> data;     // 0x18
    bool touched = false;                // 0x20
};

} // namespace oac::render
