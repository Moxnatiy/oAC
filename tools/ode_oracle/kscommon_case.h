#pragma once

// ksCommon's oracle cases (ode_oracle.exe --kscommon; tools/kscommon_cmp):
// one case per line, `<function> <arg>…`, one result per line, `<value>…`
// in the same encoding — so the original's functions (run in the bottle on
// acs.exe's own code) and ours compare token for token.
//
// Tokens: `w<hex>` a wstring (UTF-16LE code units as 4 hex digits each),
// `b<hex>` bytes, `f<8 hex>` a float's bits, `d<16 hex>` a double's bits,
// `i<decimal>` an int. A result of `!` means "the case faulted".
//
// The functions (name → acs.exe 1.16.4 address, docs/functions/ksCommon.md):
//   s2w b → w            string2wstring 0x140232090
//   w2s w → b            wstring2string 0x1402321b0
//   dec b → w            ksDecodeUtf8(char*, int) 0x140238df0
//   enc w → b            ksEncodeUtf8(wchar_t*, int) 0x140238f40
//   esc w → w            ksEscapeJsonDoubleQuotesAndBackslash 0x140239030
//   rep w w w → w        ksReplaceStringW 0x1402392c0
//   split w w → w…       ksSplitString 0x1402393b0
//   trim w → w           ksTrim 0x1402396f0
//   fname w → w          Path::getFileName 0x140230910
//   fpath w → w          Path::getPath 0x140231bc0
//   fnoext w → w         Path::getFileNameWithoutExtension 0x1402309b0
//   illegal w → i        Path::doesFilenameContainsIllegalChar 0x140230520
//   md5 b → w b          md5(vector<char>) 0x14023a180: hex, result
//   pid f×5 f×3 → f f f  PIDController::eval 0x14044e720 on (P, I, D,
//                        currentError, integral): out, currentError, integral
//   kmh f → f            Speed::fromKMH 0x140239970
//   mph f → f            Speed::fromMPH 0x140239980
//   tokmh f → f          Speed::kmh 0x140058f50
//   isub i i i → i i i   Trigger::ignoreSubsequentTrue 0x14023b3a0 on (state,
//                        lastState) with v: result, state, lastState
//   steady f f f i → i f Trigger::keepSteady 0x14023b3c0 on (accumulator,
//                        limit) with dt, v: result, accumulator
//   jf f → w             jsonwriter::Value(float) 0x14023cbb0: valueStr
//   ji i → w             jsonwriter::Value(int) 0x14023cb60: valueStr
//   jobj (w kind val)… → w   an Object of entries written by
//                        Writer::writeObject 0x14023e1f0 at depth 0; kind i0 a
//                        string Value (val w), i1 a float (f), i2 an int (i),
//                        i3 an Array of floats (val i<n> then n f tokens)
//   ini w → w…           INIReader() 0x140234010, code = the text, parse
//                        0x140237680; every section (getSections 0x140235fc0),
//                        its keys (getKeyes 0x140235e10) and values
//                        (getString 0x1402360f0): section, i<count>, key,
//                        value, …
//   inif w → f           getFloat 0x1402358c0 of "[S]\nK=<w>" ([S] K)
//   inii w → i           getInt 0x140235c70
//   inih w → i           getHex 0x140235a70
//   inif3 w → f f f      getFloat3 0x1402357a0
//   inif4 w → f f f f    getFloat4 0x140235860
//   wcstod w → d i i     msvcr120's wcstod: value, code units consumed, errno
//   wcstol w → i i i     msvcr120's wcstol(…, 10): value, consumed, errno

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace oac::kscase {

struct Token {
    char kind = 0; // 'w', 'b', 'f', 'd', 'i'
    std::u16string w;
    std::string b;
    std::uint32_t f = 0;
    std::uint64_t d = 0;
    long long i = 0;
};

inline int hexval(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return 0;
}

inline bool parseToken(const std::string& s, Token& t) {
    if (s.empty()) return false;
    t = Token{};
    t.kind = s[0];
    const char* p = s.c_str() + 1;
    const std::size_t n = s.size() - 1;
    switch (t.kind) {
    case 'w':
        for (std::size_t k = 0; k + 4 <= n; k += 4)
            t.w.push_back(static_cast<char16_t>(hexval(p[k]) << 12 | hexval(p[k + 1]) << 8 | hexval(p[k + 2]) << 4 | hexval(p[k + 3])));
        return true;
    case 'b':
        for (std::size_t k = 0; k + 2 <= n; k += 2) t.b.push_back(static_cast<char>(hexval(p[k]) << 4 | hexval(p[k + 1])));
        return true;
    case 'f': t.f = static_cast<std::uint32_t>(std::strtoul(p, nullptr, 16)); return true;
    case 'd': t.d = std::strtoull(p, nullptr, 16); return true;
    case 'i': t.i = std::strtoll(p, nullptr, 10); return true;
    default: return false;
    }
}

inline std::vector<std::string> split(const std::string& line) {
    std::vector<std::string> out;
    std::size_t i = 0;
    while (i < line.size()) {
        while (i < line.size() && line[i] == ' ') ++i;
        std::size_t j = i;
        while (j < line.size() && line[j] != ' ') ++j;
        if (j > i) out.push_back(line.substr(i, j - i));
        i = j;
    }
    return out;
}

inline std::string w(const char16_t* p, std::size_t n) {
    std::string s = "w";
    char buf[8];
    for (std::size_t k = 0; k < n; ++k) {
        std::snprintf(buf, sizeof buf, "%04x", static_cast<unsigned>(p[k]));
        s += buf;
    }
    return s;
}
inline std::string w(const std::u16string& u) { return w(u.data(), u.size()); }
inline std::string b(const char* p, std::size_t n) {
    std::string s = "b";
    char buf[4];
    for (std::size_t k = 0; k < n; ++k) {
        std::snprintf(buf, sizeof buf, "%02x", static_cast<unsigned>(static_cast<unsigned char>(p[k])));
        s += buf;
    }
    return s;
}
inline std::string f(float v) {
    std::uint32_t u;
    std::memcpy(&u, &v, 4);
    char buf[16];
    std::snprintf(buf, sizeof buf, "f%08x", u);
    return buf;
}
inline std::string d(double v) {
    std::uint64_t u;
    std::memcpy(&u, &v, 8);
    char buf[24];
    std::snprintf(buf, sizeof buf, "d%016llx", static_cast<unsigned long long>(u));
    return buf;
}
inline std::string i(long long v) { return "i" + std::to_string(v); }
inline float asFloat(std::uint32_t u) {
    float v;
    std::memcpy(&v, &u, 4);
    return v;
}

} // namespace oac::kscase
