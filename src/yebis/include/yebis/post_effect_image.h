#pragma once

// PPFX's objects as bytes: acs.pdb has no layouts for YEBIS's classes, so
// their parameters live at their offsets, written as the binary writes
// them, and compare byte for byte with the original's objects (the
// oracle's `peek`) — pointers excepted (docs/functions/yebis.md,
// "CPostEffect's parameters").

#include <array>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace oac::yebis {

template <std::size_t N> class Bytes {
public:
    static constexpr std::size_t kSize = N;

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
    std::uint16_t u16(std::size_t off) const { return get<std::uint16_t>(off); }
    std::uint64_t u64(std::size_t off) const { return get<std::uint64_t>(off); }
    void f32(std::size_t off, float v) { set(off, v); }
    void u32(std::size_t off, std::uint32_t v) { set(off, v); }
    void i32(std::size_t off, std::int32_t v) { set(off, v); }
    void u8(std::size_t off, std::uint8_t v) { b_[off] = v; }
    void u16(std::size_t off, std::uint16_t v) { set(off, v); }
    void u64(std::size_t off, std::uint64_t v) { set(off, v); }

    const std::array<std::uint8_t, N>& bytes() const { return b_; }

private:
    std::array<std::uint8_t, N> b_{};
};

// PPFX::CPostEffect (0xbd8 bytes: IPfxBaseContext::Initialize allocates
// it, ppfx.cpp line 0x1739).
class PostEffectImage : public Bytes<0xbd8> {
public:
    // The offsets that hold pointers (heap addresses differ between runs).
    static bool isPointer(std::size_t off);
    // The 4-byte words that differ from `other` (pointers skipped), as
    // "offset: ours -> theirs" lines.
    std::vector<std::string> diff(const std::vector<std::uint8_t>& other) const;
};

// The auto-exposure parameters (+0x1c8: 0x68 bytes per effect view) and
// the auto-focus parameters (+0x1d0: 0x48 bytes per view).
using AutoExposureParams = Bytes<0x68>;
using AutoFocusParams = Bytes<0x48>;

} // namespace oac::yebis
