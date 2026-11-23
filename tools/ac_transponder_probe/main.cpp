// ac_transponder_probe.exe — the running original's lap timer, read live:
// car 0's TimeTransponder with PhysicsEngine::stepCounter and the physics
// page's packetId, so a timing line's crossing is pinned to its physics step
// (docs/research/06-driven-case.md, "Lap timing").
//
//   ac_transponder_probe.exe <seconds>
//
// Start it while acs.exe runs (or before), in the CrossOver bottle. It only
// reads: OpenProcess with PROCESS_VM_READ | PROCESS_QUERY_INFORMATION,
// ReadProcessMemory, and the physics page mapped read-only — nothing is
// written and the SteamStub (.bind) is not touched (CLAUDE.md rule 17; the
// same permission as tools/ac_setup_probe).
//
// Fields (acs.pdb): Car::transponder +0x1f8 → TimeTransponder {t +0x0,
// lastLap +0x4, bestLap +0x8, lapCount +0xc, status +0x18 (vector of
// TimeLineStatus 0xc: isValid +0x0, lastResponse +0x4, lastTime +0x8),
// cuts +0x84}; Car::ksPhysics +0x138 → PhysicsEngine::stepCounter +0x1a8.
// The car is found as in ac_setup_probe (Car's vtable 0x1404f6eb0 whose
// ksPhysics has PhysicsEngine's vtable 0x1404f5a88).
//
// Output:
//   clock <step> <t> <packet> physicsTime <ms> at <step'> startTimeMS <ms>
//                               every 0.5 s, from a read whose step counter
//                               was the same before and after: t = 3·(step − c);
//                               the engine's clock with the step it was read at,
//                               and the race's start (RaceManager::startRace's)
//   change <step0>..<step1> <packet0>..<packet1>: t, lastLap, lapCount, cuts,
//                               then each line's isValid/lastResponse/lastTime
//                               — whenever any of them except t changes, or t
//                               goes back.
//   loc <step> <currentIndex> <normalizedPos bits> <offset bits> <isOutsideLimits>
//                               Car::splineLocator, once per step seen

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
constexpr std::uintptr_t kTransponder = 0x1f8, kKsPhysics = 0x138, kStepCounter = 0x1a8;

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
            std::memcpy(&engine, buf.data() + o + kKsPhysics, 8);
            if (engine && rd<std::uint64_t>(engine) == vtEngine)
                return reinterpret_cast<std::uintptr_t>(mbi.BaseAddress) + o;
        }
    }
    return 0;
}

struct LineStatus {
    std::uint8_t isValid;
    std::int32_t lastResponse;
    std::uint32_t lastTime;
};

struct State {
    std::uint32_t t = 0, lastLap = 0, lapCount = 0;
    std::int32_t cuts = 0;
    std::vector<LineStatus> lines;
    bool sameExceptT(const State& o) const {
        if (lastLap != o.lastLap || lapCount != o.lapCount || cuts != o.cuts || lines.size() != o.lines.size()) return false;
        for (std::size_t i = 0; i < lines.size(); ++i)
            if (lines[i].isValid != o.lines[i].isValid || lines[i].lastResponse != o.lines[i].lastResponse ||
                lines[i].lastTime != o.lines[i].lastTime)
                return false;
        return true;
    }
};

} // namespace

int main(int argc, char** argv) {
    const double seconds = argc > 1 ? std::atof(argv[1]) : 60.0;
    std::printf("waiting for acs.exe ...\n");
    std::fflush(stdout);
    DWORD pid = 0;
    while (!(pid = findProcess("acs.exe"))) Sleep(20);
    g_proc = OpenProcess(PROCESS_VM_READ | PROCESS_QUERY_INFORMATION, FALSE, pid);
    while (!(g_base = moduleBase(pid, "acs.exe"))) Sleep(20);
    std::uintptr_t car = 0;
    while (!(car = findCar())) Sleep(50);
    const std::uintptr_t engine = rd<std::uint64_t>(car + kKsPhysics);
    const std::uintptr_t tt = car + kTransponder;
    // The physics page (SharedMemoryWriter), read-only; packetId at +0.
    HANDLE map = nullptr;
    while (!(map = OpenFileMappingW(FILE_MAP_READ, FALSE, L"Local\\acpmf_physics"))) Sleep(50);
    const auto* page = static_cast<const volatile std::int32_t*>(MapViewOfFile(map, FILE_MAP_READ, 0, 0, 4));
    std::printf("car at %llx, engine at %llx\n", static_cast<unsigned long long>(car),
                static_cast<unsigned long long>(engine));

    auto sample = [&](std::uint32_t& step0, std::uint32_t& step1, std::int32_t& p0, std::int32_t& p1) {
        State s;
        p0 = *page;
        step0 = rd<std::uint32_t>(engine + kStepCounter);
        s.t = rd<std::uint32_t>(tt + 0x0);
        s.lastLap = rd<std::uint32_t>(tt + 0x4);
        s.lapCount = rd<std::uint32_t>(tt + 0xc);
        s.cuts = rd<std::int32_t>(tt + 0x84);
        const auto begin = rd<std::uint64_t>(tt + 0x18), end = rd<std::uint64_t>(tt + 0x20);
        const std::size_t n = end > begin && end - begin <= 0xc * 16 ? (end - begin) / 0xc : 0;
        for (std::size_t i = 0; i < n; ++i) {
            const std::uintptr_t e = begin + i * 0xc;
            s.lines.push_back({rd<std::uint8_t>(e), rd<std::int32_t>(e + 4), rd<std::uint32_t>(e + 8)});
        }
        step1 = rd<std::uint32_t>(engine + kStepCounter);
        p1 = *page;
        return s;
    };
    auto print = [](const char* what, std::uint32_t s0, std::uint32_t s1, std::int32_t p0, std::int32_t p1, const State& s) {
        std::printf("%s %u..%u %d..%d: t %u lastLap %u lapCount %u cuts %d", what, s0, s1, p0, p1, s.t, s.lastLap,
                    s.lapCount, s.cuts);
        for (const auto& l : s.lines) std::printf(" | %u %d %u", l.isValid, l.lastResponse, l.lastTime);
        std::printf("\n");
        std::fflush(stdout);
    };

    std::uint32_t s0, s1;
    std::int32_t p0, p1;
    State prev = sample(s0, s1, p0, p1);
    print("start", s0, s1, p0, p1, prev);
    const ULONGLONG endAt = GetTickCount64() + static_cast<ULONGLONG>(seconds * 1000.0);
    ULONGLONG nextClock = 0;
    std::uint32_t lastLocStep = 0;
    while (GetTickCount64() < endAt) {
        const State s = sample(s0, s1, p0, p1);
        if (!s.sameExceptT(prev) || s.t < prev.t) print("change", s0, s1, p0, p1, s);
        // Car::splineLocator (+0x3e38): currentIndex +0x10, normalizedPos
        // +0x20, offset +0x24, isOutsideLimits +0x28 — once per step seen,
        // from a read bracketed by one step counter (the locator may still
        // hold the step before's values: SplineLocator::step runs inside
        // the step the counter already names). Floats as their bits.
        {
            const std::uint32_t a = rd<std::uint32_t>(engine + kStepCounter);
            const std::uintptr_t loc = car + 0x3e38;
            const auto index = rd<std::int32_t>(loc + 0x10);
            const auto npos = rd<std::uint32_t>(loc + 0x20);
            const auto offset = rd<std::uint32_t>(loc + 0x24);
            const auto outside = rd<std::uint8_t>(loc + 0x28);
            const std::uint32_t b = rd<std::uint32_t>(engine + kStepCounter);
            if (a == b && a != lastLocStep) {
                std::printf("loc %u %d %08x %08x %u\n", a, index, npos, offset, outside);
                lastLocStep = a;
            }
        }
        if (GetTickCount64() >= nextClock && s0 == s1) {
            // PhysicsEngine::physicsTime (+0x20) and sessionInfo.startTimeMS
            // (+0x170 + 0x8), both double ms; read after the step check, so
            // they may be one step newer than s0.
            const double physicsTime = rd<double>(engine + 0x20);
            const double startTimeMS = rd<double>(engine + 0x178);
            const std::uint32_t s2 = rd<std::uint32_t>(engine + kStepCounter);
            std::printf("clock %u %u %d physicsTime %.17g at %u startTimeMS %.17g\n", s0, s.t, p0, physicsTime, s2,
                        startTimeMS);
            std::fflush(stdout);
            nextClock = GetTickCount64() + 500;
        }
        prev = s;
        // A busy loop took the bottle's CPU from the loggers (lap_case7, 8:
        // 36–37 packets lost by both, against 11–17 without the locator
        // reads); a 1 ms sleep still sees most 3 ms steps.
        Sleep(1);
    }
    print("end", s0, s1, p0, p1, prev);
    return 0;
}
