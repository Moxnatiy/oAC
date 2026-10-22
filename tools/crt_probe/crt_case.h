#pragma once

// The case format shared by crt_probe.exe (in the bottle) and crt_cmp (here):
// which C runtime math function, and its inputs, record by record.
//
//   file: "OACRTC01", u32 count, then count records
//   record: u32 function (kFunctions' index), then its arguments — two
//           floats for a float function, two doubles for a double one (the
//           second unused for one-argument functions)
//   result file: "OACRTR01", u32 count, then one u64 per record (a float's
//           bits in the low 32, or a double's bits)

#include <cstdint>

namespace oac::crt {

struct Function {
    const char* name; // the export of msvcr120.dll, and the libm function
    bool isDouble;
    int arity;
};

// acs.exe's math imports from MSVCR120.dll (tools/pe_info.py --imports),
// those that compute a value.
inline constexpr Function kFunctions[] = {
    {"sinf", false, 1},  {"cosf", false, 1},  {"tanf", false, 1},  {"asinf", false, 1}, {"acosf", false, 1},
    {"atanf", false, 1}, {"atan2f", false, 2}, {"powf", false, 2}, {"expf", false, 1},  {"logf", false, 1},
    {"log10f", false, 1}, {"sqrtf", false, 1}, {"fmodf", false, 2}, {"floorf", false, 1}, {"ceilf", false, 1},
    {"sin", true, 1},    {"cos", true, 1},    {"tan", true, 1},    {"asin", true, 1},   {"acos", true, 1},
    {"atan", true, 1},   {"exp", true, 1},    {"log", true, 1},    {"pow", true, 2},    {"sqrt", true, 1},
    {"floor", true, 1},  {"ceil", true, 1},
};
inline constexpr int kFunctionCount = sizeof(kFunctions) / sizeof(kFunctions[0]);

struct Record {
    std::uint32_t function;
    std::uint32_t pad;
    double a, b; // a float function's arguments are stored as doubles that hold them exactly
};

} // namespace oac::crt
