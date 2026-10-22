// ode_oracle.exe — runs acs.exe's own ODE functions on a case file and writes
// what they computed: the bit-exact reference for our vendored ODE
// (tools/ode_oracle/oracle_case.h has the ops).
//
//   ode_oracle.exe <acs.exe> <case> <result>
//
// acs.exe is mapped with LoadLibraryExW(DONT_RESOLVE_DLL_REFERENCES): the
// image is mapped and relocated, no entry point or TLS callback runs and no
// DLL of the game is loaded — the SteamStub (.bind) is never executed or
// touched (CLAUDE.md rule 17; allowed by the maintainer 2026-10-21). The
// import table stays unresolved except for MSVCR120.dll and KERNEL32.dll,
// which are filled in by name from those same DLLs — as the loader would —
// for ODE's allocations (malloc/free) and its thread-local storage. No game
// DLL (steam_api64, fmod, …) is loaded; calling one would crash.
//
// Linked at another image base (build.sh) so acs.exe maps at its own,
// 0x140000000, and every address in docs/ is the address called.

#include "oracle_case.h"
#include "raycast_case.h"

#include <windows.h>

#include <cstdio>
#include <cstring>
#include <string>

namespace {

using namespace oac::oracle;

constexpr std::uintptr_t kImageBase = 0x140000000;
constexpr DWORD kTimeDateStamp = 1515579304; // acs.exe 1.16.4 (tools/pe_info.py)

// acs.exe 1.16.4 addresses (acs.pdb publics).
constexpr std::uintptr_t kFactorLDLT = 0x1403988d0; // _dFactorLDLT(A, d, n, nskip)
constexpr std::uintptr_t kSolveLDLT = 0x14034cdf0;  // _dSolveLDLT(L, d, b, n, nskip)
constexpr std::uintptr_t kSolveLCP = 0x140392260;   // dSolveLCP(arena, n, A, x, b, outer_w, nub, lo, hi, findex)

using FactorLDLT = void (*)(float*, float*, int, int);
using SolveLDLT = void (*)(const float*, const float*, float*, int, int);
using SolveLCP = void (*)(void*, int, float*, float*, float*, float*, int, float*, float*, int*);

std::uintptr_t g_base = 0;
std::uintptr_t at(std::uintptr_t va) { return g_base + (va - kImageBase); }

std::wstring widen(const char* s) {
    const int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, nullptr, 0);
    std::wstring w(static_cast<std::size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s, -1, w.data(), n);
    w.resize(static_cast<std::size_t>(n - 1));
    return w;
}

// Fill acs.exe's import entries for one DLL, by name or ordinal, from that
// DLL. Returns how many were filled (0 when the DLL is not imported).
int resolveImports(const char* dll) {
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(g_base);
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(g_base + static_cast<std::uintptr_t>(dos->e_lfanew));
    const auto& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    int filled = 0;
    for (auto* d = reinterpret_cast<const IMAGE_IMPORT_DESCRIPTOR*>(g_base + dir.VirtualAddress); d->Name; ++d) {
        if (_stricmp(reinterpret_cast<const char*>(g_base + d->Name), dll) != 0) continue;
        HMODULE h = LoadLibraryA(dll);
        if (!h) {
            std::fprintf(stderr, "%s not found (error %lu)\n", dll, GetLastError());
            return -1;
        }
        auto* names = reinterpret_cast<const IMAGE_THUNK_DATA64*>(g_base + d->OriginalFirstThunk);
        auto* iat = reinterpret_cast<IMAGE_THUNK_DATA64*>(g_base + d->FirstThunk);
        for (; names->u1.AddressOfData; ++names, ++iat) {
            FARPROC f = IMAGE_SNAP_BY_ORDINAL64(names->u1.Ordinal)
                            ? GetProcAddress(h, MAKEINTRESOURCEA(IMAGE_ORDINAL64(names->u1.Ordinal)))
                            : GetProcAddress(h, reinterpret_cast<const IMAGE_IMPORT_BY_NAME*>(g_base + names->u1.AddressOfData)->Name);
            if (!f) continue; // left unresolved: calling it would crash
            DWORD old = 0;
            VirtualProtect(iat, sizeof *iat, PAGE_READWRITE, &old);
            iat->u1.Function = reinterpret_cast<ULONGLONG>(f);
            VirtualProtect(iat, sizeof *iat, old, &old);
            ++filled;
        }
    }
    return filled;
}

// dxWorldProcessMemArena (util.h; acs.exe's dSolveLCP bumps its first field,
// aligned to 16): current, begin, end, arena begin, manager.
struct Arena {
    void* current;
    void* begin;
    void* end;
    void* arenaBegin;
    const void* manager;
};

Blob runLdlt(Blob& in) {
    const int n = in.arrays.at(0).value(), nskip = in.arrays.at(1).value();
    Array L = in.arrays.at(2), x = in.arrays.at(3);
    std::vector<float> d(static_cast<std::size_t>(n), 0.0f); // dSetZero(d, n)
    reinterpret_cast<FactorLDLT>(at(kFactorLDLT))(L.f(), d.data(), n, nskip);
    reinterpret_cast<SolveLDLT>(at(kSolveLDLT))(L.f(), d.data(), x.f(), n, nskip);
    Blob out;
    out.op = kOpLdlt;
    out.arrays = {L, Array::f32(d.data(), d.size()), x};
    return out;
}

Blob runLcp(Blob& in) {
    const int n = in.arrays.at(0).value(), nub = in.arrays.at(1).value();
    Array A = in.arrays.at(2), b = in.arrays.at(3), lo = in.arrays.at(4), hi = in.arrays.at(5), findex = in.arrays.at(6);
    std::vector<float> x(static_cast<std::size_t>(n), 0.0f);
    std::vector<unsigned char> buffer(64u << 20);
    Arena arena{};
    auto aligned = (reinterpret_cast<std::uintptr_t>(buffer.data()) + 15) & ~static_cast<std::uintptr_t>(15);
    arena.current = arena.begin = arena.arenaBegin = reinterpret_cast<void*>(aligned);
    arena.end = buffer.data() + buffer.size();
    reinterpret_cast<SolveLCP>(at(kSolveLCP))(&arena, n, A.f(), x.data(), b.f(), nullptr, nub, lo.f(), hi.f(),
                                             findex.raw.empty() ? nullptr : findex.i());
    Blob out;
    out.op = kOpLcp;
    out.arrays = {Array::f32(x.data(), x.size()), A, b, lo, hi};
    return out;
}

// The ODE API of acs.exe used to rebuild a world (acs.pdb publics).
constexpr std::uintptr_t kInitODE2 = 0x140340bc0, kWorldCreate = 0x1403401f0, kWorldSetGravity = 0x1403404a0,
                         kWorldSetERP = 0x140340490, kWorldSetCFM = 0x140340420, kWorldStep = 0x1403404c0,
                         kBodyCreate = 0x14033ef50, kJointCreateDBall = 0x14033ff60, kJointCreateFixed = 0x14033ff70,
                         kJointAttach = 0x14033fe20;
constexpr int kTypeFixed = 7, kTypeDBall = 15; // dJointType (common.h): dJointTypeFixed, dJointTypeDBall

// Op 3's world rebuilt with acs.exe's own ODE; `k` returns the index of the
// first array after the world's.
struct World {
    void* world = nullptr;
    std::vector<void*> bodies;
    float dt = 0;
};

World buildWorld(Blob& in, std::size_t& k) {
    reinterpret_cast<int (*)(unsigned)>(at(kInitODE2))(0);
    const float* wp = in.arrays.at(0).f();
    World w;
    w.dt = wp[5];
    w.world = reinterpret_cast<void* (*)()>(at(kWorldCreate))();
    reinterpret_cast<void (*)(void*, float, float, float)>(at(kWorldSetGravity))(w.world, wp[0], wp[1], wp[2]);
    reinterpret_cast<void (*)(void*, float)>(at(kWorldSetERP))(w.world, wp[3]);
    reinterpret_cast<void (*)(void*, float)>(at(kWorldSetCFM))(w.world, wp[4]);
    const int nb = in.arrays.at(1).i()[0], nj = in.arrays.at(1).i()[1];
    k = 2;
    for (int i = 0; i < nb; ++i) {
        void* b = reinterpret_cast<void* (*)(void*)>(at(kBodyCreate))(w.world);
        applyPatch(b, in.arrays.at(k++));
        w.bodies.push_back(b);
    }
    for (int i = 0; i < nj; ++i) {
        const std::int32_t* head = in.arrays.at(k++).i();
        const std::uintptr_t create = head[0] == kTypeDBall ? kJointCreateDBall : kJointCreateFixed;
        void* j = reinterpret_cast<void* (*)(void*, void*)>(at(create))(w.world, nullptr);
        reinterpret_cast<void (*)(void*, void*, void*)>(at(kJointAttach))(j, head[1] < 0 ? nullptr : w.bodies[head[1]],
                                                                         head[2] < 0 ? nullptr : w.bodies[head[2]]);
        applyPatch(j, in.arrays.at(k++));
    }
    return w;
}

Blob runWorldStep(Blob& in) {
    std::size_t k = 0;
    World w = buildWorld(in, k);
    void* world = w.world;
    std::vector<void*>& bodies = w.bodies;
    reinterpret_cast<int (*)(void*, float)>(at(kWorldStep))(world, w.dt);
    Blob out;
    out.op = kOpWorldStep;
    for (void* b : bodies) out.arrays.push_back(makePatch(b, kBodyOut));
    return out;
}

// Kunos's objects (acs.pdb layouts and acs.exe's vtables).
constexpr std::uintptr_t kVtableRigidBodyODE = 0x1405009c0, kVtableSuspension = 0x1404ff870;
constexpr std::size_t kRigidBodyODESize = 0x48; // vfptr, id 0x8, geoms 0x10, core 0x28, collisionMeshes 0x30
constexpr std::uintptr_t kSuspensionStep = 0x1402c3390, kAntirollBarStep = 0x1402bb640;

Blob runComponents(Blob& in) {
    std::size_t k = 0;
    World w = buildWorld(in, k);
    // A RigidBodyODE per body: its vtable and the dxBody; vectors and core
    // stay zero (empty, unused by the methods the steps call).
    std::vector<std::vector<std::uint64_t>> wrappers;
    for (void* b : w.bodies) {
        std::vector<std::uint64_t> obj(kRigidBodyODESize / 8, 0);
        obj[0] = at(kVtableRigidBodyODE);
        obj[1] = reinterpret_cast<std::uint64_t>(b);
        wrappers.push_back(std::move(obj));
    }
    auto wrapper = [&wrappers](std::int32_t i) { return reinterpret_cast<std::uint64_t>(wrappers.at(i).data()); };
    const int nc = in.arrays.at(k++).value();
    struct Comp {
        std::int32_t kind, call, a, b, c;
        std::vector<std::uint64_t> obj; // 8-aligned storage
        std::size_t bytes;
    };
    std::vector<Comp> comps;
    for (int i = 0; i < nc; ++i) {
        const std::int32_t* h = in.arrays.at(k++).i();
        const Array& img = in.arrays.at(k++);
        Comp c{h[0], h[1], h[2], h[3], h[4], {}, img.raw.size() * 4};
        c.obj.assign((c.bytes + 7) / 8, 0);
        std::memcpy(c.obj.data(), img.raw.data(), c.bytes);
        comps.push_back(std::move(c));
    }
    auto bytes = [](Comp& c) { return reinterpret_cast<unsigned char*>(c.obj.data()); };
    auto put64 = [](unsigned char* p, std::size_t off, std::uint64_t v) { std::memcpy(p + off, &v, 8); };
    for (auto& c : comps) {
        if (c.kind == kCompSuspension) {
            put64(bytes(c), 0x0, at(kVtableSuspension));
            put64(bytes(c), 0x38, wrapper(c.a));
            put64(bytes(c), 0x40, wrapper(c.b));
        }
    }
    for (auto& c : comps) {
        if (c.kind == kCompAntirollBar) {
            put64(bytes(c), 0x0, wrapper(c.a));
            put64(bytes(c), 0x8, reinterpret_cast<std::uint64_t>(bytes(comps.at(c.b))));
            put64(bytes(c), 0x10, reinterpret_cast<std::uint64_t>(bytes(comps.at(c.c))));
        }
    }
    for (auto& c : comps) {
        if (!c.call) continue;
        const std::uintptr_t fn = c.kind == kCompSuspension ? kSuspensionStep : kAntirollBarStep;
        reinterpret_cast<void (*)(void*, float)>(at(fn))(bytes(c), w.dt);
    }
    Blob out;
    out.op = kOpComponents;
    for (void* b : w.bodies) out.arrays.push_back(makePatch(b, kBodyForces));
    for (auto& c : comps) {
        // Pointers back to zero, as our images have them.
        if (c.kind == kCompSuspension) {
            put64(bytes(c), 0x0, 0);
            put64(bytes(c), 0x38, 0);
            put64(bytes(c), 0x40, 0);
        } else {
            put64(bytes(c), 0x0, 0);
            put64(bytes(c), 0x8, 0);
            put64(bytes(c), 0x10, 0);
        }
        std::vector<std::uint8_t> v(bytes(c), bytes(c) + c.bytes);
        out.arrays.push_back(bytesArray(v));
    }
    return out;
}

constexpr std::uintptr_t kVtablePhysicsCore = 0x140500600;
constexpr std::size_t kPhysicsCoreSize = 0xa8, kPhysicsEngineCoreOffset = 0x190;
constexpr std::uintptr_t kSuspensionAttach = 0x1402c0fb0, kSuspensionSetSteerLengthOffset = 0x1402c3290;

Blob runSuspensionBuild(Blob& in) {
    std::size_t k = 0;
    World w = buildWorld(in, k);
    std::vector<std::vector<std::uint64_t>> wrappers;
    for (void* b : w.bodies) {
        std::vector<std::uint64_t> obj(kRigidBodyODESize / 8, 0);
        obj[0] = at(kVtableRigidBodyODE);
        obj[1] = reinterpret_cast<std::uint64_t>(b);
        wrappers.push_back(std::move(obj));
    }
    // A PhysicsCore with acs.exe's vtable and the world; a PhysicsEngine
    // that only needs its `core`.
    std::vector<std::uint64_t> core(kPhysicsCoreSize / 8, 0);
    core[0] = at(kVtablePhysicsCore);
    core[1] = reinterpret_cast<std::uint64_t>(w.world);
    std::vector<std::uint64_t> engine(0x400 / 8, 0);
    engine[kPhysicsEngineCoreOffset / 8] = reinterpret_cast<std::uint64_t>(core.data());

    const Array& img = in.arrays.at(k++);
    std::vector<std::uint64_t> obj(0x210 / 8, 0);
    std::memcpy(obj.data(), img.raw.data(), 0x210);
    auto* s = reinterpret_cast<unsigned char*>(obj.data());
    auto put64 = [s](std::size_t off, std::uint64_t v) { std::memcpy(s + off, &v, 8); };
    put64(0x0, at(kVtableSuspension));
    put64(0x38, reinterpret_cast<std::uint64_t>(wrappers.at(0).data()));
    put64(0x40, reinterpret_cast<std::uint64_t>(wrappers.at(1).data()));
    put64(0x1d0, reinterpret_cast<std::uint64_t>(engine.data()));

    reinterpret_cast<void (*)(void*)>(at(kSuspensionAttach))(s);
    std::memcpy(s + 0x1e0, s + 0x15c, 12); // baseCarSteerPosition = dataRelToBody.carSteer
    reinterpret_cast<void (*)(void*, float)>(at(kSuspensionSetSteerLengthOffset))(s, 0.0f);
    float baseCFM;
    std::memcpy(&baseCFM, s + 0x30, 4);
    for (int j = 0; j < 5; ++j) {
        std::uint64_t joint;
        std::memcpy(&joint, s + 0x68 + 8 * j, 8);
        auto vt = *reinterpret_cast<std::uint64_t*>(joint);
        reinterpret_cast<void (*)(void*, float, float)>(*reinterpret_cast<std::uint64_t*>(vt + 0x8))(
            reinterpret_cast<void*>(joint), 0.3f, baseCFM);
    }

    Blob out;
    out.op = kOpSuspensionBuild;
    for (void* b : w.bodies) out.arrays.push_back(makePatch(b, kBodyOut));
    std::vector<void*> jointIds;
    for (int j = 0; j < 5; ++j) {
        std::uint64_t joint;
        std::memcpy(&joint, s + 0x68 + 8 * j, 8);
        jointIds.push_back(*reinterpret_cast<void**>(joint + 8)); // DistanceJointODE: dxJoint* at +8
    }
    for (std::size_t off : {std::size_t{0x0}, std::size_t{0x38}, std::size_t{0x40}, std::size_t{0x58}, std::size_t{0x68},
                            std::size_t{0x70}, std::size_t{0x78}, std::size_t{0x80}, std::size_t{0x88}, std::size_t{0x90},
                            std::size_t{0x1d0}})
        put64(off, 0);
    out.arrays.push_back(bytesArray(std::vector<std::uint8_t>(s, s + 0x210)));
    for (void* j : jointIds) out.arrays.push_back(makePatch(j, kDBallIn));
    return out;
}

constexpr std::uintptr_t kCarUpdateBodyMass = 0x140276c70;
constexpr std::size_t kCarSize = 0x3ea0;

Blob runBodyMass(Blob& in) {
    std::size_t k = 0;
    World w = buildWorld(in, k);
    std::vector<std::vector<std::uint64_t>> wrappers;
    for (void* b : w.bodies) {
        std::vector<std::uint64_t> obj(kRigidBodyODESize / 8, 0);
        obj[0] = at(kVtableRigidBodyODE);
        obj[1] = reinterpret_cast<std::uint64_t>(b);
        wrappers.push_back(std::move(obj));
    }
    const float* f = in.arrays.at(k++).f();    // mass, bodyInertia, explicitInertia, fuelKG
    const Array& fuelWords = in.arrays.at(k++); // fuel as a double
    // Four Suspension objects: vtable and hub, for ISuspension::getMass.
    std::vector<std::vector<std::uint64_t>> susp;
    std::vector<std::uint64_t> suspPtrs;
    for (int i = 0; i < 4; ++i) {
        std::vector<std::uint64_t> obj(0x210 / 8, 0);
        obj[0] = at(kVtableSuspension);
        obj[0x40 / 8] = reinterpret_cast<std::uint64_t>(wrappers.at(2 + i).data());
        susp.push_back(std::move(obj));
        suspPtrs.push_back(reinterpret_cast<std::uint64_t>(susp.back().data()));
    }
    std::vector<std::uint64_t> engine(0x400 / 8, 0); // physicsTime (0x20) = 0
    std::vector<std::uint64_t> carObj(kCarSize / 8, 0);
    auto* car = reinterpret_cast<unsigned char*>(carObj.data());
    auto put64 = [car](std::size_t off, std::uint64_t v) { std::memcpy(car + off, &v, 8); };
    put64(0x118, reinterpret_cast<std::uint64_t>(wrappers.at(0).data()));
    put64(0x120, reinterpret_cast<std::uint64_t>(wrappers.at(1).data()));
    put64(0x138, reinterpret_cast<std::uint64_t>(engine.data()));
    std::memcpy(car + 0x1e0, &f[0], 4);
    const auto begin = reinterpret_cast<std::uint64_t>(suspPtrs.data());
    put64(0x2c88, begin);
    put64(0x2c90, begin + 4 * 8);
    put64(0x2c98, begin + 4 * 8);
    std::memcpy(car + 0x3d9c, &f[1], 12);
    std::memcpy(car + 0x3da8, &f[4], 12);
    std::memcpy(car + 0x3db8, fuelWords.raw.data(), 8);
    const double never = -100000000.0;
    std::memcpy(car + 0x3dd8, &never, 8);
    std::memcpy(car + 0x3e94, &f[7], 4);
    reinterpret_cast<void (*)(void*)>(at(kCarUpdateBodyMass))(car);
    Blob out;
    out.op = kOpBodyMass;
    out.arrays.push_back(makePatch(w.bodies.at(0), kBodyIn));
    out.arrays.push_back(makePatch(w.bodies.at(1), kBodyIn));
    return out;
}

// Op 7: SCTM::solve on an SCTM in acs.pdb's layout.
constexpr std::uintptr_t kVtableSCTM = 0x141416580;  // ??_7SCTM@@6B@
constexpr std::uintptr_t kVtableCurve = 0x1404be520; // ??_7Curve@@6B@
constexpr std::uintptr_t kVtableCubicSpline = 0x1404be510; // ??_7?$CubicSpline@MM@@6B@
constexpr std::uintptr_t kSctmSolve = 0x14044bc20;   // SCTM::solve(const TyreModelInput&) → TyreModelOutput

Blob runSctm(Blob& in) {
    std::vector<std::uint64_t> obj(0x1e8 / 8 + 1, 0);
    auto* s = reinterpret_cast<unsigned char*>(obj.data());
    auto put64 = [](unsigned char* p, std::uint64_t v) { std::memcpy(p, &v, 8); };
    put64(s, at(kVtableSCTM));
    std::memcpy(s + 0x8, in.arrays.at(0).raw.data(), 14 * 4);
    std::memcpy(s + 0x140, in.arrays.at(1).raw.data(), 2 * 4);
    std::memcpy(s + 0x1cc, in.arrays.at(2).raw.data(), 2 * 4);
    s[0x1c8] = in.arrays.at(3).value() != 0;
    // The three curves: references and values kept alive here; the vectors
    // are MSVC's {first, last, end}.
    std::vector<std::vector<float>> keep;
    const std::size_t curveAt[3] = {0x40, 0xc0, 0x148};
    for (int c = 0; c < 3; ++c) {
        unsigned char* cv = s + curveAt[c];
        put64(cv, at(kVtableCurve));
        for (int v = 0; v < 2; ++v) {
            const Array& a = in.arrays.at(4 + 2 * c + v);
            keep.emplace_back(a.raw.size());
            if (!a.raw.empty()) std::memcpy(keep.back().data(), a.raw.data(), a.raw.size() * 4);
            const auto first = keep.back().empty() ? 0 : reinterpret_cast<std::uint64_t>(keep.back().data());
            const auto last = first ? first + keep.back().size() * 4 : 0;
            put64(cv + 0x8 + 0x18 * v, first);
            put64(cv + 0x10 + 0x18 * v, last);
            put64(cv + 0x18 + 0x18 * v, last);
        }
        put64(cv + 0x40, at(kVtableCubicSpline)); // cSpline: vtable, empty elements, not ready (0x3c = 0)
    }
    unsigned char input[0x30] = {};
    std::memcpy(input, in.arrays.at(10).raw.data(), 11 * 4);
    input[0x2c] = in.arrays.at(11).value() != 0;
    float output[7] = {};
    using Solve = void* (*)(void*, void*, const void*);
    reinterpret_cast<Solve>(at(kSctmSolve))(s, output, input);
    Blob out;
    out.op = kOpSctm;
    out.arrays.push_back(Array::f32(output, 7));
    return out;
}

// Op 8: a ray against a track mesh with acs.exe's ODE (acs.pdb publics).
Blob runRaycastOp(Blob& in) {
    reinterpret_cast<int (*)(unsigned)>(at(kInitODE2))(0);
    reinterpret_cast<int (*)(unsigned)>(at(0x140340b90))(~0u); // dAllocateODEDataForThread(dAllocateMaskAll)
    RayApi api;
    api.dataCreate = reinterpret_cast<decltype(api.dataCreate)>(at(0x14034b1b0));      // dGeomTriMeshDataCreate
    api.buildSingle = reinterpret_cast<decltype(api.buildSingle)>(at(0x14034b170));    // dGeomTriMeshDataBuildSingle
    api.createTriMesh = reinterpret_cast<decltype(api.createTriMesh)>(at(0x14034b0f0)); // dCreateTriMesh
    api.createRay = reinterpret_cast<decltype(api.createRay)>(at(0x140345d20));        // dCreateRay
    api.setFirstContact = reinterpret_cast<decltype(api.setFirstContact)>(at(0x140345f40));
    api.setBackfaceCull = reinterpret_cast<decltype(api.setBackfaceCull)>(at(0x140345f20));
    api.setLength = reinterpret_cast<decltype(api.setLength)>(at(0x140345f60));
    api.set = reinterpret_cast<decltype(api.set)>(at(0x140345e50));                    // dGeomRaySet
    api.collide = reinterpret_cast<decltype(api.collide)>(at(0x140344120));            // dCollide
    return runRaycast(in, api);
}

} // namespace

int main(int argc, char** argv) {
    if (argc != 4) {
        std::fprintf(stderr, "usage: ode_oracle.exe <acs.exe> <case> <result>\n");
        return 2;
    }
    HMODULE m = LoadLibraryExW(widen(argv[1]).c_str(), nullptr, DONT_RESOLVE_DLL_REFERENCES);
    if (!m) {
        std::fprintf(stderr, "cannot map %s (error %lu)\n", argv[1], GetLastError());
        return 1;
    }
    g_base = reinterpret_cast<std::uintptr_t>(m);
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(g_base);
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(g_base + static_cast<std::uintptr_t>(dos->e_lfanew));
    if (nt->FileHeader.TimeDateStamp != kTimeDateStamp) {
        std::fprintf(stderr, "not acs.exe 1.16.4: PE timestamp %lu\n", static_cast<unsigned long>(nt->FileHeader.TimeDateStamp));
        return 1;
    }
    std::printf("acs.exe mapped at 0x%llx%s\n", static_cast<unsigned long long>(g_base),
                g_base == kImageBase ? "" : " (relocated by the loader)");
    const int crt = resolveImports("MSVCR120.dll"), kernel = resolveImports("KERNEL32.dll");
    if (crt <= 0 || kernel <= 0) {
        std::fprintf(stderr, "could not fill the MSVCR120/KERNEL32 imports\n");
        return 1;
    }
    std::printf("imports filled: MSVCR120.dll %d, KERNEL32.dll %d\n", crt, kernel);
    Blob in;
    if (!readBlob(argv[2], in)) {
        std::fprintf(stderr, "cannot read case %s\n", argv[2]);
        return 1;
    }
    Blob out;
    if (in.op == kOpLdlt) out = runLdlt(in);
    else if (in.op == kOpLcp) out = runLcp(in);
    else if (in.op == kOpWorldStep) out = runWorldStep(in);
    else if (in.op == kOpComponents) out = runComponents(in);
    else if (in.op == kOpSuspensionBuild) out = runSuspensionBuild(in);
    else if (in.op == kOpBodyMass) out = runBodyMass(in);
    else if (in.op == kOpSctm) out = runSctm(in);
    else if (in.op == kOpRaycast) out = runRaycastOp(in);
    else {
        std::fprintf(stderr, "unknown op %u\n", in.op);
        return 1;
    }
    if (!writeBlob(argv[3], out)) {
        std::fprintf(stderr, "cannot write %s\n", argv[3]);
        return 1;
    }
    std::printf("op %u: done\n", in.op);
    return 0;
}
