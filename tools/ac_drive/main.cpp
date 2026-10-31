// ac_drive: a driver for the original (acs.exe) in the CrossOver bottle —
// it follows a track's AI line with the keyboard, through SendInput as
// ac_input does, so a long driven case can be recorded on any track. What
// it presses does not have to be exact: the physics page records the
// controls every step used, and ours is fed those (rest_probe --inputs,
// docs/research/06-driven-case.md). Nothing is written into the game's
// process; the shared-memory pages are only read.
//
//   ac_drive.exe <fast_lane.ai> <seconds> [--pit <pit_lane.ai>] [--lat a]
//                [--brake a] [--cap kmh] [--pit-cap kmh] [--flip]
//
// The line: AISpline::loadVersion7 (acs.exe 0x1402a8b80) reads, after the
// version (AISpline::loadFast 0x1402a83c0), the point count, lapTime and a
// third u32, then per point a vec3f, pointLength (float) and tag (u32) —
// 20 bytes; the payloads after them are not needed here. Version 7 only.
//
// Steering is a pursuit of a point ahead on the line (look-ahead 6 m +
// 0.5 s of speed), held left or right while the heading error is above
// 1.5°. The speed target is sqrt(lat · R) at each point (R from the points
// 5 m before and after), and before a slower point sqrt(v² + 2 · brake ·
// d). These are a driver's choices, not the engine's: nothing of them
// enters the physics or our code. The heading is the direction of the
// physics page's velocity; below 3 km/h the driver does not steer.

#include <windows.h>

#include "telemetry/pages.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

using oac::telemetry::SPageFileGraphic;
using oac::telemetry::SPageFilePhysics;

namespace {

HWND found = nullptr;

BOOL CALLBACK visit(HWND w, LPARAM) {
    if (!IsWindowVisible(w)) return TRUE;
    DWORD pid = 0;
    GetWindowThreadProcessId(w, &pid);
    HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!p) return TRUE;
    wchar_t path[MAX_PATH];
    DWORD n = MAX_PATH;
    const bool ok = QueryFullProcessImageNameW(p, 0, path, &n);
    CloseHandle(p);
    if (!ok) return TRUE;
    const wchar_t* base = wcsrchr(path, L'\\');
    if (_wcsicmp(base ? base + 1 : path, L"acs.exe") == 0) {
        found = w;
        return FALSE;
    }
    return TRUE;
}

void key(unsigned vk, bool down) {
    INPUT in{};
    in.type = INPUT_KEYBOARD;
    in.ki.wVk = static_cast<WORD>(vk);
    in.ki.wScan = static_cast<WORD>(MapVirtualKeyW(vk, MAPVK_VK_TO_VSC));
    in.ki.dwFlags = (down ? 0u : KEYEVENTF_KEYUP) | KEYEVENTF_EXTENDEDKEY; // arrows are extended keys
    SendInput(1, &in, sizeof in);
}

struct Key {
    unsigned vk;
    bool down = false;
    void set(bool d) {
        if (d != down) key(vk, d);
        down = d;
    }
};

struct Point {
    float x, y, z;
    float s = 0;      // distance along the line from its first point
    float vMax = 0;   // corner speed, m/s
};

bool loadLine(const char* path, std::vector<Point>& out) {
    FILE* f = std::fopen(path, "rb");
    if (!f) return false;
    std::uint32_t head[4];
    if (std::fread(head, 4, 4, f) != 4 || head[0] != 7) {
        std::fclose(f);
        std::fprintf(stderr, "%s: not a version 7 AI spline\n", path);
        return false;
    }
    for (std::uint32_t i = 0; i < head[1]; ++i) {
        float r[5];
        if (std::fread(r, 4, 5, f) != 5) break;
        out.push_back({r[0], r[1], r[2]});
    }
    std::fclose(f);
    for (std::size_t i = 1; i < out.size(); ++i)
        out[i].s = out[i - 1].s + std::hypot(out[i].x - out[i - 1].x, out[i].z - out[i - 1].z);
    return out.size() > 2;
}

// The point at distance d after point i (clamped to the line's end, or
// wrapped when the line is a lap).
std::size_t ahead(const std::vector<Point>& l, std::size_t i, float d, bool wrap) {
    float run = 0;
    std::size_t j = i;
    while (run < d) {
        std::size_t k = j + 1;
        if (k >= l.size()) {
            if (!wrap) return l.size() - 1;
            k = 0;
        }
        run += std::hypot(l[k].x - l[j].x, l[k].z - l[j].z);
        j = k;
        if (j == i) break;
    }
    return j;
}

std::size_t behind(const std::vector<Point>& l, std::size_t i, float d, bool wrap) {
    float run = 0;
    std::size_t j = i;
    while (run < d) {
        if (j == 0 && !wrap) return 0;
        const std::size_t k = j == 0 ? l.size() - 1 : j - 1;
        run += std::hypot(l[k].x - l[j].x, l[k].z - l[j].z);
        j = k;
        if (j == i) break;
    }
    return j;
}

void cornerSpeeds(std::vector<Point>& l, bool wrap, float lat, float cap) {
    for (std::size_t i = 0; i < l.size(); ++i) {
        const Point& a = l[behind(l, i, 5, wrap)];
        const Point& b = l[i];
        const Point& c = l[ahead(l, i, 5, wrap)];
        const float ab = std::hypot(b.x - a.x, b.z - a.z), bc = std::hypot(c.x - b.x, c.z - b.z),
                    ca = std::hypot(a.x - c.x, a.z - c.z);
        const float cross = std::fabs((b.x - a.x) * (c.z - a.z) - (b.z - a.z) * (c.x - a.x));
        const float R = cross > 1e-4f ? ab * bc * ca / (2 * cross) : 1e6f;
        l[i].vMax = std::min(std::sqrt(lat * R), cap / 3.6f);
    }
}

std::size_t nearest(const std::vector<Point>& l, float x, float z, std::size_t from, std::size_t window, bool wrap) {
    std::size_t best = from;
    float bd = 1e30f;
    const std::size_t n = window == 0 ? l.size() : std::min(window, l.size());
    for (std::size_t k = 0; k < n; ++k) {
        std::size_t i = window == 0 ? k : from + k;
        if (i >= l.size()) {
            if (!wrap) break;
            i -= l.size();
        }
        const float d = (l[i].x - x) * (l[i].x - x) + (l[i].z - z) * (l[i].z - z);
        if (d < bd) bd = d, best = i;
    }
    return best;
}

template <class T>
const T* openPage(const wchar_t* name) {
    HANDLE h = OpenFileMappingW(FILE_MAP_READ, FALSE, name);
    return h ? static_cast<const T*>(MapViewOfFile(h, FILE_MAP_READ, 0, 0, 0)) : nullptr;
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: ac_drive <fast_lane.ai> <seconds> [--pit <pit_lane.ai>] [--lat a] [--brake a] "
                             "[--cap kmh] [--pit-cap kmh] [--flip]\n");
        return 2;
    }
    const double seconds = std::atof(argv[2]);
    const char* pitPath = nullptr;
    float lat = 8.0f, brakeA = 7.0f, cap = 400.0f, pitCap = 60.0f;
    bool flip = false;
    for (int i = 3; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--pit" && i + 1 < argc) pitPath = argv[++i];
        else if (a == "--lat" && i + 1 < argc) lat = std::strtof(argv[++i], nullptr);
        else if (a == "--brake" && i + 1 < argc) brakeA = std::strtof(argv[++i], nullptr);
        else if (a == "--cap" && i + 1 < argc) cap = std::strtof(argv[++i], nullptr);
        else if (a == "--pit-cap" && i + 1 < argc) pitCap = std::strtof(argv[++i], nullptr);
        else if (a == "--flip") flip = true;
        else {
            std::fprintf(stderr, "unknown option %s\n", a.c_str());
            return 2;
        }
    }
    std::vector<Point> lap, pit;
    if (!loadLine(argv[1], lap) || (pitPath && !loadLine(pitPath, pit))) {
        std::fprintf(stderr, "cannot read the line\n");
        return 2;
    }
    cornerSpeeds(lap, true, lat, cap);
    if (!pit.empty()) cornerSpeeds(pit, false, lat, pitCap);
    std::printf("line: %zu points, %.0f m; pit line: %zu points\n", lap.size(), lap.back().s, pit.size());

    const auto* phys = openPage<SPageFilePhysics>(L"Local\\acpmf_physics");
    const auto* graph = openPage<SPageFileGraphic>(L"Local\\acpmf_graphics");
    if (!phys || !graph) {
        std::fprintf(stderr, "no shared-memory pages (is acs.exe running?)\n");
        return 1;
    }
    EnumWindows(visit, 0);
    if (!found) {
        std::fprintf(stderr, "no acs.exe window\n");
        return 1;
    }
    ShowWindow(found, SW_RESTORE);
    SetForegroundWindow(found);
    SetFocus(found);

    Key gas{VK_UP}, brake{VK_DOWN}, left{VK_LEFT}, right{VK_RIGHT};
    bool onPit = !pit.empty();
    const std::vector<Point>* line = onPit ? &pit : &lap;
    std::size_t cur = nearest(*line, graph->carCoordinates[0], graph->carCoordinates[2], 0, 0, !onPit);
    const ULONGLONG t0 = GetTickCount64();
    ULONGLONG lastPrint = 0;
    for (;;) {
        const ULONGLONG now = GetTickCount64() - t0;
        if (now > seconds * 1000) break;
        const float x = graph->carCoordinates[0], z = graph->carCoordinates[2];
        const float vx = phys->velocity[0], vz = phys->velocity[2];
        const float v = phys->speedKmh / 3.6f;
        const bool wrap = !onPit;
        cur = nearest(*line, x, z, cur, 60, wrap);
        if (onPit && cur + 3 >= pit.size()) {
            onPit = false;
            line = &lap;
            cur = nearest(lap, x, z, 0, 0, true);
            std::printf("%6llu ms  joined the lap line at point %zu\n", now, cur);
        }
        // Speed target: the slowest of the points ahead within the braking
        // horizon, each lifted by what braking over its distance allows.
        float target = (*line)[cur].vMax;
        {
            float run = 0;
            std::size_t j = cur;
            while (run < 250) {
                std::size_t k = j + 1;
                if (k >= line->size()) {
                    if (!wrap) break;
                    k = 0;
                }
                run += std::hypot((*line)[k].x - (*line)[j].x, (*line)[k].z - (*line)[j].z);
                j = k;
                target = std::min(target, std::sqrt((*line)[j].vMax * (*line)[j].vMax + 2 * brakeA * run));
            }
        }
        const std::size_t tgt = ahead(*line, cur, 6.0f + 0.5f * v, wrap);
        const float dx = (*line)[tgt].x - x, dz = (*line)[tgt].z - z;
        float err = 0;
        if (v > 3 / 3.6f) err = std::atan2(vx * dz - vz * dx, vx * dx + vz * dz) * 57.29578f;
        if (flip) err = -err;
        left.set(err > 1.5f);
        right.set(err < -1.5f);
        gas.set(v < target - 1.0f);
        brake.set(v > target + 2.0f);
        if (now - lastPrint >= 500) {
            lastPrint = now;
            std::printf("%6llu ms  %s %5zu  %6.1f km/h  target %6.1f  err %6.1f  %c%c%c%c\n", now,
                        onPit ? "pit" : "lap", cur, phys->speedKmh, target * 3.6f, err, gas.down ? 'G' : '-',
                        brake.down ? 'B' : '-', left.down ? 'L' : '-', right.down ? 'R' : '-');
            std::fflush(stdout);
        }
        Sleep(5);
    }
    gas.set(false);
    left.set(false);
    right.set(false);
    brake.set(true);
    Sleep(4000);
    brake.set(false);
    return 0;
}
