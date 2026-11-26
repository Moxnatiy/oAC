#include "core/crt_wcstod.h"

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <string>

namespace oac::core::crt {

namespace {

template <class C> bool isSpace(C c) { return c == C(' ') || (c >= C('\t') && c <= C('\r')); }
template <class C> bool isDigit(C c) { return c >= C('0') && c <= C('9'); }

template <class C> double wcstodT(const C* s, const C** end, bool& erange) {
    erange = false;
    const C* p = s;
    while (isSpace(*p)) ++p;
    std::string ascii;
    if (*p == C('+') || *p == C('-')) ascii.push_back(static_cast<char>(*p++));
    bool any = false;
    while (isDigit(*p)) {
        ascii.push_back(static_cast<char>(*p++));
        any = true;
    }
    if (*p == C('.')) {
        ascii.push_back('.');
        ++p;
        while (isDigit(*p)) {
            ascii.push_back(static_cast<char>(*p++));
            any = true;
        }
    }
    if (!any) {
        *end = s;
        return 0.0;
    }
    if (*p == C('e') || *p == C('E')) {
        const C* q = p + 1;
        std::string exp = "e";
        if (*q == C('+') || *q == C('-')) exp.push_back(static_cast<char>(*q++));
        if (isDigit(*q)) {
            while (isDigit(*q)) exp.push_back(static_cast<char>(*q++));
            ascii += exp;
            p = q;
        }
    }
    *end = p;
    const double v = std::strtod(ascii.c_str(), nullptr);
    bool nonzeroDigit = false;
    for (const char c : ascii) {
        if (c == 'e') break;
        if (c >= '1' && c <= '9') nonzeroDigit = true;
    }
    erange = std::isinf(v) || (v == 0.0 && nonzeroDigit);
    return v;
}

template <class C> long wcstolT(const C* s, const C** end, bool& erange) {
    erange = false;
    const C* p = s;
    while (isSpace(*p)) ++p;
    bool neg = false;
    if (*p == C('+') || *p == C('-')) neg = *p++ == C('-');
    if (!isDigit(*p)) {
        *end = s;
        return 0;
    }
    long long v = 0;
    while (isDigit(*p)) {
        if (v <= 0x80000000LL) v = v * 10 + (*p - C('0'));
        ++p;
    }
    *end = p;
    if (neg) {
        if (v > 0x80000000LL) {
            erange = true;
            return INT32_MIN;
        }
        return static_cast<long>(-v);
    }
    if (v > 0x7fffffffLL) {
        erange = true;
        return INT32_MAX;
    }
    return static_cast<long>(v);
}

} // namespace

double wcstod(const char16_t* s, const char16_t** end, bool& erange) { return wcstodT(s, end, erange); }
double wcstod(const char* s, const char** end, bool& erange) { return wcstodT(s, end, erange); }
long wcstol32(const char16_t* s, const char16_t** end, bool& erange) { return wcstolT(s, end, erange); }
long wcstol32(const char* s, const char** end, bool& erange) { return wcstolT(s, end, erange); }

} // namespace oac::core::crt
