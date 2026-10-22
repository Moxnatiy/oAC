// crt_cmp — our C runtime's math (src/core's core/crt.h, the functions the
// physics calls) against msvcr120.dll's as the bottle resolves it
// (tools/crt_probe, crt_probe.exe).
//
//   crt_cmp gen <cases> [per-function count]   random inputs in each function's useful range
//   crt_cmp cmp <cases> <results>              ours on the same inputs; per function the
//                                              records that differ, with the largest ulp gap

#include "crt_case.h"

#include "core/crt.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>
#include <vector>

using namespace oac::crt;
namespace crt = oac::crt;

namespace {

double ours(const Record& r) {
    const Function& f = kFunctions[r.function];
    const std::string n = f.name;
    if (f.isDouble) {
        const double a = r.a, b = r.b;
        if (n == "sin") return crt::sin(a);
        if (n == "cos") return crt::cos(a);
        if (n == "tan") return crt::tan(a);
        if (n == "asin") return crt::asin(a);
        if (n == "acos") return crt::acos(a);
        if (n == "atan") return crt::atan(a);
        if (n == "exp") return crt::exp(a);
        if (n == "log") return crt::log(a);
        if (n == "pow") return crt::pow(a, b);
        if (n == "sqrt") return std::sqrt(a);
        if (n == "floor") return std::floor(a);
        if (n == "ceil") return std::ceil(a);
    }
    const float a = static_cast<float>(r.a), b = static_cast<float>(r.b);
    float v = 0;
    if (n == "sinf") v = crt::sinf(a);
    else if (n == "cosf") v = crt::cosf(a);
    else if (n == "tanf") v = crt::tanf(a);
    else if (n == "asinf") v = crt::asinf(a);
    else if (n == "acosf") v = crt::acosf(a);
    else if (n == "atanf") v = crt::atanf(a);
    else if (n == "atan2f") v = crt::atan2f(a, b);
    else if (n == "powf") v = crt::powf(a, b);
    else if (n == "expf") v = crt::expf(a);
    else if (n == "logf") v = crt::logf(a);
    else if (n == "log10f") v = crt::log10f(a);
    else if (n == "sqrtf") v = std::sqrt(a);
    else if (n == "fmodf") v = std::fmod(a, b);
    else if (n == "floorf") v = std::floor(a);
    else if (n == "ceilf") v = std::ceil(a);
    return v;
}

std::uint64_t bitsOf(const Record& r, double v) {
    if (kFunctions[r.function].isDouble) {
        std::uint64_t b;
        std::memcpy(&b, &v, 8);
        return b;
    }
    const float f = static_cast<float>(v);
    std::uint32_t b;
    std::memcpy(&b, &f, 4);
    return b;
}

long long ulpGap(std::uint64_t x, std::uint64_t y, bool isDouble) {
    if (isDouble) {
        auto key = [](std::uint64_t u) { return (u >> 63) ? -static_cast<long long>(u & 0x7fffffffffffffffULL) : static_cast<long long>(u); };
        return std::llabs(key(x) - key(y));
    }
    auto key = [](std::uint32_t u) { return (u >> 31) ? -static_cast<long long>(u & 0x7fffffffu) : static_cast<long long>(u); };
    return std::llabs(key(static_cast<std::uint32_t>(x)) - key(static_cast<std::uint32_t>(y)));
}

int gen(const char* path, int per) {
    std::mt19937_64 rng(20261022);
    std::uniform_real_distribution<double> u01(0.0, 1.0);
    // A value of random sign and magnitude 10^[lo, hi], as float when !d.
    auto mag = [&](double lo, double hi, bool d, bool sign) {
        double v = std::pow(10.0, lo + (hi - lo) * u01(rng));
        if (sign && u01(rng) < 0.5) v = -v;
        return d ? v : static_cast<double>(static_cast<float>(v));
    };
    std::vector<Record> recs;
    for (int f = 0; f < kFunctionCount; ++f) {
        const std::string n = kFunctions[f].name;
        const bool d = kFunctions[f].isDouble;
        for (int k = 0; k < per; ++k) {
            Record r{static_cast<std::uint32_t>(f), 0, 0.0, 0.0};
            if (n.rfind("asin", 0) == 0 || n.rfind("acos", 0) == 0) {
                r.a = 2.0 * u01(rng) - 1.0;
                if (!d) r.a = static_cast<float>(r.a);
            } else if (n.rfind("pow", 0) == 0) {
                r.a = mag(-4, 5, d, false);
                r.b = (u01(rng) < 0.3) ? mag(-3, 0.5, d, true) : (d ? 6.0 * u01(rng) - 3.0 : static_cast<float>(6.0 * u01(rng) - 3.0));
            } else if (n.rfind("exp", 0) == 0) {
                r.a = d ? 40.0 * u01(rng) - 20.0 : static_cast<float>(40.0 * u01(rng) - 20.0);
            } else if (n.rfind("log", 0) == 0 || n.rfind("sqrt", 0) == 0) {
                r.a = mag(-8, 6, d, false);
            } else if (n == "atan2f" || n.rfind("fmod", 0) == 0) {
                r.a = mag(-8, 4, d, true);
                r.b = mag(-8, 4, d, true);
            } else {
                r.a = mag(-8, 3, d, true); // sin cos tan atan floor ceil: most of it within a few turns
            }
            recs.push_back(r);
        }
    }
    FILE* o = std::fopen(path, "wb");
    if (!o) return 1;
    const std::uint32_t n = static_cast<std::uint32_t>(recs.size());
    std::fwrite("OACRTC01", 1, 8, o);
    std::fwrite(&n, 4, 1, o);
    std::fwrite(recs.data(), sizeof(Record), n, o);
    std::fclose(o);
    std::printf("%u records (%d per function) -> %s\n", n, per, path);
    return 0;
}

// crt_cmp one <cases> <function> <a> [<b>]: a case of one record — a value
// taken from a run (strtod reads %a hex floats exactly).
int one(const char* path, const std::string& name, double a, double b) {
    for (int f = 0; f < kFunctionCount; ++f) {
        if (name != kFunctions[f].name) continue;
        const Record r{static_cast<std::uint32_t>(f), 0, a, b};
        FILE* o = std::fopen(path, "wb");
        if (!o) return 1;
        const std::uint32_t n = 1;
        std::fwrite("OACRTC01", 1, 8, o);
        std::fwrite(&n, 4, 1, o);
        std::fwrite(&r, sizeof(Record), 1, o);
        std::fclose(o);
        return 0;
    }
    std::fprintf(stderr, "unknown function %s\n", name.c_str());
    return 2;
}

int cmp(const char* casesPath, const char* resultsPath) {
    FILE* in = std::fopen(casesPath, "rb");
    FILE* rs = std::fopen(resultsPath, "rb");
    if (!in || !rs) return 1;
    char magic[8];
    std::uint32_t n = 0, m = 0;
    if (std::fread(magic, 1, 8, in) != 8 || std::fread(&n, 4, 1, in) != 1) return 1;
    std::vector<Record> recs(n);
    if (std::fread(recs.data(), sizeof(Record), n, in) != n) return 1;
    if (std::fread(magic, 1, 8, rs) != 8 || std::memcmp(magic, "OACRTR01", 8) != 0 || std::fread(&m, 4, 1, rs) != 1 || m != n) return 1;
    std::vector<std::uint64_t> theirs(n);
    if (std::fread(theirs.data(), 8, n, rs) != n) return 1;
    std::vector<int> count(kFunctionCount, 0), diff(kFunctionCount, 0);
    std::vector<long long> worst(kFunctionCount, 0);
    std::vector<int> firstShown(kFunctionCount, 0);
    for (std::uint32_t k = 0; k < n; ++k) {
        const Record& r = recs[k];
        const bool d = kFunctions[r.function].isDouble;
        ++count[r.function];
        const std::uint64_t mine = bitsOf(r, ours(r));
        if (mine == theirs[k]) continue;
        ++diff[r.function];
        const long long g = ulpGap(mine, theirs[k], d);
        if (g > worst[r.function]) worst[r.function] = g;
        if (firstShown[r.function]++ < 2) {
            if (d) {
                double t;
                std::memcpy(&t, &theirs[k], 8);
                std::printf("  %s(%.17g, %.17g): ours %.17g  msvcr120 %.17g\n", kFunctions[r.function].name, r.a, r.b, ours(r), t);
            } else {
                float t;
                const std::uint32_t b = static_cast<std::uint32_t>(theirs[k]);
                std::memcpy(&t, &b, 4);
                std::printf("  %s(%.9g, %.9g): ours %.9g  msvcr120 %.9g\n", kFunctions[r.function].name, r.a, r.b,
                            static_cast<float>(ours(r)), t);
            }
        }
    }
    int total = 0;
    for (int f = 0; f < kFunctionCount; ++f) {
        if (!count[f]) continue;
        std::printf("%-7s %7d records, %7d differ (max %lld ulp)\n", kFunctions[f].name, count[f], diff[f], worst[f]);
        total += diff[f];
    }
    std::printf("%d of %u records differ\n", total, n);
    return total ? 1 : 0;
}

} // namespace

int main(int argc, char** argv) {
    if (argc >= 3 && std::string(argv[1]) == "gen") return gen(argv[2], argc > 3 ? std::atoi(argv[3]) : 100000);
    if (argc == 4 && std::string(argv[1]) == "cmp") return cmp(argv[2], argv[3]);
    if ((argc == 5 || argc == 6) && std::string(argv[1]) == "one")
        return one(argv[2], argv[3], std::strtod(argv[4], nullptr), argc == 6 ? std::strtod(argv[5], nullptr) : 0.0);
    std::fprintf(stderr, "usage: crt_cmp gen <cases> [count] | crt_cmp cmp <cases> <results> | crt_cmp one <cases> <function> <a> [<b>]\n");
    return 2;
}
