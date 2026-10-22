// crt_probe.exe — msvcr120.dll's math functions on a case file
// (tools/crt_probe/crt_case.h), for crt_cmp to compare with ours.
//
//   crt_probe.exe <cases> <results>
//
// Run in the CrossOver bottle. msvcr120.dll is loaded by name, as acs.exe's
// import is resolved there — whatever the bottle gives (a Wine builtin or a
// native copy), which is what the measured original computes with.

#include "crt_case.h"

#include <windows.h>

#include <cstdio>
#include <cstring>
#include <vector>

using namespace oac::crt;

int main(int argc, char** argv) {
    if (argc != 3) {
        std::fprintf(stderr, "usage: crt_probe.exe <cases> <results>\n");
        return 2;
    }
    HMODULE m = LoadLibraryA("msvcr120.dll");
    if (!m) {
        std::fprintf(stderr, "cannot load msvcr120.dll (%lu)\n", GetLastError());
        return 1;
    }
    char path[MAX_PATH] = {};
    GetModuleFileNameA(m, path, MAX_PATH);
    std::printf("msvcr120.dll: %s\n", path);
    void* fn[kFunctionCount];
    for (int i = 0; i < kFunctionCount; ++i) {
        fn[i] = reinterpret_cast<void*>(GetProcAddress(m, kFunctions[i].name));
        if (!fn[i]) std::printf("no export %s\n", kFunctions[i].name);
    }
    FILE* in = std::fopen(argv[1], "rb");
    if (!in) return 1;
    char magic[8];
    std::uint32_t n = 0;
    if (std::fread(magic, 1, 8, in) != 8 || std::memcmp(magic, "OACRTC01", 8) != 0 || std::fread(&n, 4, 1, in) != 1) return 1;
    std::vector<Record> recs(n);
    if (std::fread(recs.data(), sizeof(Record), n, in) != n) return 1;
    std::fclose(in);
    std::vector<std::uint64_t> out(n, 0);
    for (std::uint32_t k = 0; k < n; ++k) {
        const Record& r = recs[k];
        if (r.function >= static_cast<std::uint32_t>(kFunctionCount) || !fn[r.function]) continue;
        const Function& f = kFunctions[r.function];
        if (f.isDouble) {
            double v = f.arity == 1 ? reinterpret_cast<double (*)(double)>(fn[r.function])(r.a)
                                    : reinterpret_cast<double (*)(double, double)>(fn[r.function])(r.a, r.b);
            std::memcpy(&out[k], &v, 8);
        } else {
            const float a = static_cast<float>(r.a), b = static_cast<float>(r.b);
            float v = f.arity == 1 ? reinterpret_cast<float (*)(float)>(fn[r.function])(a)
                                   : reinterpret_cast<float (*)(float, float)>(fn[r.function])(a, b);
            std::uint32_t bits;
            std::memcpy(&bits, &v, 4);
            out[k] = bits;
        }
    }
    FILE* o = std::fopen(argv[2], "wb");
    if (!o) return 1;
    std::fwrite("OACRTR01", 1, 8, o);
    std::fwrite(&n, 4, 1, o);
    std::fwrite(out.data(), 8, n, o);
    std::fclose(o);
    std::printf("%u records -> %s\n", n, argv[2]);
    return 0;
}
