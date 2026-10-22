// ac_key: sends one key press to the original's window — the way to reach
// the game's own keyboard functions from outside it (in the CrossOver bottle).
// It only posts window messages to acs.exe's top-level window.
//
//   ac_key.exe <virtual-key code, e.g. 0x77> | close
//
// Sim::onKeyDown (0x14019a940) switches on the key code: 0x77 (F8) calls
// ScreenCapturer::takeScreen, which saves the next frame under
// Documents/Assetto Corsa/screens (docs/research/04-benchmark.md).

#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>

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

} // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::fprintf(stderr, "usage: ac_key <virtual-key code>\n");
        return 2;
    }
    EnumWindows(visit, 0);
    if (!found) {
        std::fprintf(stderr, "no acs.exe window\n");
        return 1;
    }
    // `close`: WM_CLOSE — the window's own close, so the game shuts down
    // normally (ReplayManager::shutdown 0x14015b1c0 saves the replay then).
    if (std::strcmp(argv[1], "close") == 0) {
        PostMessageW(found, WM_CLOSE, 0, 0);
        std::printf("sent WM_CLOSE to the acs.exe window\n");
        return 0;
    }
    const UINT vk = static_cast<UINT>(std::strtoul(argv[1], nullptr, 0));
    const UINT scan = MapVirtualKeyW(vk, MAPVK_VK_TO_VSC);
    PostMessageW(found, WM_KEYDOWN, vk, 1 | (scan << 16));
    Sleep(50);
    PostMessageW(found, WM_KEYUP, vk, 1 | (scan << 16) | (1u << 30) | (1u << 31));
    std::printf("sent vk 0x%x to the acs.exe window\n", vk);
    return 0;
}
