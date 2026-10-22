#pragma once

// The C runtime's math as the original computes it (CLAUDE.md rule 14).
// acs.exe imports these from MSVCR120.dll; the reference is that DLL as the
// CrossOver bottle resolves it — Wine's builtin msvcr120 (decided by the
// maintainer 2026-10-22), which equals Microsoft's own bit for bit. The
// physics calls these, never std::sin & co., so the last bits follow it.
//
// Every function here equals msvcr120 on tools/crt_probe's 100 000 inputs
// (third_party/musl/OPENASETTO_CHANGES.md). sqrt, fabs, fmod,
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

namespace msvc {
float sinf(float x);
float cosf(float x);
float asinf(float x);
float acosf(float x);
} // namespace msvc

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

// Where msvcr120 differs from musl (by 1 ulp on part of the inputs): sinf,
// cosf (Taylor kernels), asinf, acosf (another rational approximation) —
// src/core/src/msvcrt_math.cpp, written from msvcr120's measured behaviour.
// The bottle's (Wine's) results equal Microsoft's own msvcr120.dll bit for
// bit on every recorded input.
inline float sinf(float x) { return msvc::sinf(x); }
inline float cosf(float x) { return msvc::cosf(x); }
inline float asinf(float x) { return msvc::asinf(x); }
inline float acosf(float x) { return msvc::acosf(x); }
// musl's log with its FMA branch off (oac_musl_prefix.h: x86-64's msvcr120
// has none; on arm64 the compiler would take it) — identical.
inline double log(double x) { return oac_musl_log(x); }

} // namespace oac::crt
