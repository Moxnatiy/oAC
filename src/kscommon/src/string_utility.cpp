#include "kscommon/string_utility.h"

#include <climits>

namespace oac::ks {

wstring string2wstring(std::string_view s) {
    wstring w;
    w.reserve(s.size());
    for (const char c : s) w.push_back(static_cast<char16_t>(static_cast<std::int16_t>(static_cast<signed char>(c))));
    return w;
}

std::string wstring2string(std::u16string_view w) {
    std::string s;
    s.reserve(w.size());
    for (const char16_t c : w) s.push_back(static_cast<char>(c & 0xff));
    return s;
}

namespace {

// MSVC 2013's codecvt_utf8<wchar_t, 0x10ffff, 0>, one character: its lead
// byte's class, the continuation bytes (each 0x80..0xbf), the code point
// against the maximum 0x10ffff, then stored as (wchar_t)code point — 16
// bits. Over-long forms are not refused; 5- and 6-byte forms decode and
// then exceed the maximum. Returns the bytes consumed, 0 for "stop".
// What the oracle (tools/kscommon_oracle) checks against msvcp120.
int decodeOne(const unsigned char* p, std::size_t left, char16_t& out) {
    const unsigned char by = p[0];
    unsigned long ch = 0;
    int extra = 0;
    if (by < 0x80) {
        ch = by;
    } else if (by < 0xc0) {
        return 0;
    } else if (by < 0xe0) {
        ch = by & 0x1f;
        extra = 1;
    } else if (by < 0xf0) {
        ch = by & 0x0f;
        extra = 2;
    } else if (by < 0xf8) {
        ch = by & 0x07;
        extra = 3;
    } else {
        ch = by & 0x03;
        extra = by < 0xfc ? 4 : 5;
    }
    if (left < static_cast<std::size_t>(extra) + 1) return 0;
    for (int k = 1; k <= extra; ++k) {
        const unsigned char c = p[k];
        if (c < 0x80 || 0xc0 <= c) return 0;
        ch = ch << 6 | (c & 0x3f);
    }
    if (0x10ffffUL < ch) return 0;
    out = static_cast<char16_t>(ch);
    return extra + 1;
}

} // namespace

wstring ksDecodeUtf8(const char* bytes, int n) {
    wstring out;
    if (n <= 0) return out;
    const auto* p = reinterpret_cast<const unsigned char*>(bytes);
    std::size_t i = 0;
    const std::size_t size = static_cast<std::size_t>(n);
    while (i < size) {
        char16_t c = 0;
        const int used = decodeOne(p + i, size - i, c);
        if (used == 0) break;
        out.push_back(c);
        i += static_cast<std::size_t>(used);
    }
    return out;
}

std::vector<char> ksEncodeUtf8(const char16_t* w, int n) {
    std::vector<char> out;
    for (int i = 0; i < n; ++i) {
        // codecvt_utf8::do_out: each code unit is a code point (a surrogate
        // is encoded as itself, three bytes).
        const unsigned long ch = w[i];
        if (ch < 0x80) {
            out.push_back(static_cast<char>(ch));
        } else if (ch < 0x800) {
            out.push_back(static_cast<char>(0xc0 | (ch >> 6)));
            out.push_back(static_cast<char>(0x80 | (ch & 0x3f)));
        } else {
            out.push_back(static_cast<char>(0xe0 | (ch >> 12)));
            out.push_back(static_cast<char>(0x80 | ((ch >> 6) & 0x3f)));
            out.push_back(static_cast<char>(0x80 | (ch & 0x3f)));
        }
    }
    return out;
}

std::string narrow(const wstring& w) {
    const std::vector<char> b = ksEncodeUtf8(w);
    return std::string(b.begin(), b.end());
}

wstring ksEscapeJsonDoubleQuotesAndBackslash(const wstring& s) {
    wstring r;
    for (const char16_t c : s) {
        if (c == u'"' || c == u'\\') r.push_back(u'\\');
        r.push_back(c);
    }
    return r;
}

wstring ksReplaceStringW(wstring s, const wstring& from, const wstring& to) {
    if (from.empty()) return s;
    std::size_t pos = 0;
    while ((pos = s.find(from, pos)) != wstring::npos) {
        s.replace(pos, from.size(), to);
        pos += to.size();
    }
    return s;
}

std::vector<wstring> ksSplitString(const wstring& s, const wstring& delimiters) {
    std::vector<wstring> out;
    // wcscpy_s stops at the first NUL; so does wcstok_s's delimiter set.
    const std::size_t end = s.find(u'\0');
    const std::u16string_view text(s.data(), end == wstring::npos ? s.size() : end);
    const std::size_t dEnd = delimiters.find(u'\0');
    const std::u16string_view delims(delimiters.data(), dEnd == wstring::npos ? delimiters.size() : dEnd);
    std::size_t i = 0;
    while (i < text.size()) {
        const std::size_t start = text.find_first_not_of(delims, i);
        if (start == std::u16string_view::npos) break;
        std::size_t stop = text.find_first_of(delims, start);
        if (stop == std::u16string_view::npos) stop = text.size();
        out.emplace_back(text.substr(start, stop - start));
        i = stop;
    }
    return out;
}

wstring ksTrim(const wstring& s) {
    static const char16_t kSpace[] = u" \t\n\v\f\r";
    const std::u16string_view ws(kSpace, 6);
    const std::size_t first = s.find_first_not_of(ws);
    if (first == wstring::npos) return {};
    const std::size_t last = s.find_last_not_of(ws);
    return s.substr(first, last - first + 1);
}

} // namespace oac::ks
