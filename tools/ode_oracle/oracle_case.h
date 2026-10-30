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
//
// op 4, COMPONENTS — acs.exe's own component steps on Kunos objects built
//   in acs.pdb's layout. The world is rebuilt as in op 3 (arrays 0.. as op
//   3's in), every body wrapped in a RigidBodyODE (acs.exe's vtable
//   0x1405009c0, dxBody* at +8), then the components:
//   in:  op 3's in, then i32[component count], then per component
//        i32[kind, call, a, b, c] and its image (u32 words of the object's
//        bytes, pointers zero). kind 1 Suspension (vtable 0x1404ff870;
//        a = car body, b = hub: their wrappers go to +0x38, +0x40); kind 2
//        AntirollBar (a = car body → +0x0; b, c = the components whose
//        objects go to hubs +0x8, +0x10). Components with call != 0 are
//        stepped in the listed order: Suspension::step 0x1402c3390,
//        AntirollBar::step 0x1402bb640, each (this, dt).
//   out: per body a patch of [0x130, 0x150) (facc, tacc), then per component
//        its image after (pointers zeroed)
//
// op 5, SUSPENSION BUILD — what Suspension::Suspension does from `attach`
//   on (0x1402c0ab8..0x1402c0b0b), with acs.exe's own code: attach
//   (0x1402c0fb0: the hub placed, the five links created through a
//   PhysicsCore — vtable 0x140500600, world at +0x8 — reached through a
//   PhysicsEngine whose core is at +0x190), then baseCarSteerPosition (0x1e0)
//   = dataRelToBody.carSteer (0x15c), setSteerLengthOffset(0.0f)
//   (0x1402c3290), then every link's setERPCFM(0.3f, baseCFM) (IJoint +0x8).
//   in:  world f32[6] as op 3; i32[2, 0]; the car body's patch, the hub's
//        patch (as op 3); the suspension image right before attach
//   out: car body and hub as kBodyOut patches; the suspension image after
//        (pointers zeroed); joints[0..4] as kDBallIn patches
//
// op 6, BODY MASS — acs.exe's Car::updateBodyMass (0x140276c70) on a Car
//   buffer laid out per acs.pdb: body 0x118, fuelTankBody 0x120, ksPhysics
//   0x138 (a PhysicsEngine with physicsTime at +0x20), mass 0x1e0,
//   suspensions 0x2c88 (a vector of 4 Suspension objects whose hub is the
//   body given), bodyInertia 0x3d9c, explicitInertia 0x3da8, fuel 0x3db8
//   (double), lastBodyMassUpdateTime 0x3dd8 (−1e8, so it runs), ballastKG
//   0x3e30 (0), fuelKG 0x3e94.
//   in:  op 3's world with the bodies [car body, fuel tank, hub 0..3] and no
//        joints; f32[mass, bodyInertia xyz, explicitInertia xyz, fuelKG];
//        f32[fuel as a double's two words]
//   out: the car body's and the tank's kBodyIn patches after
//
// op 7, SCTM — acs.exe's SCTM::solve (0x14044bc20) on an SCTM built in
//   acs.pdb's layout (0x1e8, vtable 0x141416580; three Curves at 0x40, 0xc0,
//   0x148, each vtable 0x1404be520 with its references/values vectors, the
//   cubic spline not built yet, fastStep 0 as Curve::Curve 0x1402058b0
//   leaves it).
//   in:  f32[14] the floats 0x8..0x3c (lsMultY … cfXmult); f32[2]
//        pressureCfGain, brakeDXMod; f32[2] dCamberBlend, combinedFactor;
//        i32[useSmoothDCamberCurve]; then dyLoadCurve, dxLoadCurve,
//        dCamberCurve as f32 references, f32 values; the TyreModelInput's
//        12 words (0x0..0x2c, tyreIndex as an int's bits); i32[useSimpleModel]
//   out: f32[7] the TyreModelOutput (Fy, Fx, Mz, trail, ndSlip, Dy, Dx)
//
// op 8, RAYCAST — a tyre's ray against a piece of a track mesh with acs.exe's
//   own ODE: dGeomTriMeshDataCreate/BuildSingle (stride 12, u16 indices as
//   TrackSurfaces builds them), dCreateTriMesh, dCreateRay with
//   FirstContact and BackfaceCull on, dGeomRaySetLength, dGeomRaySet, then
//   dCollide(mesh, ray, 1) — the pair order dSpaceCollide2 gives
//   rayNearCallback (0x1402cd210) is not modelled: both orders are run.
//   in:  f32 vertices[3n]; i32 indices[m]; f32[7] from, dir, length
//   out: per order (mesh–ray, ray–mesh) i32[count] and f32[7] pos, normal,
//        depth (zeros without a contact)
//
// op 9, CALL — any acs.exe function on memory the case lays out: one op for
//   every function, so a new function needs only our side (acs_image.h).
//   The world is rebuilt as in op 3 and every body wrapped in a RigidBodyODE
//   (as op 4). Then blocks of memory (objects in acs.pdb's layout), the
//   pointers patched into them, and the call.
//   in:  op 3's in (no bodies is allowed); i32[block count]; per block its
//        bytes as u32 words; i32 fixups, 5 per entry: [block, byte offset,
//        kind, value, addend] — kind 0: the address of block `value` +
//        addend; 1: acs.exe's VA 0x140000000 + value (a vtable, a
//        function); 2: body `value`'s RigidBodyODE wrapper; 3: body
//        `value`'s dxBody*; 4: joint `value`'s dxJoint*; 5: a PhysicsCore
//        (vtable 0x140500600) on the world. The call: i32[function rva, result kind (0 none,
//        1 float, 2 64-bit integer), argument count (≤ 6), then per
//        argument kind and value] — argument kinds: 0 the address of block
//        `value`, 1 a float (its bits), 2 an integer, 3 body `value`'s
//        wrapper, 4 an address inside a block (block = value & 0xffff,
//        offset = value >> 16).
//   out: per block its bytes after (every fixed-up 8 bytes zeroed again);
//        per body a patch of [0xc0, 0x150) (pose, velocities, facc, tacc);
//        per joint its op-3 patch (DBall or Fixed); i32[3] the result:
//        float bits, integer low and high words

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
constexpr std::uint32_t kOpComponents = 4;
constexpr std::uint32_t kOpSuspensionBuild = 5;
constexpr std::uint32_t kOpBodyMass = 6;
constexpr std::uint32_t kOpSctm = 7;
constexpr std::uint32_t kOpRaycast = 8;
constexpr std::uint32_t kOpCall = 9;
constexpr std::int32_t kCompSuspension = 1, kCompAntirollBar = 2;

// The ranges copied per object for op 3 (byte offsets in ODE 0.13.1's
// structs; pointers are never copied).
struct Range {
    std::uint32_t begin, end;
};
// dxBody: flags; mass … finite_rot_axis; dampingp, max_angular_speed.
constexpr Range kBodyIn[] = {{0x38, 0x3c}, {0x48, 0x160}, {0x1a0, 0x1b4}};
// dxBody after the step: pos, R, q, lvel, avel, facc, tacc.
constexpr Range kBodyOut[] = {{0xc0, 0x150}};
// dxBody's accumulated force and torque (op 4's output).
constexpr Range kBodyForces[] = {{0x130, 0x150}};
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

inline Array bytesArray(const std::vector<std::uint8_t>& bytes) {
    Array a;
    a.raw.resize((bytes.size() + 3) / 4, 0);
    if (!bytes.empty()) std::memcpy(a.raw.data(), bytes.data(), bytes.size());
    return a;
}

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
              std::fread(&count, 4, 1, f) == 1 && count < 4096;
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
