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

Blob runWorldStep(Blob& in) {
    reinterpret_cast<int (*)(unsigned)>(at(kInitODE2))(0);
    const float* wp = in.arrays.at(0).f();
    void* world = reinterpret_cast<void* (*)()>(at(kWorldCreate))();
    reinterpret_cast<void (*)(void*, float, float, float)>(at(kWorldSetGravity))(world, wp[0], wp[1], wp[2]);
    reinterpret_cast<void (*)(void*, float)>(at(kWorldSetERP))(world, wp[3]);
    reinterpret_cast<void (*)(void*, float)>(at(kWorldSetCFM))(world, wp[4]);
    const int nb = in.arrays.at(1).i()[0], nj = in.arrays.at(1).i()[1];
    std::vector<void*> bodies;
    std::size_t k = 2;
    for (int i = 0; i < nb; ++i) {
        void* b = reinterpret_cast<void* (*)(void*)>(at(kBodyCreate))(world);
        applyPatch(b, in.arrays.at(k++));
        bodies.push_back(b);
    }
    for (int i = 0; i < nj; ++i) {
        const std::int32_t* head = in.arrays.at(k++).i();
        const std::uintptr_t create = head[0] == kTypeDBall ? kJointCreateDBall : kJointCreateFixed;
        void* j = reinterpret_cast<void* (*)(void*, void*)>(at(create))(world, nullptr);
        reinterpret_cast<void (*)(void*, void*, void*)>(at(kJointAttach))(j, head[1] < 0 ? nullptr : bodies[head[1]],
                                                                         head[2] < 0 ? nullptr : bodies[head[2]]);
        applyPatch(j, in.arrays.at(k++));
    }
    reinterpret_cast<int (*)(void*, float)>(at(kWorldStep))(world, wp[5]);
    Blob out;
    out.op = kOpWorldStep;
    for (void* b : bodies) out.arrays.push_back(makePatch(b, kBodyOut));
    return out;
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
