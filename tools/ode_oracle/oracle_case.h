#pragma once

// The ODE oracle's file format, shared by ode_oracle.exe (Windows: runs
// acs.exe's own functions in the CrossOver bottle) and ode_oracle_cmp (ours
// on the same case). Little-endian, floats as their bits.
//
//   "OACORCL2", u32 op, u32 array count, then per array:
//   u32 kind (0 = f32, 1 = i32), u32 element count, the elements.
//
// A case holds an op's inputs, a result the same op's outputs, each in the
// order listed here (scalars are 1-element i32 arrays).
//
// op 1, LDLT — dFactorLDLT(A, d, n, nskip) with d zeroed, then
//   dSolveLDLT(A, d, b, n, nskip) (lcp.cpp's all-unbounded path; acs.exe
//   _dFactorLDLT 0x1403988d0, _dSolveLDLT 0x14034cdf0).
//   in:  n, nskip, A[n*nskip], b[n]
//   out: L[n*nskip] (A after the factorisation), d[n], x[n]
//
// op 2, LCP — dSolveLCP(arena, n, A, x, b, NULL, nub, lo, hi, findex) as the
//   stepper calls it (step.cpp stage 3; acs.exe 0x140392260). findex absent
//   (an empty array) means NULL.
//   in:  n, nub, A[n*dPAD(n)], b[n], lo[n], hi[n], findex[n or 0]
//   out: x[n], A[n*dPAD(n)], b[n], lo[n], hi[n] (the last four as the solver
//        leaves them)
//
// op 3, WORLDSTEP — one dWorldStep of a world rebuilt from a snapshot
//   (acs.exe's dWorldCreate, dBodyCreate, dJointCreate*, dJointAttach, then
//   its dWorldStep 0x1403404c0). Bodies and joints are listed in creation
//   order and created in it, so ODE's lists — and the island's row order —
//   are the same. Objects are filled by field offset: ODE 0.13.1's dxBody,
//   dxJointDBall and dxJointFixed have the same layout in acs.exe and in our
//   build (checked against the offsets acs.exe's code uses: dxBody pos 0xc0,
//   R 0xd0, q 0x100, lvel 0x110, avel 0x120, facc 0x130, tacc 0x140,
//   invMass 0xbc, flags 0x38; dxJointDBall targetDistance 0xb0; dxJointFixed
//   offset 0x98, erp 0xa8).
//   in:  world f32[gx, gy, gz, erp, cfm, dt]; counts i32[bodies, joints];
//        per body a patch; per joint i32[type, body1, body2 (-1: none)] then
//        a patch
//   out: per body a patch of [0xc0, 0x150) (pos, R, q, lvel, avel, facc,
//        tacc after the step)
//   A patch is a u32 array: repeated [byte offset, word count, words…].

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace oac::oracle {

constexpr char kMagic[9] = "OACORCL2";
constexpr std::uint32_t kOpLdlt = 1;
constexpr std::uint32_t kOpLcp = 2;
constexpr std::uint32_t kOpWorldStep = 3;

// The ranges copied per object for op 3 (byte offsets in ODE 0.13.1's
// structs; pointers are never copied).
struct Range {
    std::uint32_t begin, end;
};
// dxBody: flags; mass … finite_rot_axis; dampingp, max_angular_speed.
constexpr Range kBodyIn[] = {{0x38, 0x3c}, {0x48, 0x160}, {0x1a0, 0x1b4}};
// dxBody after the step: pos, R, q, lvel, avel, facc, tacc.
constexpr Range kBodyOut[] = {{0xc0, 0x150}};
// dxJoint flags; dxJointDBall anchor1, anchor2, erp, cfm, targetDistance.
constexpr Range kDBallIn[] = {{0x30, 0x34}, {0x88, 0xb4}};
// dxJoint flags; dxJointFixed qrel, offset, erp, cfm.
constexpr Range kFixedIn[] = {{0x30, 0x34}, {0x88, 0xb0}};

struct Array {
    std::uint32_t kind = 0; // 0 f32, 1 i32
    std::vector<std::uint32_t> raw;

    static Array f32(const float* p, std::size_t n) {
        Array a;
        a.raw.resize(n);
        if (n) std::memcpy(a.raw.data(), p, n * 4);
        return a;
    }
    static Array i32(const std::int32_t* p, std::size_t n) {
        Array a;
        a.kind = 1;
        a.raw.resize(n);
        if (n) std::memcpy(a.raw.data(), p, n * 4);
        return a;
    }
    static Array scalar(std::int32_t v) { return i32(&v, 1); }
    float* f() { return reinterpret_cast<float*>(raw.data()); }
    std::int32_t* i() { return reinterpret_cast<std::int32_t*>(raw.data()); }
    std::int32_t value() const {
        std::int32_t v = 0;
        if (!raw.empty()) std::memcpy(&v, raw.data(), 4);
        return v;
    }
};

struct Blob {
    std::uint32_t op = 0;
    std::vector<Array> arrays;
};

template <std::size_t N>
Array makePatch(const void* object, const Range (&ranges)[N]) {
    Array a;
    for (const auto& r : ranges) {
        a.raw.push_back(r.begin);
        a.raw.push_back((r.end - r.begin) / 4);
        const auto* p = static_cast<const unsigned char*>(object) + r.begin;
        for (std::uint32_t k = 0; k < (r.end - r.begin) / 4; ++k) {
            std::uint32_t w;
            std::memcpy(&w, p + 4 * k, 4);
            a.raw.push_back(w);
        }
    }
    return a;
}

inline void applyPatch(void* object, const Array& a) {
    std::size_t k = 0;
    while (k + 2 <= a.raw.size()) {
        const std::uint32_t off = a.raw[k], n = a.raw[k + 1];
        std::memcpy(static_cast<unsigned char*>(object) + off, a.raw.data() + k + 2, n * 4);
        k += 2 + n;
    }
}

inline bool writeBlob(const std::string& path, const Blob& b) {
    std::FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return false;
    const std::uint32_t count = static_cast<std::uint32_t>(b.arrays.size());
    bool ok = std::fwrite(kMagic, 1, 8, f) == 8 && std::fwrite(&b.op, 4, 1, f) == 1 && std::fwrite(&count, 4, 1, f) == 1;
    for (const auto& a : b.arrays) {
        const std::uint32_t n = static_cast<std::uint32_t>(a.raw.size());
        ok = ok && std::fwrite(&a.kind, 4, 1, f) == 1 && std::fwrite(&n, 4, 1, f) == 1 &&
             (n == 0 || std::fwrite(a.raw.data(), 4, n, f) == n);
    }
    return std::fclose(f) == 0 && ok;
}

inline bool readBlob(const std::string& path, Blob& b) {
    std::FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    char magic[8];
    std::uint32_t count = 0;
    bool ok = std::fread(magic, 1, 8, f) == 8 && std::memcmp(magic, kMagic, 8) == 0 && std::fread(&b.op, 4, 1, f) == 1 &&
              std::fread(&count, 4, 1, f) == 1 && count < 64;
    b.arrays.clear();
    for (std::uint32_t k = 0; ok && k < count; ++k) {
        Array a;
        std::uint32_t n = 0;
        ok = std::fread(&a.kind, 4, 1, f) == 1 && std::fread(&n, 4, 1, f) == 1 && n < (1u << 26);
        if (ok) {
            a.raw.resize(n);
            ok = n == 0 || std::fread(a.raw.data(), 4, n, f) == n;
        }
        b.arrays.push_back(std::move(a));
    }
    std::fclose(f);
    return ok;
}

// ODE's dPAD (common.h, dSINGLE): rows padded to a multiple of 4.
inline int pad(int n) { return n > 1 ? (((n - 1) | 3) + 1) : n; }

} // namespace oac::oracle
