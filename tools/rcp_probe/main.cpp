// rcp_probe.exe: the bits of the SSE approximations RCPPS and RSQRTPS as the
// machine running the original computes them (under CrossOver on Apple
// silicon: Rosetta 2's translation of the instruction). acs.exe uses RCPPS in
// _dLDLTRemove (0x14034c6bc), so ours must give the same bits.
//
//   rcp_probe.exe <out>
//
// For every biased exponent 0..255 and both signs it runs all 2^23 mantissas
// through each instruction (inline asm, never an intrinsic the compiler could
// fold) and checks whether the result depends on the top 12 mantissa bits
// only. It writes, per (sign, exponent): u32 rcp[4096], u32 rsqrt[4096] (the
// results for mantissa i << 11) and u32 rcpOff, rsqrtOff — how many of the
// 2^23 mantissas give a result other than their group's.
#include <cstdint>
#include <cstdio>
#include <vector>

namespace {

void rcpps4(const std::uint32_t* in, std::uint32_t* out) {
    asm volatile("movups (%0), %%xmm0\n\t"
                 "rcpps %%xmm0, %%xmm1\n\t"
                 "movups %%xmm1, (%1)\n\t"
                 :
                 : "r"(in), "r"(out)
                 : "xmm0", "xmm1", "memory");
}

void rsqrtps4(const std::uint32_t* in, std::uint32_t* out) {
    asm volatile("movups (%0), %%xmm0\n\t"
                 "rsqrtps %%xmm0, %%xmm1\n\t"
                 "movups %%xmm1, (%1)\n\t"
                 :
                 : "r"(in), "r"(out)
                 : "xmm0", "xmm1", "memory");
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::fprintf(stderr, "usage: rcp_probe.exe <out>\n");
        return 2;
    }
    std::FILE* f = std::fopen(argv[1], "wb");
    if (!f) {
        std::fprintf(stderr, "cannot write %s\n", argv[1]);
        return 1;
    }
    constexpr std::uint32_t kMantissas = 1u << 23, kGroups = 1u << 12, kGroup = kMantissas / kGroups;
    std::vector<std::uint32_t> in(kMantissas), rcp(kMantissas), rsqrt(kMantissas);
    std::vector<std::uint32_t> rcpT(kGroups), rsqrtT(kGroups);
    std::uint64_t rcpOffAll = 0, rsqrtOffAll = 0;
    for (std::uint32_t sign = 0; sign < 2; ++sign)
        for (std::uint32_t e = 0; e < 256; ++e) {
            for (std::uint32_t m = 0; m < kMantissas; ++m) in[m] = (sign << 31) | (e << 23) | m;
            for (std::uint32_t m = 0; m < kMantissas; m += 4) {
                rcpps4(&in[m], &rcp[m]);
                rsqrtps4(&in[m], &rsqrt[m]);
            }
            std::uint32_t off[2] = {0, 0};
            for (std::uint32_t m = 0; m < kMantissas; ++m) {
                off[0] += rcp[m] != rcp[m & ~(kGroup - 1)];
                off[1] += rsqrt[m] != rsqrt[m & ~(kGroup - 1)];
            }
            for (std::uint32_t g = 0; g < kGroups; ++g) rcpT[g] = rcp[g * kGroup], rsqrtT[g] = rsqrt[g * kGroup];
            std::fwrite(rcpT.data(), 4, kGroups, f);
            std::fwrite(rsqrtT.data(), 4, kGroups, f);
            std::fwrite(off, 4, 2, f);
            rcpOffAll += off[0], rsqrtOffAll += off[1];
        }
    std::fclose(f);
    std::printf("mantissas outside their 12-bit group's result: rcp %llu, rsqrt %llu -> %s\n",
                static_cast<unsigned long long>(rcpOffAll), static_cast<unsigned long long>(rsqrtOffAll), argv[1]);
    return 0;
}
