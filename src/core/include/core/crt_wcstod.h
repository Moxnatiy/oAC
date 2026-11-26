#pragma once

// msvcr120's wcstod and wcstol(…, 10) as the bottle's acts — what std::stof
// / std::stoi inline into acs.exe call (INIReader, Curve). Measured against
// the bottle's msvcr120 on 6000+ cases (tools/kscommon_cmp `wcstod`,
// `wcstol`, `inif`): equal value bits, characters consumed and errno.
//
// The accepted text: leading white space (' ', '\t'..'\r'), a sign,
// decimal digits with one '.', an exponent ('e'/'E', a sign, digits) only
// when digits follow it. No "inf", "nan" or hex form: nothing is consumed
// ("0x1p3" stops after the "0"). The digits are rounded correctly (the
// platform's strtod, which the measurement found equal). ERANGE: an
// overflow to ±inf, an underflow to 0 from a non-zero mantissa; a
// subnormal result is not a range error.

namespace oac::core::crt {

// Code units of any width (char for UTF-8 text, char16_t for wstrings).
double wcstod(const char16_t* s, const char16_t** end, bool& erange);
double wcstod(const char* s, const char** end, bool& erange);
// wcstol(s, end, 10) with Windows' 32-bit long: past it ERANGE and
// INT32_MIN / INT32_MAX.
long wcstol32(const char16_t* s, const char16_t** end, bool& erange);
long wcstol32(const char* s, const char** end, bool& erange);

} // namespace oac::core::crt
