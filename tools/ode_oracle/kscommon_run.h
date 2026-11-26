#pragma once

// ode_oracle.exe --kscommon <cases> <results>: acs.exe's own ksCommon
// functions on kscommon_case.h's cases (in the bottle; acs.exe mapped as
// for every op, its MSVCR120, MSVCP120 and KERNEL32 imports filled — the C
// and C++ runtimes, no game DLL). Objects cross in MSVC 2013's x64 layouts:
// std::basic_string {union {buf[16 / sizeof(T)], ptr}, size, capacity},
// std::vector {first, last, end}. Buffers are MSVCR120's malloc, so that
// acs.exe's operator delete frees them.
//
// Included by main.cpp after `at()`.

#include "kscommon_case.h"

#include <fstream>
#include <string>

namespace ksrun {

using namespace oac::kscase;

struct MsW {
    union {
        char16_t buf[8];
        char16_t* ptr;
    };
    std::uint64_t size;
    std::uint64_t cap;
};
struct MsS {
    union {
        char buf[16];
        char* ptr;
    };
    std::uint64_t size;
    std::uint64_t cap;
};
struct MsVec {
    char* first;
    char* last;
    char* end;
};
static_assert(sizeof(MsW) == 0x20 && sizeof(MsS) == 0x20 && sizeof(MsVec) == 0x18);

void* (*g_malloc)(std::size_t) = nullptr;
double (*g_wcstod)(const wchar_t*, wchar_t**) = nullptr;
long (*g_wcstol)(const wchar_t*, wchar_t**, int) = nullptr;
int* (*g_errno)() = nullptr;

MsW makeW(const std::u16string& s) {
    MsW m{};
    m.size = s.size();
    if (s.size() <= 7) {
        m.cap = 7;
        std::memcpy(m.buf, s.data(), s.size() * 2);
        m.buf[s.size()] = 0;
    } else {
        m.cap = s.size();
        m.ptr = static_cast<char16_t*>(g_malloc((s.size() + 1) * 2));
        std::memcpy(m.ptr, s.data(), s.size() * 2);
        m.ptr[s.size()] = 0;
    }
    return m;
}
MsW emptyW() { return makeW(u""); }
std::u16string readW(const MsW& m) {
    const char16_t* p = m.cap > 7 ? m.ptr : m.buf;
    return std::u16string(p, static_cast<std::size_t>(m.size));
}
MsS makeS(const std::string& s) {
    MsS m{};
    m.size = s.size();
    if (s.size() <= 15) {
        m.cap = 15;
        std::memcpy(m.buf, s.data(), s.size());
        m.buf[s.size()] = 0;
    } else {
        m.cap = s.size();
        m.ptr = static_cast<char*>(g_malloc(s.size() + 1));
        std::memcpy(m.ptr, s.data(), s.size());
        m.ptr[s.size()] = 0;
    }
    return m;
}
std::string readS(const MsS& m) {
    const char* p = m.cap > 15 ? m.ptr : m.buf;
    return std::string(p, static_cast<std::size_t>(m.size));
}

template <class F> F fn(std::uintptr_t va) { return reinterpret_cast<F>(at(va)); }

// One case → its result tokens, or "!" when the function is not known.
std::string runCase(const std::vector<Token>& a, const std::string& name) {
    using P = void*;
    if (name == "s2w") {
        MsS in = makeS(a[0].b);
        MsW out{};
        fn<P (*)(MsW*, MsS*)>(0x140232090)(&out, &in);
        return w(readW(out));
    }
    if (name == "w2s") {
        MsW in = makeW(a[0].w);
        MsS out{};
        fn<P (*)(MsS*, MsW*)>(0x1402321b0)(&out, &in);
        const std::string s = readS(out);
        return b(s.data(), s.size());
    }
    if (name == "dec") {
        MsW out{};
        fn<P (*)(MsW*, const char*, int)>(0x140238df0)(&out, a[0].b.data(), static_cast<int>(a[0].b.size()));
        return w(readW(out));
    }
    if (name == "enc") {
        MsVec out{};
        fn<P (*)(MsVec*, const char16_t*, int)>(0x140238f40)(&out, a[0].w.data(), static_cast<int>(a[0].w.size()));
        return b(out.first, static_cast<std::size_t>(out.last - out.first));
    }
    if (name == "esc" || name == "trim" || name == "fname" || name == "fpath" || name == "fnoext") {
        const std::uintptr_t va = name == "esc" ? 0x140239030 : name == "trim" ? 0x1402396f0 : name == "fname" ? 0x140230910
                                  : name == "fpath"                                                         ? 0x140231bc0
                                                                                                            : 0x1402309b0;
        MsW in = makeW(a[0].w);
        MsW out{};
        fn<P (*)(MsW*, MsW*)>(va)(&out, &in);
        return w(readW(out));
    }
    if (name == "rep") {
        MsW s = makeW(a[0].w), from = makeW(a[1].w), to = makeW(a[2].w);
        MsW out{};
        fn<P (*)(MsW*, MsW*, MsW*, MsW*)>(0x1402392c0)(&out, &s, &from, &to);
        return w(readW(out));
    }
    if (name == "split") {
        MsW s = makeW(a[0].w), dl = makeW(a[1].w);
        MsVec out{};
        fn<P (*)(MsVec*, MsW*, MsW*)>(0x1402393b0)(&out, &s, &dl);
        std::string r = i((out.last - out.first) / 0x20);
        for (char* p = out.first; p != out.last; p += 0x20) r += " " + w(readW(*reinterpret_cast<MsW*>(p)));
        return r;
    }
    if (name == "illegal") {
        MsW in = makeW(a[0].w);
        const bool r = fn<bool (*)(MsW*)>(0x140230520)(&in);
        return i(r ? 1 : 0);
    }
    if (name == "md5") {
        MsVec in{};
        in.first = static_cast<char*>(g_malloc(a[0].b.size() + 1));
        std::memcpy(in.first, a[0].b.data(), a[0].b.size());
        in.last = in.end = in.first + a[0].b.size();
        alignas(8) unsigned char out[0x30] = {};
        fn<P (*)(void*, MsVec*)>(0x14023a180)(out, &in);
        return w(readW(*reinterpret_cast<MsW*>(out))) + " " + b(reinterpret_cast<char*>(out + 0x20), 16);
    }
    if (name == "pid") {
        float o[5];
        for (int k = 0; k < 5; ++k) o[k] = asFloat(a[static_cast<std::size_t>(k)].f);
        const float r = fn<float (*)(float*, float, float, float)>(0x14044e720)(o, asFloat(a[5].f), asFloat(a[6].f), asFloat(a[7].f));
        return f(r) + " " + f(o[3]) + " " + f(o[4]);
    }
    if (name == "kmh" || name == "mph") {
        float out = 0;
        fn<P (*)(float*, float)>(name == "kmh" ? 0x140239970 : 0x140239980)(&out, asFloat(a[0].f));
        return f(out);
    }
    if (name == "tokmh") {
        float s = asFloat(a[0].f);
        return f(fn<float (*)(float*)>(0x140058f50)(&s));
    }
    if (name == "isub") {
        unsigned char t[12] = {};
        t[0] = static_cast<unsigned char>(a[0].i);
        t[1] = static_cast<unsigned char>(a[1].i);
        const bool r = fn<bool (*)(void*, bool)>(0x14023b3a0)(t, a[2].i != 0);
        return i(r) + " " + i(t[0]) + " " + i(t[1]);
    }
    if (name == "steady") {
        float t[3] = {0, asFloat(a[0].f), asFloat(a[1].f)}; // state bytes, accumulator +4, limit +8
        const bool r = fn<bool (*)(void*, float, bool)>(0x14023b3c0)(t, asFloat(a[2].f), a[3].i != 0);
        return i(r) + " " + f(t[1]);
    }
    if (name == "jf" || name == "ji") {
        alignas(8) unsigned char v[0x30] = {};
        if (name == "jf") fn<P (*)(void*, float)>(0x14023cbb0)(v, asFloat(a[0].f));
        else fn<P (*)(void*, int)>(0x14023cb60)(v, static_cast<int>(a[0].i));
        return w(readW(*reinterpret_cast<MsW*>(v + 8)));
    }
    if (name == "jobj") {
        alignas(8) unsigned char obj[0x20] = {};
        fn<P (*)(void*)>(0x14023ca70)(obj);
        std::size_t k = 0;
        while (k + 2 < a.size()) {
            MsW key = makeW(a[k].w);
            const long long kind = a[k + 1].i;
            if (kind == 3) {
                alignas(8) unsigned char arr[0x20] = {};
                fn<P (*)(void*)>(0x14023c9a0)(arr);
                const long long count = a[k + 2].i;
                for (long long c = 0; c < count; ++c) {
                    alignas(8) unsigned char v[0x30] = {};
                    fn<P (*)(void*, float)>(0x14023cbb0)(v, asFloat(a[static_cast<std::size_t>(k + 3 + static_cast<std::size_t>(c))].f));
                    fn<void (*)(void*, void*)>(0x14023d100)(arr, v);
                }
                fn<void (*)(void*, MsW*, void*)>(0x14023d210)(obj, &key, arr);
                k += 3 + static_cast<std::size_t>(count);
            } else {
                alignas(8) unsigned char v[0x30] = {};
                if (kind == 0) {
                    MsW s = makeW(a[k + 2].w);
                    fn<P (*)(void*, MsW*)>(0x14023cb00)(v, &s);
                } else if (kind == 1) {
                    fn<P (*)(void*, float)>(0x14023cbb0)(v, asFloat(a[k + 2].f));
                } else {
                    fn<P (*)(void*, int)>(0x14023cb60)(v, static_cast<int>(a[k + 2].i));
                }
                fn<void (*)(void*, MsW*, void*)>(0x14023d280)(obj, &key, v);
                k += 3;
            }
        }
        struct {
            MsW result;
            void* root;
        } writer{emptyW(), obj};
        fn<void (*)(void*, void*, unsigned)>(0x14023e1f0)(&writer, obj, 0);
        return w(readW(writer.result));
    }
    if (name.rfind("ini", 0) == 0) {
        alignas(16) unsigned char r[0x68] = {};
        fn<P (*)(void*)>(0x140234010)(r);
        std::u16string text = a[0].w;
        if (name != "ini") text = u"[S]\nK=" + a[0].w;
        *reinterpret_cast<MsW*>(r + 0x48) = makeW(text);
        fn<void (*)(void*)>(0x140237680)(r);
        MsW S = makeW(u"S"), K = makeW(u"K");
        if (name == "ini") {
            MsVec secs{};
            fn<void (*)(void*, MsVec*)>(0x140235fc0)(r, &secs);
            std::string out = i((secs.last - secs.first) / 0x20);
            for (char* p = secs.first; p != secs.last; p += 0x20) {
                MsW* sec = reinterpret_cast<MsW*>(p);
                MsVec keys{};
                // getKeyes takes the section by value: the callee destroys
                // the copy it is given.
                MsW copy = makeW(readW(*sec));
                fn<void (*)(void*, MsW*, MsVec*)>(0x140235e10)(r, &copy, &keys);
                out += " " + w(readW(*sec)) + " " + i((keys.last - keys.first) / 0x20);
                for (char* q = keys.first; q != keys.last; q += 0x20) {
                    MsW* key = reinterpret_cast<MsW*>(q);
                    MsW val{};
                    fn<P (*)(void*, MsW*, MsW*, MsW*)>(0x1402360f0)(r, &val, sec, key);
                    out += " " + w(readW(*key)) + " " + w(readW(val));
                }
            }
            return out;
        }
        if (name == "inif") return f(fn<float (*)(void*, MsW*, MsW*)>(0x1402358c0)(r, &S, &K));
        if (name == "inii") return i(fn<int (*)(void*, MsW*, MsW*)>(0x140235c70)(r, &S, &K));
        if (name == "inih") return i(fn<int (*)(void*, MsW*, MsW*)>(0x140235a70)(r, &S, &K));
        if (name == "inif3") {
            float v[3];
            fn<P (*)(void*, float*, MsW*, MsW*)>(0x1402357a0)(r, v, &S, &K);
            return f(v[0]) + " " + f(v[1]) + " " + f(v[2]);
        }
        if (name == "inif4") {
            float v[4];
            fn<P (*)(void*, float*, MsW*, MsW*)>(0x140235860)(r, v, &S, &K);
            return f(v[0]) + " " + f(v[1]) + " " + f(v[2]) + " " + f(v[3]);
        }
    }
    if (name == "wcstod" || name == "wcstol") {
        std::u16string s = a[0].w;
        s.push_back(0);
        wchar_t* end = nullptr;
        *g_errno() = 0;
        const auto* p = reinterpret_cast<const wchar_t*>(s.data());
        if (name == "wcstod") {
            const double v = g_wcstod(p, &end);
            return d(v) + " " + i(end - p) + " " + i(*g_errno());
        }
        const long v = g_wcstol(p, &end, 10);
        return i(v) + " " + i(end - p) + " " + i(*g_errno());
    }
    return "!";
}

int run(const char* casesPath, const char* resultsPath) {
    HMODULE crt = GetModuleHandleA("MSVCR120.dll");
    auto proc = [crt](const char* n) { return reinterpret_cast<void*>(GetProcAddress(crt, n)); };
    g_malloc = reinterpret_cast<void* (*)(std::size_t)>(proc("malloc"));
    g_wcstod = reinterpret_cast<double (*)(const wchar_t*, wchar_t**)>(proc("wcstod"));
    g_wcstol = reinterpret_cast<long (*)(const wchar_t*, wchar_t**, int)>(proc("wcstol"));
    g_errno = reinterpret_cast<int* (*)()>(proc("_errno"));
    if (!g_malloc || !g_wcstod || !g_wcstol || !g_errno) {
        std::fprintf(stderr, "MSVCR120's malloc/wcstod/wcstol/_errno not found\n");
        return 1;
    }
    std::ifstream in(casesPath);
    std::FILE* out = std::fopen(resultsPath, "w");
    if (!in || !out) {
        std::fprintf(stderr, "cannot open %s or %s\n", casesPath, resultsPath);
        return 1;
    }
    std::string line;
    int n = 0;
    while (std::getline(in, line)) {
        const std::vector<std::string> parts = split(line);
        if (parts.empty()) continue;
        std::vector<Token> args(parts.size() - 1);
        for (std::size_t k = 1; k < parts.size(); ++k) parseToken(parts[k], args[k - 1]);
        const std::string r = runCase(args, parts[0]);
        std::fprintf(out, "%s\n", r.c_str());
        std::fflush(out); // a faulting case leaves every earlier result
        ++n;
    }
    std::fclose(out);
    std::printf("kscommon: %d cases\n", n);
    return 0;
}

} // namespace ksrun
