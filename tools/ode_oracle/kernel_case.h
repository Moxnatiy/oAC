#pragma once

// Op 11: one of ODE's matrix kernels — the functions under dSolveLCP — on a
// case, run with either side's functions (acs.exe's at their acs.pdb
// addresses, or ours). The case:
//   [0] scalar: the kernel (Kernel below)
//   [1] i32: n, nskip, r (LDLTRemove's row), n1 (LDLTRemove's rows of A)
//   [2] f32: L or A (n x nskip; for LDLTRemove A is n1 x nskip, row pointers built here)
//   [3] f32: d (n)
//   [4] f32: b or a (n)
//   [5] i32: p (LDLTRemove's permutation, n)
//   [6] f32: L for LDLTRemove (n x nskip)
// The result: [0] the L/A array after, [1] d after, [2] b after, [3] the
// scalar result (Dot), [4] LDLTRemove's L after.

#include "oracle_case.h"

#include <cstdint>
#include <vector>

namespace oac::oracle {

constexpr std::uint32_t kOpKernel = 11;

enum Kernel : std::int32_t { kSolveL1 = 0, kSolveL1T = 1, kFactorLDLT_ = 2, kSolveLDLT_ = 3, kLDLTAddTL = 4, kLDLTRemove = 5, kDot = 6 };

struct KernelApi {
    void (*solveL1)(const float* L, float* b, int n, int nskip);
    void (*solveL1T)(const float* L, float* b, int n, int nskip);
    void (*factorLDLT)(float* A, float* d, int n, int nskip);
    void (*solveLDLT)(const float* L, const float* d, float* b, int n, int nskip);
    void (*addTL)(float* L, float* d, const float* a, int n, int nskip, void* tmpbuf);
    void (*remove)(float** A, const int* p, float* L, float* d, int n1, int n2, int r, int nskip, void* tmpbuf);
    float (*dot)(const float* a, const float* b, int n);
};

inline Blob runKernel(const Blob& in, const KernelApi& api) {
    const int kernel = in.arrays.at(0).value();
    Array params = in.arrays.at(1);
    const std::int32_t* q = params.i();
    const int n = q[0], nskip = q[1], r = q[2], n1 = q[3];
    Array M = in.arrays.at(2), d = in.arrays.at(3), b = in.arrays.at(4), p = in.arrays.at(5), L = in.arrays.at(6);
    // The scratch dLCP hands these kernels: a buffer of its own, 16-aligned,
    // apart from L and d (as _dLDLTRemove's vector path needs).
    std::vector<float> tmp(static_cast<std::size_t>(4 * nskip + n + 16), 0.0f);
    void* tmpbuf = reinterpret_cast<void*>((reinterpret_cast<std::uintptr_t>(tmp.data()) + 15) & ~std::uintptr_t{15});
    float dot = 0.0f;
    switch (kernel) {
    case kSolveL1: api.solveL1(M.f(), b.f(), n, nskip); break;
    case kSolveL1T: api.solveL1T(M.f(), b.f(), n, nskip); break;
    case kFactorLDLT_: api.factorLDLT(M.f(), d.f(), n, nskip); break;
    case kSolveLDLT_: api.solveLDLT(M.f(), d.f(), b.f(), n, nskip); break;
    case kLDLTAddTL: api.addTL(M.f(), d.f(), b.f(), n, nskip, tmpbuf); break;
    case kLDLTRemove: {
        std::vector<float*> rows(static_cast<std::size_t>(n1));
        for (int i = 0; i < n1; ++i) rows[static_cast<std::size_t>(i)] = M.f() + static_cast<std::size_t>(i) * nskip;
        api.remove(rows.data(), p.i(), L.f(), d.f(), n1, n, r, nskip, tmpbuf);
        break;
    }
    case kDot: dot = api.dot(M.f(), b.f(), n); break;
    default: break;
    }
    Blob out;
    out.op = kOpKernel;
    out.arrays = {M, d, b, Array::f32(&dot, 1), L};
    return out;
}

} // namespace oac::oracle
