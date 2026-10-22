# musl math in OpenAsetto

Source: musl 1.2.5 (`musl-1.2.5.tar.gz` from musl.libc.org, sha256
`a9a118bbe84d8764da0ea0d28b3ab3fae8477fc7e4085d90102b8596fc7c75e4`), MIT
(`COPYRIGHT`). Only `src/math` files the engine calls, their helpers and
data tables, and `src/internal/libm.h`, are copied; `arch/generic/fp_arch.h`
is in `shim/`.

## Changes

* None to the copied files.
* `shim/endian.h`, `shim/features.h`: stand-ins for musl's own headers
  (little-endian; `hidden` comes from the prefix header).
* `shim/oac_musl_prefix.h`, force-included: every public name becomes
  `oac_musl_<name>` so the library links beside the platform's libm.
* Built with `-ffp-contract=off` (oac_fp): Wine's build has no FMA — musl
  compiled with contraction on arm64 matches the bottle *less* (measured).
  MSVC builds of this library are not tried yet.

## Against the bottle's msvcr120 (Wine builtin, CrossOver 26.3)

`tools/crt_probe`, 100 000 inputs per function (`crt_cmp gen`, seed
20261022), 2026-10-22:

| identical bit for bit | differ |
|---|---|
| `tanf`, `atanf`, `atan2f`, `powf`, `expf`, `logf`, `log10f`, `sqrtf`; `sin`, `cos`, `tan`, `asin`, `acos`, `atan`, `exp`, `pow`, `sqrt` (and `fmodf`, `floor(f)`, `ceil(f)` from the platform) | `asinf` 8 923, `acosf` 2 094, `sinf` 58, `cosf` 53, `log` 2 — each by 1 ulp; the same files in musl 1.1.24, 1.2.0, 1.2.2, 1.2.3, 1.2.4; Microsoft's own msvcr120.dll gives the same results as Wine (docs/research/03-car-at-rest.md, nineteenth pass), so these are MSVC's behaviour |

Not measured: `atan2`, `log10` (double; acs.exe does not import them).

## 2026-10-22: the FMA branch off; four functions replaced

* `shim/oac_musl_prefix.h` undefines `__FP_FAST_FMA` / `__FP_FAST_FMAF`:
  clang defines them on arm64, and `log.c` / `log_data.c` / `pow.c` then take
  an FMA branch that x86-64's msvcr120 does not have. With it off `log`
  equals msvcr120 on every recorded input (it differed on 2 of 100 000).
* `__rem_pio2f` is renamed `oac_musl___rem_pio2f`, for
  `src/core/src/msvcrt_math.cpp`.
* `sinf`, `cosf`, `asinf`, `acosf` are no longer taken from here:
  `core/crt.h` calls `src/core/src/msvcrt_math.cpp` (msvcr120's kernels and
  rational approximation, written from its measured behaviour). All 27
  functions now equal Microsoft's msvcr120 on all 2 700 000 records.
