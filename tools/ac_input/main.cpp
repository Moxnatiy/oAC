// ac_input: plays a timed script of keyboard and mouse input into the
// original (acs.exe) in the CrossOver bottle, through SendInput — real input
// events, so GetAsyncKeyState sees them (KeyboardCarControl::acquireControls,
// 0x14010f2e0, polls GetAsyncKeyState on the physics thread every step;
// posted window messages would not change that state). Nothing is written
// into the game's process: the window is brought to the front and the input
// goes through the system, as a player's would.
//
//   ac_input.exe <script>
//
// Script lines (times in ms from the script's start, ascending; '#' starts a
// comment):
//   <ms> down <vk>         key down (virtual-key code, e.g. 0x26)
//   <ms> up <vk>           key up
//   <ms> click <x> <y>     left click at the window's client point (x, y)
//   <ms> front             bring the acs.exe window to the front again
// Every event is printed with the time it was sent.

#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace {

HWND found = nullptr;

// The first visible top-level window of a process whose image is acs.exe.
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

struct Event {
    long ms = 0;
    std::string what;
    unsigned vk = 0;
    int x = 0, y = 0;
};

void front() {
    ShowWindow(found, SW_RESTORE);
    SetForegroundWindow(found);
    SetFocus(found);
}

void key(unsigned vk, bool down) {
    INPUT in{};
    in.type = INPUT_KEYBOARD;
    in.ki.wVk = static_cast<WORD>(vk);
    in.ki.wScan = static_cast<WORD>(MapVirtualKeyW(vk, MAPVK_VK_TO_VSC));
    // The arrows and the right-hand control keys are extended keys.
    const bool extended = (vk >= VK_PRIOR && vk <= VK_DOWN) || vk == VK_INSERT || vk == VK_DELETE || vk == VK_RCONTROL;
    in.ki.dwFlags = (down ? 0u : KEYEVENTF_KEYUP) | (extended ? KEYEVENTF_EXTENDEDKEY : 0u);
    SendInput(1, &in, sizeof in);
}

void click(int x, int y) {
    POINT p{x, y};
    ClientToScreen(found, &p);
    SetCursorPos(p.x, p.y);
    INPUT in[2]{};
    in[0].type = in[1].type = INPUT_MOUSE;
    in[0].mi.dwFlags = MOUSEEVENTF_LEFTDOWN;
    in[1].mi.dwFlags = MOUSEEVENTF_LEFTUP;
    SendInput(1, &in[0], sizeof in[0]);
    Sleep(60);
    SendInput(1, &in[1], sizeof in[1]);
}

} // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::fprintf(stderr, "usage: ac_input <script>\n");
        return 2;
    }
    FILE* f = std::fopen(argv[1], "r");
    if (!f) {
        std::fprintf(stderr, "cannot read %s\n", argv[1]);
        return 2;
    }
    std::vector<Event> events;
    char line[256];
    int lineNo = 0;
    while (std::fgets(line, sizeof line, f)) {
        ++lineNo;
        if (char* c = std::strchr(line, '#')) *c = 0;
        Event e;
        char what[32] = {};
        char a[32] = {}, b[32] = {};
        const int n = std::sscanf(line, "%ld %31s %31s %31s", &e.ms, what, a, b);
        if (n <= 0) continue;
        e.what = what;
        if ((e.what == "down" || e.what == "up") && n == 3) e.vk = static_cast<unsigned>(std::strtoul(a, nullptr, 0));
        else if (e.what == "click" && n == 4) {
            e.x = std::atoi(a);
            e.y = std::atoi(b);
        } else if (e.what != "front" || n != 2) {
            std::fprintf(stderr, "%s:%d: cannot read the line\n", argv[1], lineNo);
            return 2;
        }
        events.push_back(e);
    }
    std::fclose(f);
    EnumWindows(visit, 0);
    if (!found) {
        std::fprintf(stderr, "no acs.exe window\n");
        return 1;
    }
    front();
    const ULONGLONG t0 = GetTickCount64();
    for (const Event& e : events) {
        for (;;) {
            const long now = static_cast<long>(GetTickCount64() - t0);
            if (now >= e.ms) break;
            Sleep(static_cast<DWORD>(e.ms - now > 5 ? e.ms - now - 2 : 1));
        }
        if (e.what == "down") key(e.vk, true);
        else if (e.what == "up") key(e.vk, false);
        else if (e.what == "click") click(e.x, e.y);
        else front();
        std::printf("%6lu ms  %s 0x%x %d %d\n", static_cast<unsigned long>(GetTickCount64() - t0), e.what.c_str(), e.vk, e.x, e.y);
        std::fflush(stdout);
    }
    return 0;
}
