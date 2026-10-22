#pragma once

// The C runtime's math as the original computes it (CLAUDE.md rule 14).
// acs.exe imports these from MSVCR120.dll; the reference is that DLL as the
// CrossOver bottle resolves it — Wine's builtin msvcr120, whose math is
// musl's (decided by the maintainer 2026-10-22). The physics calls these,
// never std::sin & co., so the last bits follow the reference.
//
// Each function says how it compares with the bottle on tools/crt_probe's
// 100 000 inputs (third_party/musl/OPENASETTO_CHANGES.md). sqrt, fabs, fmod,
// floor and ceil are exact everywhere and stay std::.

extern "C" {
float oac_musl_sinf(float);
float oac_musl_cosf(float);
float oac_musl_tanf(float);
float oac_musl_asinf(float);
float oac_musl_acosf(float);
float oac_musl_atanf(float);
float oac_musl_atan2f(float, float);
float oac_musl_powf(float, float);
float oac_musl_expf(float);
float oac_musl_logf(float);
float oac_musl_log10f(float);
double oac_musl_sin(double);
double oac_musl_cos(double);
double oac_musl_tan(double);
double oac_musl_asin(double);
double oac_musl_acos(double);
double oac_musl_atan(double);
double oac_musl_exp(double);
double oac_musl_log(double);
double oac_musl_pow(double, double);
}

namespace oac::crt {

// Identical to the bottle bit for bit.
inline float tanf(float x) { return oac_musl_tanf(x); }
inline float atanf(float x) { return oac_musl_atanf(x); }
inline float atan2f(float y, float x) { return oac_musl_atan2f(y, x); }
inline float powf(float x, float y) { return oac_musl_powf(x, y); }
inline float expf(float x) { return oac_musl_expf(x); }
inline float logf(float x) { return oac_musl_logf(x); }
inline float log10f(float x) { return oac_musl_log10f(x); }
inline double sin(double x) { return oac_musl_sin(x); }
inline double cos(double x) { return oac_musl_cos(x); }
inline double tan(double x) { return oac_musl_tan(x); }
inline double asin(double x) { return oac_musl_asin(x); }
inline double acos(double x) { return oac_musl_acos(x); }
inline double atan(double x) { return oac_musl_atan(x); }
inline double exp(double x) { return oac_musl_exp(x); }
inline double pow(double x, double y) { return oac_musl_pow(x, y); }

// NOT yet identical: these differ from the bottle by 1 ulp on part of the
// inputs (sinf 0.06 %, cosf 0.05 %, asinf 8.9 %, acosf 2.1 %, log 2 of
// 100 000). The bottle's (Wine's) results equal Microsoft's own msvcr120.dll
// bit for bit on every recorded input, so this is MSVC's behaviour, not a
// Wine change. musl's until that rule is known.
inline float sinf(float x) { return oac_musl_sinf(x); }
inline float cosf(float x) { return oac_musl_cosf(x); }
inline float asinf(float x) { return oac_musl_asinf(x); }
inline float acosf(float x) { return oac_musl_acosf(x); }
inline double log(double x) { return oac_musl_log(x); }

} // namespace oac::crt
