// ac_pit_probe.exe — the running original's PitStop (acs.pdb 0x240): its
// state, pitPosition and the pit indicator's node (Model "PIT_INDICATOR":
// isActive, matrix, matrixWS) — where the original puts the indicator and
// whether it shows it (docs/functions/acs.md, "PitStop").
//
//   ac_pit_probe.exe
//
// Run in the CrossOver bottle with acs.exe running. It only reads
// (OpenProcess with PROCESS_VM_READ | PROCESS_QUERY_INFORMATION,
// ReadProcessMemory): nothing is written and the SteamStub (.bind) is not
// touched (CLAUDE.md rule 17; the permission of tools/ac_world_dump). The
// PitStop is found by its vtable (??_7PitStop@@6B@ 0x1404b7950) with `sim`
// (+0xd0) and `pitIndicator` (+0xd8) not null.

#include <windows.h>
#include <tlhelp32.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

namespace {

constexpr std::uintptr_t kImageBase = 0x140000000;
constexpr std::uintptr_t kVtPitStop = 0x1404b7950;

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

std::vector<std::uintptr_t> findObjects(std::uint64_t vt) {
    std::vector<std::uintptr_t> out;
    MEMORY_BASIC_INFORMATION mbi;
    std::vector<std::uint8_t> buf;
    for (std::uintptr_t a = 0x10000; VirtualQueryEx(g_proc, reinterpret_cast<LPCVOID>(a), &mbi, sizeof mbi) == sizeof mbi;
         a = reinterpret_cast<std::uintptr_t>(mbi.BaseAddress) + mbi.RegionSize) {
        if (mbi.State != MEM_COMMIT || !(mbi.Protect & (PAGE_READWRITE | PAGE_EXECUTE_READWRITE)) || (mbi.Protect & PAGE_GUARD))
            continue;
        buf.resize(mbi.RegionSize);
        SIZE_T got = 0;
        if (!ReadProcessMemory(g_proc, mbi.BaseAddress, buf.data(), mbi.RegionSize, &got)) continue;
        for (std::size_t o = 0; o + 0x240 <= got; o += 8) {
            std::uint64_t v;
            std::memcpy(&v, buf.data() + o, 8);
            if (v == vt) out.push_back(reinterpret_cast<std::uintptr_t>(mbi.BaseAddress) + o);
        }
    }
    return out;
}

void printMatrix(const char* label, std::uintptr_t at) {
    float m[16];
    read(at, m, sizeof m);
    std::printf("%s\n", label);
    for (int r = 0; r < 4; ++r)
        std::printf("  %.9g %.9g %.9g %.9g\n", static_cast<double>(m[4 * r]), static_cast<double>(m[4 * r + 1]),
                    static_cast<double>(m[4 * r + 2]), static_cast<double>(m[4 * r + 3]));
}

} // namespace

int main() {
    const DWORD pid = findProcess("acs.exe");
    if (!pid) {
        std::fprintf(stderr, "acs.exe is not running\n");
        return 1;
    }
    g_proc = OpenProcess(PROCESS_VM_READ | PROCESS_QUERY_INFORMATION, FALSE, pid);
    g_base = moduleBase(pid, "acs.exe");
    int found = 0;
    for (std::uintptr_t p : findObjects(rel(kVtPitStop))) {
        const std::uintptr_t sim = rd<std::uint64_t>(p + 0xd0);
        const std::uintptr_t model = rd<std::uint64_t>(p + 0xd8);
        if (!sim || !model) continue;
        ++found;
        float pos[3];
        read(p + 0xe0, pos, sizeof pos);
        std::printf("PitStop at %llx: state %d, pitPosition (%.9g %.9g %.9g), indicatorOnlyInPitline %d\n",
                    static_cast<unsigned long long>(p), rd<std::int32_t>(p + 0x120), static_cast<double>(pos[0]),
                    static_cast<double>(pos[1]), static_cast<double>(pos[2]), rd<std::uint8_t>(p + 0xc0));
        // Node (acs.pdb): matrix 0x8, matrixWS 0x48, nodes 0x90, isActive 0xd8.
        std::printf("indicator Model at %llx: isActive %d, children %lld\n", static_cast<unsigned long long>(model),
                    rd<std::uint8_t>(model + 0xd8),
                    static_cast<long long>((rd<std::uint64_t>(model + 0x98) - rd<std::uint64_t>(model + 0x90)) / 8));
        printMatrix("matrix", model + 0x8);
        printMatrix("matrixWS", model + 0x48);
    }
    if (!found) std::fprintf(stderr, "no PitStop found\n");
    return found ? 0 : 1;
}
