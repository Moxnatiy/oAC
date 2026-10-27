// ac_setup_probe.exe — on which physics step the session start's queued
// changes land in the running original: the fuel, the tyre compound, a
// tyre's static pressure, a suspension's static camber, each printed with
// PhysicsEngine::stepCounter when it changes.
//
//   ac_setup_probe.exe <seconds>
//
// Start it before acs.exe, in the CrossOver bottle. It only reads:
// OpenProcess with PROCESS_VM_READ | PROCESS_QUERY_INFORMATION,
// ReadProcessMemory — nothing is written and the SteamStub (.bind) is not
// touched (CLAUDE.md rule 17; the same permission as tools/ac_world_dump).
//
// Finding the car: writable memory is scanned for an 8-byte value equal to
// Car's vtable (acs.pdb ??_7Car@@6B@, 0x1404f6eb0, relocated by the module's
// base) whose Car::ksPhysics (+0x138) points at an object with
// PhysicsEngine's vtable (0x1404f5a88). Fields (acs.pdb): Car::fuel +0x3db8
// (double), requestedFuel +0x3dd0, tyres +0xb28 (Tyre 0x858 each:
// status +0x2e8 → TyreStatus::pressureStatic +0x5c; currentCompoundIndex
// +0x648), suspensions +0x2c88 (vector data → ISuspension* → staticCamber
// +0x18); PhysicsEngine::stepCounter +0x1a8, physicsTime +0x20.
//
// The game's physics runs on while this reads: a change seen between two
// reads is bracketed by their step counters (a catch-up loop runs several
// steps in one burst), and both are printed.

#include <windows.h>
#include <tlhelp32.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

namespace {

constexpr std::uintptr_t kImageBase = 0x140000000;
constexpr std::uintptr_t kVtCar = 0x1404f6eb0, kVtEngine = 0x1404f5a88;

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

// The first Car whose ksPhysics is a PhysicsEngine.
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
            if (engine && rd<std::uint64_t>(engine) == vtEngine)
                return reinterpret_cast<std::uintptr_t>(mbi.BaseAddress) + o;
        }
    }
    return 0;
}

struct State {
    std::uint32_t step;
    double fuel;
    float requestedFuel, pressure, camber;
    int compound;
    bool operator!=(const State& o) const {
        return std::memcmp(&fuel, &o.fuel, sizeof fuel) != 0 || std::memcmp(&requestedFuel, &o.requestedFuel, 4) != 0 ||
               std::memcmp(&pressure, &o.pressure, 4) != 0 || std::memcmp(&camber, &o.camber, 4) != 0 ||
               compound != o.compound;
    }
};

} // namespace

int main(int argc, char** argv) {
    const double seconds = argc > 1 ? std::atof(argv[1]) : 60.0;
    std::printf("waiting for acs.exe ...\n");
    DWORD pid = 0;
    while (!(pid = findProcess("acs.exe"))) Sleep(20);
    g_proc = OpenProcess(PROCESS_VM_READ | PROCESS_QUERY_INFORMATION, FALSE, pid);
    while (!(g_base = moduleBase(pid, "acs.exe"))) Sleep(20);
    std::uintptr_t car = 0;
    while (!(car = findCar())) Sleep(50);
    const std::uintptr_t engine = rd<std::uint64_t>(car + 0x138);
    const std::uintptr_t susp0 = rd<std::uint64_t>(rd<std::uint64_t>(car + 0x2c88));
    std::printf("car at %llx, engine at %llx, suspension 0 at %llx\n", static_cast<unsigned long long>(car),
                static_cast<unsigned long long>(engine), static_cast<unsigned long long>(susp0));
    auto sample = [&]() {
        State s;
        s.step = rd<std::uint32_t>(engine + 0x1a8);
        s.fuel = rd<double>(car + 0x3db8);
        s.requestedFuel = rd<float>(car + 0x3dd0);
        s.pressure = rd<float>(car + 0xb28 + 0x2e8 + 0x5c);
        s.compound = rd<int>(car + 0xb28 + 0x648);
        s.camber = rd<float>(susp0 + 0x18);
        return s;
    };
    auto print = [](const char* what, const State& a, const State& b) {
        std::printf("%-8s steps %u..%u: fuel %.6f req %.6f pressure %.6f compound %d camber %.9f\n", what, a.step, b.step,
                    b.fuel, static_cast<double>(b.requestedFuel), static_cast<double>(b.pressure), b.compound,
                    static_cast<double>(b.camber));
    };
    State prev = sample();
    print("start", prev, prev);
    const ULONGLONG end = GetTickCount64() + static_cast<ULONGLONG>(seconds * 1000.0);
    std::uint32_t lastStepPrinted = prev.step;
    while (GetTickCount64() < end) {
        const State s = sample();
        if (s != prev) print("change", prev, s);
        if (s.step >= 1 && lastStepPrinted == 0) {
            print("stepping", prev, s);
            lastStepPrinted = s.step;
        }
        prev = s;
    }
    print("end", prev, prev);
    return 0;
}
