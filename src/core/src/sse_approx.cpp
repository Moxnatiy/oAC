#include "core/sse_approx.h"

#include <cstring>

namespace {

#include "sse_approx_tables.inc"

std::uint32_t bits(float x) {
    std::uint32_t u;
    std::memcpy(&u, &x, 4);
    return u;
}

float fromBits(std::uint32_t u) {
    float x;
    std::memcpy(&x, &u, 4);
    return x;
}

constexpr std::uint32_t kSign = 0x80000000u, kInf = 0x7f800000u, kQuiet = 0x400000u;

} // namespace

namespace oac::sse {

// The model rcp_table.py checks on the whole measurement: zero and denormals
// give ±inf, ±inf gives ±0, a NaN is quietened; otherwise the exponent-127
// table entry moved by the input's exponent, flushed to ±0 when it would be
// denormal.
float rcpps(float x) {
    const std::uint32_t u = bits(x), sign = u & kSign;
    const int e = static_cast<int>((u >> 23) & 0xff);
    const std::uint32_t i = (u >> 11) & 0xfff;
    if (e == 0) return fromBits(sign | kInf);
    if (e == 255) return fromBits((u & 0x7fffff) == 0 ? sign : u | kQuiet);
    const std::uint32_t r = kRcp127[i];
    const int re = static_cast<int>(r >> 23) - (e - 127);
    if (re <= 0) return fromBits(sign);
    return fromBits(sign | (static_cast<std::uint32_t>(re) << 23) | (r & 0x7fffff));
}

// Zero and denormals give ±inf, a negative input the default NaN, +inf 0, a
// NaN is quietened; otherwise the table of the exponent's parity moved by
// half the exponent.
float rsqrtps(float x) {
    const std::uint32_t u = bits(x), sign = u & kSign;
    const int e = static_cast<int>((u >> 23) & 0xff);
    const std::uint32_t i = (u >> 11) & 0xfff;
    const bool nan = e == 255 && (u & 0x7fffff) != 0;
    if (e == 0) return fromBits(sign | kInf);
    if (nan) return fromBits(u | kQuiet);
    if (sign) return fromBits(0xffc00000u);
    if (e == 255) return 0.0f;
    const std::uint32_t r = (e % 2) ? kRsqrt127[i] : kRsqrt128[i];
    const int shift = (e % 2) ? (e - 127) / 2 : (e - 128) / 2;
    return fromBits(r - (static_cast<std::uint32_t>(shift) << 23));
}

} // namespace oac::sse

extern "C" float oac_sse_rcpps(float x) { return oac::sse::rcpps(x); }
