// ac_camera_probe.exe — the running original's scene camera (Sim::
// sceneCamera, a CameraForward) at the frame its own F8 screenshot saves,
// so that openasetto can draw the same view (`--camera <file>`) and the
// two frames compare pixel by pixel (docs/research/01-running-the-original.md,
// "The scene camera of a shot").
//
//   ac_camera_probe.exe <out camera file>
//
// Run in the CrossOver bottle with acs.exe in a session. It only reads the
// game's memory (OpenProcess with PROCESS_VM_READ |
// PROCESS_QUERY_INFORMATION, ReadProcessMemory) and posts F8 to its window
// as tools/ac_key does; nothing is written and the SteamStub (.bind) is not
// touched (CLAUDE.md rule 17).
//
// What a shot is (acs.exe): Sim::onKeyDown's F8 → ScreenCapturer::takeScreen
// (0x140163470) sets readyToCapture (+0xb8). Its evOnEndFrame handler
// (lambda 0x140162b60, added on Game +0x1c8) counts frameSkip (+0x58) while
// readyToCapture is set; when the count passes 2 it zeroes it, flashTime =
// 1, saveScreen (kglSaveScreenCapture: the back buffer of the frame just
// drawn), readyToCapture = false. So the shot is the frame drawn while
// frameSkip was 2, from the matrix the camera had then; the camera of the
// next frame is set only after that end of frame.
//
// The probe samples (readyToCapture, frameSkip, the camera, readyToCapture,
// frameSkip) as fast as it can; a sample counts when both reads of the flag
// and the count agree. The camera of the shot is the last sample taken
// with frameSkip == 2: either it or the frame-2 matrix before the update,
// so the number of distinct matrices seen with frameSkip == 2 is printed —
// 2 means the last one is the shot's for certain.
//
// Layouts (acs.pdb): ScreenCapturer (vtable 0x1404d1cf8) sim +0x60; Sim
// sceneCamera +0x238; Camera fov +0x8, matrix +0xc, nearPlane +0x70,
// farPlane +0x74, aspectRatio +0x1a8; CameraShadowMapped shadowMapSettings
// (vector<ShadowMapSettings{nearSplit, farSplit, height}>) +0x210.

#include <windows.h>
#include <tlhelp32.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace {

constexpr std::uintptr_t kImageBase = 0x140000000;
constexpr std::uintptr_t kVtScreenCapturer = 0x1404d1cf8;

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

std::vector<std::uintptr_t> findObjects(std::uint64_t vt, std::size_t size) {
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
        for (std::size_t o = 0; o + size <= got; o += 8) {
            std::uint64_t v;
            std::memcpy(&v, buf.data() + o, 8);
            if (v == vt) out.push_back(reinterpret_cast<std::uintptr_t>(mbi.BaseAddress) + o);
        }
    }
    return out;
}

HWND g_window = nullptr;

BOOL CALLBACK visit(HWND w, LPARAM pid) {
    if (!IsWindowVisible(w)) return TRUE;
    DWORD p = 0;
    GetWindowThreadProcessId(w, &p);
    if (p != static_cast<DWORD>(pid)) return TRUE;
    g_window = w;
    return FALSE;
}

struct CameraState {
    float fov = 0, matrix[16] = {}, nearPlane = 0, farPlane = 0, aspectRatio = 0;
    float splits[4] = {};
    int splitCount = 0;
    // Read in the same sample: PhysicsEngine::stepCounter and car 0's
    // CarAvatar physicsState.worldMatrix (what the frame draws the car by).
    std::uint32_t step = 0;
    float carWorld[16] = {};
};

std::uintptr_t g_engine = 0, g_car = 0;

bool readCamera(std::uintptr_t cam, CameraState& c) {
    if (g_engine) c.step = rd<std::uint32_t>(g_engine + 0x1a8);
    if (g_car) read(g_car + 0x268 + 0x4, c.carWorld, 64);
    if (!read(cam + 0x8, &c.fov, 4) || !read(cam + 0xc, c.matrix, 64) || !read(cam + 0x70, &c.nearPlane, 4) ||
        !read(cam + 0x74, &c.farPlane, 4) || !read(cam + 0x1a8, &c.aspectRatio, 4))
        return false;
    const std::uintptr_t first = rd<std::uint64_t>(cam + 0x210), last = rd<std::uint64_t>(cam + 0x218);
    c.splitCount = first && last > first ? static_cast<int>((last - first) / 12) : 0;
    for (int i = 0; i < c.splitCount && i < 4; ++i) c.splits[i] = rd<float>(first + 12 * i + 4); // farSplit
    return true;
}

} // namespace

// --watch <seconds>: from the game's start, the scene camera's matrix history
// — every CameraForward (vtable 0x1404ed0a8) found, then each change of its
// matrix (+0xc) printed with the milliseconds since the probe started. What
// the camera holds when Sim::onPostLoad draws the static cube map is the
// value before the first change after loading (nothing but the camera
// modes' updates writes it; ACCameraManager::setMode does not).
int watch(double seconds) {
    DWORD pid = 0;
    const DWORD t0 = GetTickCount();
    while (!(pid = findProcess("acs.exe"))) {
        if (GetTickCount() - t0 > 60000) return 1;
        Sleep(50);
    }
    g_proc = OpenProcess(PROCESS_VM_READ | PROCESS_QUERY_INFORMATION, FALSE, pid);
    while (!(g_base = moduleBase(pid, "acs.exe"))) Sleep(50);
    std::vector<std::uintptr_t> cams;
    while (cams.empty()) {
        if (GetTickCount() - t0 > 120000) return 1;
        cams = findObjects(rel(0x1404ed0a8), 0x210);
        if (cams.empty()) Sleep(100);
    }
    for (std::uintptr_t c : cams) std::printf("%lu ms: CameraForward at %llx\n", GetTickCount() - t0, static_cast<unsigned long long>(c));
    std::vector<std::vector<float>> last(cams.size());
    // Beside it, GraphicsManager::lightingSettings (Camera +0x1c8 graphics →
    // +0x74, LightingSettings 0xb4 bytes: 45 floats in acs.pdb's order) —
    // the lighting the static cube map is drawn with is the value held
    // before the first frame's update.
    std::vector<float> lastLighting;
    while (GetTickCount() - t0 < seconds * 1000.0) {
        if (const std::uintptr_t graphics = rd<std::uint64_t>(cams[0] + 0x1c8)) {
            std::vector<float> l(45);
            if (read(graphics + 0x74, l.data(), 45 * 4) && l != lastLighting) {
                lastLighting = l;
                std::printf("%lu ms: lightingSettings", GetTickCount() - t0);
                for (float v : l) std::printf(" %.9g", static_cast<double>(v));
                std::printf("\n");
            }
        }
        for (std::size_t i = 0; i < cams.size(); ++i) {
            std::vector<float> m(16);
            if (!read(cams[i] + 0xc, m.data(), 64)) continue;
            if (m == last[i]) continue;
            last[i] = m;
            std::printf("%lu ms: camera %zu matrix", GetTickCount() - t0, i);
            for (float v : m) std::printf(" %.9g", static_cast<double>(v));
            std::printf("\n");
        }
        Sleep(0);
    }
    return 0;
}

int main(int argc, char** argv) {
    if (argc == 3 && std::strcmp(argv[1], "--watch") == 0) return watch(std::atof(argv[2]));
    if (argc != 2) {
        std::fprintf(stderr, "usage: ac_camera_probe <out camera file> | --watch <seconds>\n");
        return 2;
    }
    const DWORD pid = findProcess("acs.exe");
    if (!pid) {
        std::fprintf(stderr, "acs.exe is not running\n");
        return 1;
    }
    g_proc = OpenProcess(PROCESS_VM_READ | PROCESS_QUERY_INFORMATION, FALSE, pid);
    g_base = moduleBase(pid, "acs.exe");
    std::uintptr_t sc = 0, cam = 0;
    for (std::uintptr_t p : findObjects(rel(kVtScreenCapturer), 0xc0)) {
        const std::uintptr_t sim = rd<std::uint64_t>(p + 0x60);
        const std::uintptr_t c = sim ? rd<std::uint64_t>(sim + 0x238) : 0;
        if (c) {
            sc = p;
            cam = c;
        }
    }
    if (!cam) {
        std::fprintf(stderr, "no ScreenCapturer with a Sim's scene camera\n");
        return 1;
    }
    // PhysicsEngine (vtable 0x1404f5a88): stepCounter +0x1a8 — the physics
    // step the shot's frame shows is at most the one read with it.
    for (std::uintptr_t p : findObjects(rel(0x1404f5a88), 0x1b0)) {
        if (rd<std::uint32_t>(p + 0x1a8) > 0) g_engine = p;
    }
    {
        const std::uintptr_t sim = rd<std::uint64_t>(sc + 0x60);
        g_car = rd<std::uint64_t>(rd<std::uint64_t>(sim + 0x208)); // Sim::cars[0]
    }
    EnumWindows(visit, static_cast<LPARAM>(pid));
    if (!g_window) {
        std::fprintf(stderr, "no acs.exe window\n");
        return 1;
    }
    const UINT scan = MapVirtualKeyW(0x77, MAPVK_VK_TO_VSC);
    PostMessageW(g_window, WM_KEYDOWN, 0x77, 1 | (scan << 16));
    CameraState last{}, prev{};
    int distinct = 0, samples = 0, maxSkip = -1;
    bool seenReady = false, haveLast = false;
    const DWORD t0 = GetTickCount();
    bool keyUp = false;
    while (GetTickCount() - t0 < 5000) {
        if (!keyUp && GetTickCount() - t0 > 50) {
            PostMessageW(g_window, WM_KEYUP, 0x77, 1 | (scan << 16) | (1u << 30) | (1u << 31));
            keyUp = true;
        }
        const std::uint8_t r0 = rd<std::uint8_t>(sc + 0xb8);
        const std::uint32_t s0 = rd<std::uint32_t>(sc + 0x58);
        CameraState c;
        if (!readCamera(cam, c)) continue;
        const std::uint8_t r1 = rd<std::uint8_t>(sc + 0xb8);
        const std::uint32_t s1 = rd<std::uint32_t>(sc + 0x58);
        if (r0 != r1 || s0 != s1) continue;
        if (r0) {
            static float shown[16];
            static bool any = false;
            if (!any || std::memcmp(c.matrix, shown, 64) != 0) {
                std::printf("frameSkip %u: position %.9g %.9g %.9g forward-row %.9g %.9g %.9g\n", s0,
                            static_cast<double>(c.matrix[12]), static_cast<double>(c.matrix[13]),
                            static_cast<double>(c.matrix[14]), static_cast<double>(c.matrix[8]),
                            static_cast<double>(c.matrix[9]), static_cast<double>(c.matrix[10]));
                std::memcpy(shown, c.matrix, 64);
                any = true;
            }
            seenReady = true;
            if (static_cast<int>(s0) > maxSkip) maxSkip = static_cast<int>(s0);
            if (s0 == 2) {
                ++samples;
                if (!haveLast || std::memcmp(c.matrix, last.matrix, 64) != 0) ++distinct;
                prev = last;
                last = c;
                haveLast = true;
            }
        } else if (seenReady) {
            break; // saved
        }
    }
    if (!keyUp) PostMessageW(g_window, WM_KEYUP, 0x77, 1 | (scan << 16) | (1u << 30) | (1u << 31));
    if (!haveLast) {
        std::fprintf(stderr, "no sample with frameSkip 2 (ready seen %d, largest frameSkip %d)\n", seenReady, maxSkip);
        return 1;
    }
    (void)prev;
    FILE* f = std::fopen(argv[1], "w");
    if (!f) {
        std::fprintf(stderr, "cannot write %s\n", argv[1]);
        return 1;
    }
    std::fprintf(f, "# ac_camera_probe: the scene camera of the F8 shot (%d samples, %d distinct matrices with frameSkip 2)\n",
                 samples, distinct);
    std::fprintf(f, "fov %.9g\nnear %.9g\nfar %.9g\naspect %.9g\n", static_cast<double>(last.fov),
                 static_cast<double>(last.nearPlane), static_cast<double>(last.farPlane), static_cast<double>(last.aspectRatio));
    std::fprintf(f, "matrix");
    for (float v : last.matrix) std::fprintf(f, " %.9g", static_cast<double>(v));
    std::fprintf(f, "\nsplits");
    for (int i = 0; i < 4; ++i) std::fprintf(f, " %.9g", static_cast<double>(last.splits[i]));
    std::fprintf(f, "\n");
    std::fprintf(f, "# step %u\n# shotWorldMatrix", last.step);
    for (float v : last.carWorld) std::fprintf(f, " %.9g", static_cast<double>(v));
    std::fprintf(f, "\n");
    // GraphicsManager::lightingSettings (Sim +0x8 game → Game +0x138
    // graphics → +0x74, LightingSettings 0xb4 bytes) after the shot: 45
    // floats in acs.pdb's order (a comment line: ours does not read it).
    {
        std::uintptr_t sim = 0;
        for (std::uintptr_t p : findObjects(rel(kVtScreenCapturer), 0xc0))
            if (rd<std::uint64_t>(p) && p == sc) sim = rd<std::uint64_t>(p + 0x60);
        const std::uintptr_t graphics = sim ? rd<std::uint64_t>(rd<std::uint64_t>(sim + 0x8) + 0x138) : 0;
        float l[45] = {};
        if (graphics && read(graphics + 0x74, l, sizeof l)) {
            std::fprintf(f, "# lightingSettings");
            for (float v : l) std::fprintf(f, " %.9g", static_cast<double>(v));
            std::fprintf(f, "\n");
        }
        // Car 0 (Sim::cars +0x208): CarAvatar bodyMatrix +0x224, and its
        // physicsState (+0x268): worldMatrix +0x4, tyreMatrix[4] +0x144,
        // suspensionMatrix[4] +0x44 — the pose the car is drawn in.
        const std::uintptr_t car = sim ? rd<std::uint64_t>(rd<std::uint64_t>(sim + 0x208)) : 0;
        auto dumpM = [&](const char* label, std::uintptr_t at) {
            float m[16];
            if (!read(at, m, sizeof m)) return;
            std::fprintf(f, "# %s", label);
            for (float v : m) std::fprintf(f, " %.9g", static_cast<double>(v));
            std::fprintf(f, "\n");
        };
        // The sky's clouds (Sim::skyBox +0x240; SkyBox: CloudSettings +0x3c
        // {width, height, radius, baseSpeedMult, number}, cloudTextures
        // +0x50 (Texture 0x28: kid, fileName wstring +0x8), clouds +0x68
        // (CloudBillboard 0x38: theta, phi, radius, speedMult, Texture
        // +0x10)) — they come from rand seeded by the clock, so ours takes
        // them from here (openasetto --clouds).
        auto wstr = [&](std::uintptr_t at) {
            const std::uint64_t size = rd<std::uint64_t>(at + 0x10), cap = rd<std::uint64_t>(at + 0x18);
            std::wstring w(static_cast<std::size_t>(size < 4096 ? size : 0), L'\0');
            const std::uintptr_t data = cap >= 8 ? rd<std::uint64_t>(at) : at;
            if (!w.empty()) read(data, w.data(), w.size() * 2);
            std::string s;
            for (wchar_t ch : w) s.push_back(static_cast<char>(ch));
            return s;
        };
        const std::uintptr_t sky = sim ? rd<std::uint64_t>(sim + 0x240) : 0;
        if (sky) {
            float set[4];
            read(sky + 0x3c, set, sizeof set);
            std::fprintf(f, "# cloudSettings %.9g %.9g %.9g %.9g %d\n", static_cast<double>(set[0]), static_cast<double>(set[1]),
                         static_cast<double>(set[2]), static_cast<double>(set[3]), rd<std::int32_t>(sky + 0x4c));
            const std::uintptr_t t0 = rd<std::uint64_t>(sky + 0x50), t1 = rd<std::uint64_t>(sky + 0x58);
            for (std::uintptr_t t = t0; t && t < t1; t += 0x28) std::fprintf(f, "# cloudTexture %s\n", wstr(t + 0x8).c_str());
            const std::uintptr_t c0 = rd<std::uint64_t>(sky + 0x68), c1 = rd<std::uint64_t>(sky + 0x70);
            for (std::uintptr_t c = c0; c && c < c1; c += 0x38) {
                float v[4];
                read(c, v, sizeof v);
                std::fprintf(f, "# cloud %.9g %.9g %.9g %.9g %s\n", static_cast<double>(v[0]), static_cast<double>(v[1]),
                             static_cast<double>(v[2]), static_cast<double>(v[3]), wstr(c + 0x18).c_str());
            }
        }
        if (car) {
            dumpM("bodyMatrix", car + 0x224);
            dumpM("worldMatrix", car + 0x268 + 0x4);
            const char* tn[4] = {"tyreMatrix0", "tyreMatrix1", "tyreMatrix2", "tyreMatrix3"};
            const char* sn[4] = {"suspensionMatrix0", "suspensionMatrix1", "suspensionMatrix2", "suspensionMatrix3"};
            for (int i = 0; i < 4; ++i) dumpM(tn[i], car + 0x268 + 0x144 + 64 * i);
            for (int i = 0; i < 4; ++i) dumpM(sn[i], car + 0x268 + 0x44 + 64 * i);
        }
    }
    std::fclose(f);
    std::printf("camera written to %s: %d samples, %d distinct matrices with frameSkip 2 (%s), %d shadow splits\n", argv[1],
                samples, distinct, distinct >= 2 ? "the last is the shot's" : "ambiguous: one matrix seen", last.splitCount);
    return 0;
}
