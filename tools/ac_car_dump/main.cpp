// ac_car_dump.exe — the running original's Car object, as bytes: the Car
// (acs.pdb 0x3ea0 bytes; 0x3f00 read), its tyres inline, and its four
// suspensions (0x210 each), for a field-by-field comparison with ours
// (rest_probe --car-image, tools/ode_oracle/car_diff.py) — the fields ours
// does not hold, or holds differently, which the oracle's own images cannot
// show.
//
//   ac_car_dump.exe <out file>
//
// Run in the CrossOver bottle with acs.exe running. It only reads:
// OpenProcess with PROCESS_VM_READ | PROCESS_QUERY_INFORMATION,
// ReadProcessMemory — nothing is written and the SteamStub (.bind) is not
// touched (CLAUDE.md rule 17; the same permission as tools/ac_world_dump).
// The Car is found as tools/ac_setup_probe finds it: Car's vtable
// (0x1404f6eb0) with ksPhysics (+0x138) pointing at a PhysicsEngine
// (vtable 0x1404f5a88).
//
// File: "OACCAR01", u32 step before, u32 step after (PhysicsEngine::
// stepCounter +0x1a8 around the reads — equal when nothing stepped while
// reading), the Car's 0x3f00 bytes, then four times 0x210 bytes.

#include <windows.h>
#include <tlhelp32.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

namespace {

constexpr std::uintptr_t kImageBase = 0x140000000;
constexpr std::uintptr_t kVtCar = 0x1404f6eb0, kVtEngine = 0x1404f5a88;
constexpr std::size_t kCarBytes = 0x3f00, kSuspensionBytes = 0x210;

HANDLE g_proc = nullptr;
std::uintptr_t g_base = 0;

std::uintptr_t rel(std::uintptr_t va) { return g_base + (va - kImageBase); }

bool read(std::uintptr_t addr, void* out, std::size_t n) {
    SIZE_T got = 0;
    return ReadProcessMemory(g_proc, reinterpret_cast<LPCVOID>(addr), out, n, &got) && got == n;
}

template <class T> T rd(std::uintptr_t addr) {
    T v{};
    read(addr, &v, sizeof v);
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

std::uintptr_t findCar() {
    const std::uint64_t vtCar = rel(kVtCar), vtEngine = rel(kVtEngine);
    MEMORY_BASIC_INFORMATION mbi;
    std::vector<std::uint8_t> buf;
    for (std::uintptr_t a = 0x10000; VirtualQueryEx(g_proc, reinterpret_cast<LPCVOID>(a), &mbi, sizeof mbi) == sizeof mbi;
         a = reinterpret_cast<std::uintptr_t>(mbi.BaseAddress) + mbi.RegionSize) {
        if (mbi.State != MEM_COMMIT || !(mbi.Protect & (PAGE_READWRITE | PAGE_EXECUTE_READWRITE)) || (mbi.Protect & PAGE_GUARD))
            continue;
        buf.resize(mbi.RegionSize);
        SIZE_T got = 0;
        if (!ReadProcessMemory(g_proc, mbi.BaseAddress, buf.data(), mbi.RegionSize, &got)) continue;
        for (std::size_t o = 0; o + 0x140 <= got; o += 8) {
            std::uint64_t v;
            std::memcpy(&v, buf.data() + o, 8);
            if (v != vtCar) continue;
            std::uint64_t engine;
            std::memcpy(&engine, buf.data() + o + 0x138, 8);
            if (engine && rd<std::uint64_t>(engine) == vtEngine) return reinterpret_cast<std::uintptr_t>(mbi.BaseAddress) + o;
        }
    }
    return 0;
}

} // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::fprintf(stderr, "usage: ac_car_dump.exe <out file>\n");
        return 2;
    }
    const DWORD pid = findProcess("acs.exe");
    if (!pid) {
        std::fprintf(stderr, "acs.exe is not running\n");
        return 1;
    }
    g_proc = OpenProcess(PROCESS_VM_READ | PROCESS_QUERY_INFORMATION, FALSE, pid);
    g_base = moduleBase(pid, "acs.exe");
    const std::uintptr_t car = findCar();
    if (!car) {
        std::fprintf(stderr, "no Car found\n");
        return 1;
    }
    const std::uintptr_t engine = rd<std::uint64_t>(car + 0x138);
    const std::uintptr_t susp = rd<std::uint64_t>(car + 0x2c88);
    std::vector<std::uint8_t> carBytes(kCarBytes), suspBytes(4 * kSuspensionBytes);
    const std::uint32_t before = rd<std::uint32_t>(engine + 0x1a8);
    read(car, carBytes.data(), kCarBytes);
    for (int i = 0; i < 4; ++i) read(rd<std::uint64_t>(susp + 8 * i), suspBytes.data() + i * kSuspensionBytes, kSuspensionBytes);
    const std::uint32_t after = rd<std::uint32_t>(engine + 0x1a8);
    std::FILE* f = std::fopen(argv[1], "wb");
    if (!f) {
        std::fprintf(stderr, "cannot write %s\n", argv[1]);
        return 1;
    }
    std::fwrite("OACCAR01", 1, 8, f);
    std::fwrite(&before, 4, 1, f);
    std::fwrite(&after, 4, 1, f);
    std::fwrite(carBytes.data(), 1, carBytes.size(), f);
    std::fwrite(suspBytes.data(), 1, suspBytes.size(), f);
    std::fclose(f);
    std::printf("car at %llx, steps %u..%u -> %s\n", static_cast<unsigned long long>(car), before, after, argv[1]);
    return 0;
}
