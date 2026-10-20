#pragma once

// ksDecodeUtf8 (acs.exe 0x140238df0) converts with std::codecvt_utf8<wchar_t>:
// codecvt::length() over the bytes, then codecvt::in(). Both stop at the first
// byte sequence that is not valid UTF-8, so the decoded text is the valid
// prefix and the rest is dropped. That follows from the codecvt calls in the
// decompilation; it is not yet confirmed on the running original.
//
// Text is kept as UTF-8 bytes here; this returns the prefix the original
// would decode.

#include <cstdint>
#include <string_view>

namespace oac::core {

inline std::string_view utf8ValidPrefix(std::string_view s) {
    std::size_t i = 0;
    while (i < s.size()) {
        const auto c = static_cast<std::uint8_t>(s[i]);
        std::size_t extra = 0;
        std::uint32_t cp = 0;
        if (c < 0x80) {
            ++i;
            continue;
        } else if ((c >> 5) == 0x6) {
            extra = 1;
            cp = c & 0x1f;
        } else if ((c >> 4) == 0xe) {
            extra = 2;
            cp = c & 0x0f;
        } else if ((c >> 3) == 0x1e) {
            extra = 3;
            cp = c & 0x07;
        } else {
            break;
        }
        if (i + extra >= s.size()) break; // truncated sequence at the end
        bool ok = true;
        for (std::size_t k = 1; k <= extra; ++k) {
            const auto cc = static_cast<std::uint8_t>(s[i + k]);
            if ((cc >> 6) != 0x2) {
                ok = false;
                break;
            }
            cp = (cp << 6) | (cc & 0x3f);
        }
        // Over-long forms and values past U+10FFFF (codecvt_utf8's maximum,
        // 1114111, is in the decompilation) are invalid.
        static constexpr std::uint32_t kMin[4] = {0, 0x80, 0x800, 0x10000};
        if (!ok || cp < kMin[extra] || cp > 0x10FFFF) break;
        i += extra + 1;
    }
    return s.substr(0, i);
}

} // namespace oac::core
