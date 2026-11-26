#pragma once

// StringUtility.obj (ksCommon) and Path.obj's string2wstring /
// wstring2string (docs/functions/ksCommon.md "Strings").
//
// The original's strings are std::wstring with Windows' 16-bit wchar_t:
// ks::wstring is std::u16string, the same code units, so that every
// conversion here is the original's bit for bit (the oracle compares them,
// tools/kscommon_oracle). The engine's own strings are UTF-8; they cross
// into ksCommon through ksDecodeUtf8 / ksEncodeUtf8 — the functions the
// original reads its files with.

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace oac::ks {

using wstring = std::u16string;

// string2wstring(s) (0x140232090; inlined copy 0x14001eaa0): wstring(s.begin(),
// s.end()) — each char (signed: MSVC's char) widened to a code unit, so a
// byte ≥ 0x80 becomes 0xff80..0xffff. Not a decoding.
wstring string2wstring(std::string_view s);
// wstring2string(w) (0x1402321b0): string(w.begin(), w.end()) — each code
// unit truncated to its low byte.
std::string wstring2string(std::u16string_view w);

// ksDecodeUtf8(bytes, n) (0x140238df0; the vector overload 0x140238dc0
// passes data and (int)size): std::codecvt_utf8<wchar_t, 0x10ffff, 0> —
// length() over the bytes (at most 0x7fffffff code units), then in() into
// that many; the result is the code units written before in() stopped (an
// invalid sequence, a truncated one at the end, or the buffer full).
wstring ksDecodeUtf8(const char* bytes, int n);
inline wstring ksDecodeUtf8(const std::vector<char>& v) {
    return ksDecodeUtf8(v.data(), static_cast<int>(v.size()));
}
inline wstring ksDecodeUtf8(std::string_view s) { return ksDecodeUtf8(s.data(), static_cast<int>(s.size())); }
// ksEncodeUtf8(w, n) (0x140238f40; the wstring overload 0x140238f10 passes
// data and (int)size): codecvt_utf8<wchar_t>::out into max_length() · n
// bytes; the bytes written before out() stopped.
std::vector<char> ksEncodeUtf8(const char16_t* w, int n);
inline std::vector<char> ksEncodeUtf8(const wstring& w) {
    return ksEncodeUtf8(w.data(), static_cast<int>(w.size()));
}
// The engine's side of the boundary (ours): UTF-8 text ↔ ks::wstring through
// the two functions above.
inline wstring widen(std::string_view utf8) { return ksDecodeUtf8(utf8); }
std::string narrow(const wstring& w);

// ksEscapeJsonDoubleQuotesAndBackslash(s) (0x140239030): every '"' and '\'
// preceded by '\'; nothing else escaped.
wstring ksEscapeJsonDoubleQuotesAndBackslash(const wstring& s);
// ksReplaceStringW(s, from, to) (0x1402392c0, s by value): find(from, pos)
// from pos 0; each hit replaced and pos moved past the inserted text. An
// empty `from` never ends in the original (find("", pos) keeps hitting);
// ours stops — not a case the game makes.
wstring ksReplaceStringW(wstring s, const wstring& from, const wstring& to);
// ksSplitString(s, delimiters) (0x1402393b0): s copied into a new buffer
// with wcscpy_s (up to its first NUL), then wcstok_s with the delimiter set
// — empty tokens are not returned.
std::vector<wstring> ksSplitString(const wstring& s, const wstring& delimiters);
// ksTrim(s) (0x1402396f0): find_first_not_of / find_last_not_of over
// L" \t\n\v\f\r"; nothing left → L"".
wstring ksTrim(const wstring& s);

} // namespace oac::ks
