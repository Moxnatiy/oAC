#pragma once

// kssystem.obj (ksCommon): the operating system's queries
// (docs/functions/ksCommon.md "kssystem"). The Win32 calls have stand-ins
// on ours; the strings the original prints are its own.

#include <cstdint>
#include <string>

namespace oac::ks {

// ksGenerateCrash(message) (0x1402399a0): printf("%S\n", message),
// fflush(null), RaiseException(0x29a, 0, 0, null). Ours: std::abort after
// the same print.
[[noreturn]] void ksGenerateCrash(const std::string& message);
// ksGenerateCrash() (0x140239a10): fflush(null), RaiseException(0x29a…).
[[noreturn]] void ksGenerateCrash();
// ksGetNumberOfProcessors (0x140239a40): GetSystemInfo's
// dwNumberOfProcessors. Ours: std::thread::hardware_concurrency.
int ksGetNumberOfProcessors();
// ksGetOSVersionString (0x140239a60): GetVersionExA (OSVERSIONINFOA,
// 0x9c bytes); failed → ""; else _snprintf_s(1024, "OS-Version: %d.%d.%d
// (%s) 0x%x-0x%x", major (+0x4), minor (+0x8), build (+0xc),
// szCSDVersion (+0x14), then of the OSVERSIONINFOEXA (dwOSVersionInfoSize
// 0x9c) wSuiteMask (+0x98, MOVZX word) and wProductType (+0x9a, MOVZX
// byte)) through
// string2wstring. Ours: the same format from the platform's version (not
// the bottle's values — not measured).
std::string ksGetOSVersionString();
// ksSetCurrentThreadAffinityMask(mask) (0x140239bc0): SetThreadAffinityMask
// on the current thread; 0 → "ERROR: SetThreadAffinityMask failed\n", else
// "SetThreadAffinityMask returned: %ull\n" with the previous mask (the
// format prints it as an unsigned int followed by the letter l). Ours:
// macOS has no affinity masks — the failure line.
void ksSetCurrentThreadAffinityMask(std::uint64_t mask);

} // namespace oac::ks
