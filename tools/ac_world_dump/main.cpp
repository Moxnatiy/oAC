// ac_world_dump.exe — the running original's ODE world as an op-3 case
// (tools/ode_oracle/oracle_case.h), read from acs.exe's memory.
//
//   ac_world_dump.exe <out.case> [--summary]
//
// Run in the CrossOver bottle next to the game. It only reads: OpenProcess
// with PROCESS_VM_READ | PROCESS_QUERY_INFORMATION, ReadProcessMemory —
// nothing is written to the game and the SteamStub (.bind) is not touched
// (CLAUDE.md rule 17; allowed by the maintainer 2026-10-22).
//
// Finding the world: acs.pdb has no global leading to the physics, so the
// game's writable memory is scanned for 8-byte-aligned values equal to
// dxBody's vtable (acs.pdb ??_7dxBody@@6B@, 0x140512760, relocated by the
// module's actual base); a hit whose dObject::world (+0x8) points at an
// object with dxWorld's vtable (0x140512cb8) gives the world. Then its lists:
// dxWorld::firstbody +0x20, firstjoint +0x28, dObject::next +0x10 — newest
// first, so reversed for creation order. Field layouts as in our build (the
// same ODE 0.13.1; checked against acs.exe's code, oracle_case.h).
//
// The game runs on while this reads: a body moving between two reads gives
// a torn record. At rest the car sleeps (its body is stopped every step), so
// a dump taken then is quasi-static; the world is read twice and every
// record that differs between the reads is reported.

#include "../ode_oracle/oracle_case.h"

#include <windows.h>
#include <tlhelp32.h>

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace oac::oracle;

namespace {

constexpr std::uintptr_t kImageBase = 0x140000000;
// acs.pdb vtables.
constexpr std::uintptr_t kVtBody = 0x140512760, kVtWorld = 0x140512cb8, kVtDBall = 0x140512920, kVtFixed = 0x1405128e0,
                         kVtContact = 0x140512d50, kVtBall = 0x140512830, kVtSlider = 0x140512898;
// dJointType (common.h).
constexpr int kTypeBall = 1, kTypeSlider = 3, kTypeContact = 4, kTypeFixed = 7, kTypeDBall = 15;

HANDLE g_proc = nullptr;
std::uintptr_t g_base = 0;

std::uintptr_t rel(std::uintptr_t va) { return g_base + (va - kImageBase); }

bool read(std::uintptr_t addr, void* out, std::size_t n) {
    SIZE_T got = 0;
    return ReadProcessMemory(g_proc, reinterpret_cast<LPCVOID>(addr), out, n, &got) && got == n;
}

std::uint64_t q(std::uintptr_t addr) {
    std::uint64_t v = 0;
    read(addr, &v, 8);
    return v;
}

DWORD findProcess(const char* exe) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    PROCESSENTRY32 e{};
    e.dwSize = sizeof e;
    DWORD pid = 0;
    for (BOOL ok = Process32First(snap, &e); ok; ok = Process32Next(snap, &e))
        if (_stricmp(e.szExeFile, exe) == 0) pid = e.th32ProcessID;
    CloseHandle(snap);
    return pid;
}

std::uintptr_t moduleBase(DWORD pid, const char* name) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
    MODULEENTRY32 m{};
    m.dwSize = sizeof m;
    std::uintptr_t base = 0;
    for (BOOL ok = Module32First(snap, &m); ok; ok = Module32Next(snap, &m))
        if (_stricmp(m.szModule, name) == 0) base = reinterpret_cast<std::uintptr_t>(m.modBaseAddr);
    CloseHandle(snap);
    return base;
}

// The first dxWorld reached from a dxBody found in writable memory.
std::uintptr_t findWorld() {
    const std::uint64_t vtBody = rel(kVtBody), vtWorld = rel(kVtWorld);
    MEMORY_BASIC_INFORMATION mbi;
    std::vector<std::uint8_t> buf;
    for (std::uintptr_t a = 0x10000; VirtualQueryEx(g_proc, reinterpret_cast<LPCVOID>(a), &mbi, sizeof mbi) == sizeof mbi;
         a = reinterpret_cast<std::uintptr_t>(mbi.BaseAddress) + mbi.RegionSize) {
        if (mbi.State != MEM_COMMIT || !(mbi.Protect & (PAGE_READWRITE | PAGE_EXECUTE_READWRITE)) || (mbi.Protect & PAGE_GUARD))
            continue;
        buf.resize(mbi.RegionSize);
        SIZE_T got = 0;
        if (!ReadProcessMemory(g_proc, mbi.BaseAddress, buf.data(), mbi.RegionSize, &got)) continue;
        for (std::size_t o = 0; o + 16 <= got; o += 8) {
            std::uint64_t v;
            std::memcpy(&v, buf.data() + o, 8);
            if (v != vtBody) continue;
            std::uint64_t world;
            std::memcpy(&world, buf.data() + o + 8, 8);
            if (world && q(world) == vtWorld) return static_cast<std::uintptr_t>(world);
        }
    }
    return 0;
}

std::vector<std::uintptr_t> list(std::uintptr_t first) {
    std::vector<std::uintptr_t> v;
    for (std::uintptr_t p = first; p && v.size() < 100000; p = q(p + 0x10)) v.push_back(p);
    return {v.rbegin(), v.rend()}; // creation order
}

struct Snapshot {
    std::vector<std::uintptr_t> bodies, joints;
    std::vector<std::vector<std::uint8_t>> bodyBytes, jointBytes;
    std::vector<int> jointTypes;
};

int typeOf(std::uint64_t vt) {
    if (vt == rel(kVtDBall)) return kTypeDBall;
    if (vt == rel(kVtFixed)) return kTypeFixed;
    if (vt == rel(kVtContact)) return kTypeContact;
    if (vt == rel(kVtBall)) return kTypeBall;
    if (vt == rel(kVtSlider)) return kTypeSlider;
    return -1;
}

Snapshot snapshot(std::uintptr_t world) {
    Snapshot s;
    s.bodies = list(q(world + 0x20));
    s.joints = list(q(world + 0x28));
    for (auto b : s.bodies) {
        std::vector<std::uint8_t> bytes(0x1b8);
        read(b, bytes.data(), bytes.size());
        s.bodyBytes.push_back(std::move(bytes));
    }
    for (auto j : s.joints) {
        std::vector<std::uint8_t> bytes(0x200);
        read(j, bytes.data(), bytes.size());
        s.jointTypes.push_back(typeOf(q(j)));
        s.jointBytes.push_back(std::move(bytes));
    }
    return s;
}

float f32(const std::vector<std::uint8_t>& b, std::size_t off) {
    float v;
    std::memcpy(&v, b.data() + off, 4);
    return v;
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::fprintf(stderr, "usage: ac_world_dump.exe <out.case> [--summary]\n");
        return 2;
    }
    const DWORD pid = findProcess("acs.exe");
    if (!pid) {
        std::fprintf(stderr, "acs.exe is not running\n");
        return 1;
    }
    g_proc = OpenProcess(PROCESS_VM_READ | PROCESS_QUERY_INFORMATION, FALSE, pid);
    if (!g_proc) {
        std::fprintf(stderr, "cannot open acs.exe for reading (error %lu)\n", GetLastError());
        return 1;
    }
    g_base = moduleBase(pid, "acs.exe");
    std::printf("acs.exe pid %lu, base 0x%llx\n", pid, static_cast<unsigned long long>(g_base));
    if (!g_base) return 1;
    const std::uintptr_t world = findWorld();
    if (!world) {
        std::fprintf(stderr, "no dxWorld found\n");
        return 1;
    }
    float wp[5];
    read(world + 0x38, wp, 12);
    read(world + 0x48, wp + 3, 8);
    const Snapshot a = snapshot(world), b = snapshot(world);
    std::printf("world 0x%llx: gravity (%g, %g, %g), erp %g, cfm %g; %zu bodies, %zu joints\n",
                static_cast<unsigned long long>(world), wp[0], wp[1], wp[2], wp[3], wp[4], a.bodies.size(), a.joints.size());
    if (a.bodies != b.bodies || a.joints != b.joints) std::printf("WARNING: the lists changed between the two reads\n");
    for (std::size_t i = 0; i < a.bodyBytes.size() && i < b.bodyBytes.size(); ++i)
        if (a.bodyBytes[i] != b.bodyBytes[i]) std::printf("note: body %zu changed between the two reads (torn or moving)\n", i);
    for (std::size_t i = 0; i < a.jointBytes.size() && i < b.jointBytes.size(); ++i)
        if (a.jointBytes[i] != b.jointBytes[i]) std::printf("note: joint %zu changed between the two reads\n", i);

    // The case: op 3's format, bodies and joints in creation order.
    Blob out;
    out.op = kOpWorldStep;
    const float world6[6] = {wp[0], wp[1], wp[2], wp[3], wp[4], 0.003f};
    out.arrays.push_back(Array::f32(world6, 6));
    int nj = 0, skipped = 0;
    for (int t : a.jointTypes) (t == kTypeDBall || t == kTypeFixed) ? ++nj : ++skipped;
    const std::int32_t counts[2] = {static_cast<std::int32_t>(a.bodies.size()), nj};
    out.arrays.push_back(Array::i32(counts, 2));
    for (const auto& bytes : a.bodyBytes) out.arrays.push_back(makePatch(bytes.data(), kBodyIn));
    auto index = [&a](std::uint64_t body) -> std::int32_t {
        for (std::size_t i = 0; i < a.bodies.size(); ++i)
            if (a.bodies[i] == body) return static_cast<std::int32_t>(i);
        return -1;
    };
    for (std::size_t i = 0; i < a.joints.size(); ++i) {
        const int t = a.jointTypes[i];
        std::uint64_t b0, b1;
        std::memcpy(&b0, a.jointBytes[i].data() + 0x40, 8); // node[0].body
        std::memcpy(&b1, a.jointBytes[i].data() + 0x58, 8); // node[1].body
        if (argc > 2) std::printf("joint %zu type %d bodies %d %d\n", i, t, index(b0), index(b1));
        if (t != kTypeDBall && t != kTypeFixed) continue;
        const std::int32_t head[3] = {t, index(b0), index(b1)};
        out.arrays.push_back(Array::i32(head, 3));
        out.arrays.push_back(t == kTypeDBall ? makePatch(a.jointBytes[i].data(), kDBallIn) : makePatch(a.jointBytes[i].data(), kFixedIn));
    }
    if (skipped) std::printf("WARNING: %d joint(s) of other types (contacts?) not in the case\n", skipped);
    if (argc > 2) {
        for (std::size_t i = 0; i < a.bodyBytes.size(); ++i)
            std::printf("body %zu mass %g pos (%g, %g, %g) lvel (%g, %g, %g)\n", i, f32(a.bodyBytes[i], 0x48), f32(a.bodyBytes[i], 0xc0),
                        f32(a.bodyBytes[i], 0xc4), f32(a.bodyBytes[i], 0xc8), f32(a.bodyBytes[i], 0x110), f32(a.bodyBytes[i], 0x114),
                        f32(a.bodyBytes[i], 0x118));
    }
    if (!writeBlob(argv[1], out)) {
        std::fprintf(stderr, "cannot write %s\n", argv[1]);
        return 1;
    }
    std::printf("-> %s\n", argv[1]);
    return 0;
}
