#pragma once

// The one place that knows which platform it is built for (see CLAUDE.md,
// "Code"). Nothing platform-specific lives outside this header.

#if defined(_WIN32)
#define OAC_PLATFORM_WINDOWS 1
#elif defined(__APPLE__)
#define OAC_PLATFORM_MACOS 1
#else
#error "unsupported platform"
#endif

namespace oac::core {

// The original is x64 MSVC 2013 code (acs.exe: PE32+ machine 0x8664, CRT
// MSVCR120.dll/MSVCP120.dll imported, tools/pe_info.py). Its `float` and
// `double` are IEEE-754 binary32/binary64; ours must be the same.
static_assert(sizeof(float) == 4 && sizeof(double) == 8);

} // namespace oac::core
