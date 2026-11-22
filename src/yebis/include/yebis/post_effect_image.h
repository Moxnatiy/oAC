#pragma once

// PPFX::CPostEffect as bytes (0xbd8, the size IPfxBaseContext::Initialize
// allocates, ppfx.cpp line 0x1739): acs.pdb has no layout for it, so its
// parameters live here at their offsets, written as the binary writes
// them, and the whole object compares byte for byte with the original's
// (the oracle's `peek 0x14155d670 0 3032`) — pointers excepted
// (docs/functions/yebis.md, "CPostEffect's parameters").

#include <array>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace oac::yebis {

class PostEffectImage {
public:
    static constexpr std::size_t kSize = 0xbd8;

    template <class T> T get(std::size_t off) const {
        T v;
        std::memcpy(&v, b_.data() + off, sizeof v);
        return v;
    }
    template <class T> void set(std::size_t off, T v) { std::memcpy(b_.data() + off, &v, sizeof v); }
    float f32(std::size_t off) const { return get<float>(off); }
    std::uint32_t u32(std::size_t off) const { return get<std::uint32_t>(off); }
    std::int32_t i32(std::size_t off) const { return get<std::int32_t>(off); }
    std::uint8_t u8(std::size_t off) const { return b_[off]; }
    void f32(std::size_t off, float v) { set(off, v); }
    void u32(std::size_t off, std::uint32_t v) { set(off, v); }
    void i32(std::size_t off, std::int32_t v) { set(off, v); }
    void u8(std::size_t off, std::uint8_t v) { b_[off] = v; }
    void u64(std::size_t off, std::uint64_t v) { set(off, v); }
    // A float by its bits (the binary's immediates are written as bits).
    void bits(std::size_t off, std::uint32_t v) { set(off, v); }

    const std::array<std::uint8_t, kSize>& bytes() const { return b_; }

    // The offsets that hold pointers (heap addresses differ between runs).
    static bool isPointer(std::size_t off);
    // The 4-byte words that differ from `other` (pointers skipped), as
    // "offset: ours -> theirs" lines.
    std::vector<std::string> diff(const std::vector<std::uint8_t>& other) const;

private:
    std::array<std::uint8_t, kSize> b_{};
};

} // namespace oac::yebis
