// core/sse_approx.h against values of tools/rcp_probe's measurement of RCPPS
// and RSQRTPS in the CrossOver bottle (captures/rcp/rcp_all.bin, not in git;
// tools/rcp_probe/rcp_table.py checks the whole model on it).

#include "check.h"
#include "core/sse_approx.h"

#include <cstdint>
#include <cstring>

namespace {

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

std::uint32_t rcp(std::uint32_t u) { return bits(oac::sse::rcpps(fromBits(u))); }
std::uint32_t rsqrt(std::uint32_t u) { return bits(oac::sse::rsqrtps(fromBits(u))); }

} // namespace

int main() {
    // Exponent 127: groups 0, 1, 2048 (1.5), 4095.
    CHECK(rcp(0x3f800000u) == 0x3f7ff800u);
    CHECK(rcp(0x3f800800u) == 0x3f7fe800u);
    CHECK(rcp(0x3fc00000u) == 0x3f2aa800u);
    CHECK(rcp(0x3ffff800u) == 0x3f000000u);
    // The low 11 mantissa bits do not count.
    CHECK(rcp(0x3fc007ffu) == 0x3f2aa800u);
    // Other exponents, the sign, the ends.
    CHECK(rcp(0x00800000u) == 0x7e7ff800u);
    CHECK(rcp(0x7e000000u) == 0x00fff800u);
    CHECK(rcp(0x7e800000u) == 0x00000000u);
    CHECK(rcp(0xbf800000u) == 0xbf7ff800u);
    CHECK(rcp(0x00000001u) == 0x7f800000u);
    CHECK(rcp(0x7f800000u) == 0x00000000u);

    CHECK(rsqrt(0x3f800000u) == 0x3f800000u);
    CHECK(rsqrt(0x3f800800u) == 0x3f7ff800u);
    CHECK(rsqrt(0x3fc00000u) == 0x3f510000u);
    CHECK(rsqrt(0x3f000000u) == 0x3fb50000u);
    CHECK(rsqrt(0x40000000u) == 0x3f350000u);
    CHECK(rsqrt(0x00800000u) == 0x5f000000u);
    CHECK(rsqrt(0x01000000u) == 0x5eb50000u);
    CHECK(rsqrt(0x7f000000u) == 0x1fb50000u);
    CHECK(rsqrt(0xbf800000u) == 0xffc00000u);
    CHECK(rsqrt(0x00000000u) == 0x7f800000u);
    return CHECK_RESULT();
}
