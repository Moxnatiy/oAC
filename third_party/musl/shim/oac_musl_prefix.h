/* OpenAsetto: every musl math symbol is renamed oac_musl_<name>, so the
   library links beside the platform libm (OPENASETTO_CHANGES.md). */
#pragma once
#define hidden __attribute__((visibility("hidden")))
#define sinf oac_musl_sinf
#define cosf oac_musl_cosf
#define tanf oac_musl_tanf
#define asinf oac_musl_asinf
#define acosf oac_musl_acosf
#define atanf oac_musl_atanf
#define atan2f oac_musl_atan2f
#define powf oac_musl_powf
#define expf oac_musl_expf
#define logf oac_musl_logf
#define log10f oac_musl_log10f
#define sqrtf oac_musl_sqrtf
#define fabsf oac_musl_fabsf
#define scalbnf oac_musl_scalbnf
#define sin oac_musl_sin
#define cos oac_musl_cos
#define tan oac_musl_tan
#define asin oac_musl_asin
#define acos oac_musl_acos
#define atan oac_musl_atan
#define atan2 oac_musl_atan2
#define exp oac_musl_exp
#define log oac_musl_log
#define log10 oac_musl_log10
#define pow oac_musl_pow
#define sqrt oac_musl_sqrt
#define fabs oac_musl_fabs
#define scalbn oac_musl_scalbn
#define __rem_pio2f oac_musl___rem_pio2f
/* OpenAsetto: msvcr120 (x86-64) has no FMA path: musl's __FP_FAST_FMA branches
   (log.c, pow.c) are taken only where the compiler defines it, e.g. arm64. */
#undef __FP_FAST_FMA
#undef __FP_FAST_FMAF
