// kscommon_cmp — ksCommon's port against acs.exe's own functions.
//
//   kscommon_cmp gen <cases> [seed]      the cases (tools/ode_oracle/kscommon_case.h)
//   ode_oracle.exe <acs.exe> --kscommon <cases> <results>     in the bottle
//   kscommon_cmp cmp <cases> <results>   ours on every case, compared token
//                                        for token; per function: cases,
//                                        differing, the first differences
//
// The cases avoid what makes the original throw (stof / stoi of a value
// with no number or out of range, getVector2 without its tokens): those
// paths end the original's process.

#include "kscommon_case.h"

#include "kscommon/ini_reader.h"
#include "kscommon/json_writer.h"
#include "kscommon/md5_checksum.h"
#include "kscommon/path.h"
#include "kscommon/pid_controller.h"
#include "kscommon/speed.h"
#include "kscommon/string_utility.h"
#include "kscommon/trigger.h"

#include <cmath>
#include <cstdio>
#include <fstream>
#include <map>
#include <random>
#include <string>
#include <vector>

using namespace oac;
using namespace oac::kscase;

namespace {

// ---- ours ------------------------------------------------------------------

std::string ours(const std::string& name, const std::vector<Token>& a) {
    if (name == "s2w") return w(ks::string2wstring(a[0].b));
    if (name == "w2s") {
        const std::string s = ks::wstring2string(a[0].w);
        return b(s.data(), s.size());
    }
    if (name == "dec") return w(ks::ksDecodeUtf8(a[0].b.data(), static_cast<int>(a[0].b.size())));
    if (name == "enc") {
        const std::vector<char> v = ks::ksEncodeUtf8(a[0].w);
        return b(v.data(), v.size());
    }
    if (name == "esc") return w(ks::ksEscapeJsonDoubleQuotesAndBackslash(a[0].w));
    if (name == "trim") return w(ks::ksTrim(a[0].w));
    if (name == "fname") return w(ks::Path::getFileName(a[0].w));
    if (name == "fpath") return w(ks::Path::getPath(a[0].w));
    if (name == "fnoext") return w(ks::Path::getFileNameWithoutExtension(a[0].w));
    if (name == "rep") return w(ks::ksReplaceStringW(a[0].w, a[1].w, a[2].w));
    if (name == "split") {
        const auto parts = ks::ksSplitString(a[0].w, a[1].w);
        std::string r = i(static_cast<long long>(parts.size()));
        for (const auto& p : parts) r += " " + w(p);
        return r;
    }
    if (name == "illegal") return i(ks::Path::doesFilenameContainsIllegalChar(a[0].w) ? 1 : 0);
    if (name == "md5") {
        const ks::MD5Result r = ks::md5(std::vector<char>(a[0].b.begin(), a[0].b.end()));
        return w(r.hexRepresentation) + " " + b(reinterpret_cast<const char*>(r.result), 16);
    }
    if (name == "pid") {
        ks::PIDController p;
        p.P = asFloat(a[0].f);
        p.I = asFloat(a[1].f);
        p.D = asFloat(a[2].f);
        p.currentError = asFloat(a[3].f);
        p.integral = asFloat(a[4].f);
        const float r = p.eval(asFloat(a[5].f), asFloat(a[6].f), asFloat(a[7].f));
        return f(r) + " " + f(p.currentError) + " " + f(p.integral);
    }
    if (name == "kmh") return f(ks::Speed::fromKMH(asFloat(a[0].f)).value);
    if (name == "mph") return f(ks::Speed::fromMPH(asFloat(a[0].f)).value);
    if (name == "tokmh") return f(ks::Speed(asFloat(a[0].f)).kmh());
    if (name == "isub") {
        ks::Trigger t;
        t.state = a[0].i != 0;
        t.lastState = a[1].i != 0;
        const bool r = t.ignoreSubsequentTrue(a[2].i != 0);
        return i(r) + " " + i(t.state) + " " + i(t.lastState);
    }
    if (name == "steady") {
        ks::Trigger t;
        t.accumulator = asFloat(a[0].f);
        t.accumulatorLimit = asFloat(a[1].f);
        const bool r = t.keepSteady(asFloat(a[2].f), a[3].i != 0);
        return i(r) + " " + f(t.accumulator);
    }
    if (name == "jf") return w(ks::jsonwriter::Value(asFloat(a[0].f)).valueStr);
    if (name == "ji") return w(ks::jsonwriter::Value(static_cast<int>(a[0].i)).valueStr);
    if (name == "jobj") {
        ks::jsonwriter::Object obj;
        std::size_t k = 0;
        while (k + 2 < a.size()) {
            const long long kind = a[k + 1].i;
            if (kind == 3) {
                ks::jsonwriter::Array arr;
                const long long count = a[k + 2].i;
                for (long long c = 0; c < count; ++c)
                    arr.Add(ks::jsonwriter::Value(asFloat(a[k + 3 + static_cast<std::size_t>(c)].f)));
                obj.Add(a[k].w, static_cast<const ks::jsonwriter::Node&>(arr));
                k += 3 + static_cast<std::size_t>(count);
            } else {
                if (kind == 0) obj.Add(a[k].w, ks::jsonwriter::Value(a[k + 2].w));
                else if (kind == 1) obj.Add(a[k].w, ks::jsonwriter::Value(asFloat(a[k + 2].f)));
                else obj.Add(a[k].w, ks::jsonwriter::Value(static_cast<int>(a[k + 2].i)));
                k += 3;
            }
        }
        ks::jsonwriter::Writer wr(obj);
        wr.writeObject(obj, 0);
        return w(wr.result);
    }
    if (name.rfind("ini", 0) == 0) {
        ks::INIReader r = ks::INIReader::fromText(name == "ini" ? a[0].w : u"[S]\nK=" + a[0].w);
        if (name == "ini") {
            std::vector<ks::wstring> secs;
            r.getSections(secs);
            std::string out = i(static_cast<long long>(secs.size()));
            for (const auto& s : secs) {
                std::vector<ks::wstring> keys;
                r.getKeyes(s, keys);
                out += " " + w(s) + " " + i(static_cast<long long>(keys.size()));
                for (const auto& key : keys) out += " " + w(key) + " " + w(r.getString(s, key));
            }
            return out;
        }
        if (name == "inif") return f(r.getFloat(u"S", u"K"));
        if (name == "inii") return i(r.getInt(u"S", u"K"));
        if (name == "inih") return i(r.getHex(u"S", u"K"));
        if (name == "inif3") {
            const auto v = r.getFloat3(u"S", u"K");
            return f(v.x) + " " + f(v.y) + " " + f(v.z);
        }
        if (name == "inif4") {
            const auto v = r.getFloat4(u"S", u"K");
            return f(v.x) + " " + f(v.y) + " " + f(v.z) + " " + f(v.w);
        }
    }
    if (name == "wcstod" || name == "wcstol") {
        const char16_t* p = a[0].w.c_str();
        const char16_t* end = nullptr;
        bool erange = false;
        if (name == "wcstod") {
            const double v = ks::ksWcstod(p, &end, erange);
            return d(v) + " " + i(end - p) + " " + i(erange ? 34 : 0);
        }
        const long v = ks::ksWcstol32(p, &end, erange);
        return i(v) + " " + i(end - p) + " " + i(erange ? 34 : 0);
    }
    return "!";
}

// ---- the cases ---------------------------------------------------------------

struct Gen {
    std::mt19937 rng;
    explicit Gen(unsigned seed) : rng(seed) {}
    int below(int n) { return static_cast<int>(rng() % static_cast<unsigned>(n)); }
    std::u16string pick(const std::u16string& alphabet, int maxLen) {
        std::u16string s;
        const int n = below(maxLen + 1);
        for (int k = 0; k < n; ++k) s.push_back(alphabet[static_cast<std::size_t>(below(static_cast<int>(alphabet.size())))]);
        return s;
    }
    float anyFloat() {
        switch (below(8)) {
        case 0: return asFloat(static_cast<std::uint32_t>(rng()));
        case 1: return static_cast<float>(below(2001) - 1000);
        case 2: return std::ldexp(static_cast<float>(rng() % 100000) / 1000.0f, below(60) - 30);
        case 3: return static_cast<float>(rng() % 1000000) / 997.0f;
        case 4: return -static_cast<float>(rng() % 100000) / 37.0f;
        case 5: return std::ldexp(1.0f, below(250) - 125);
        case 6: return static_cast<float>(rng() % 10) * 0.1f;
        default: return std::uniform_real_distribution<float>(-1e6f, 1e6f)(rng);
        }
    }
    std::string number() {
        char buf[64];
        switch (below(7)) {
        case 0: {
            float v = anyFloat();
            if (!std::isfinite(v)) v = 1.5f; // "inf"/"nan" make the original's stof throw
            std::snprintf(buf, sizeof buf, "%.*g", 1 + below(9), static_cast<double>(v));
            break;
        }
        case 1: std::snprintf(buf, sizeof buf, "%.*e", below(12), std::uniform_real_distribution<double>(-1e5, 1e5)(rng)); break;
        case 2: {
            std::string s;
            const int n = 1 + below(24);
            for (int k = 0; k < n; ++k) s.push_back(static_cast<char>('0' + below(10)));
            s.insert(static_cast<std::size_t>(below(n + 1)), ".");
            if (below(3) == 0) s += "e" + std::to_string(below(80) - 40);
            return (below(4) == 0 ? "-" : "") + s;
        }
        case 3: std::snprintf(buf, sizeof buf, "%d", below(200001) - 100000); break;
        case 4: std::snprintf(buf, sizeof buf, "%.17g", std::uniform_real_distribution<double>(-10, 10)(rng)); break;
        case 5: std::snprintf(buf, sizeof buf, "%.9g", static_cast<double>(std::ldexp(1.0f, below(240) - 120))); break;
        default: std::snprintf(buf, sizeof buf, "%.3f", std::uniform_real_distribution<double>(-1000, 1000)(rng)); break;
        }
        std::string s = buf;
        if (below(6) == 0) s = std::string(static_cast<std::size_t>(1 + below(3)), ' ') + s;
        if (below(8) == 0 && s[0] != '-' && s[0] != ' ') s = "+" + s; // "+-1" has no number: stof throws
        if (below(8) == 0) s += "x";
        return s;
    }
};

std::u16string u(const std::string& s) { return std::u16string(s.begin(), s.end()); }

void gen(const char* path, unsigned seed) {
    Gen g(seed);
    std::FILE* o = std::fopen(path, "w");
    auto line = [&](const std::string& s) { std::fprintf(o, "%s\n", s.c_str()); };
    const std::u16string text = u"ab .,/\\\"=;[]|() \t\r\n" + std::u16string(1, char16_t(0xe9)) + std::u16string(1, char16_t(0x20ac)) +
                                std::u16string(1, char16_t(0xd83d)) + std::u16string(1, char16_t(0xdc00));
    // UTF-8 decoding: random bytes with the edge forms.
    for (int k = 0; k < 4000; ++k) {
        std::string s;
        const int n = g.below(10);
        static const unsigned char edges[] = {0x00, 0x41, 0x7f, 0x80, 0xbf, 0xc0, 0xc1, 0xc2, 0xdf, 0xe0, 0xed, 0xef,
                                              0xf0, 0xf4, 0xf5, 0xf7, 0xf8, 0xfb, 0xfc, 0xfd, 0xfe, 0xff, 0x90, 0xa0};
        for (int j = 0; j < n; ++j)
            s.push_back(static_cast<char>(g.below(2) ? edges[g.below(sizeof edges)] : static_cast<unsigned char>(g.rng())));
        line("dec " + b(s.data(), s.size()));
    }
    for (int k = 0; k < 1500; ++k) {
        std::u16string s;
        const int n = g.below(8);
        for (int j = 0; j < n; ++j) s.push_back(static_cast<char16_t>(g.below(3) == 0 ? g.rng() & 0x7ff : g.rng() & 0xffff));
        line("enc " + w(s));
    }
    for (int k = 0; k < 800; ++k) {
        std::string s;
        const int n = g.below(12);
        for (int j = 0; j < n; ++j) s.push_back(static_cast<char>(g.rng()));
        line("s2w " + b(s.data(), s.size()));
        std::u16string ws;
        for (int j = 0; j < n; ++j) ws.push_back(static_cast<char16_t>(g.rng()));
        line("w2s " + w(ws));
    }
    for (int k = 0; k < 600; ++k) {
        line("esc " + w(g.pick(text, 12)));
        line("trim " + w(g.pick(u" \t\n\v\f\rab", 10)));
        line("fname " + w(g.pick(u"ab./\\:", 12)));
        line("fpath " + w(g.pick(u"ab./\\:", 12)));
        line("fnoext " + w(g.pick(u"ab./\\:", 12)));
        line("illegal " + w(g.pick(u"ab.\\/:?\"<>|*%$_", 4)));
        std::u16string from = g.pick(u"ab", 3);
        if (from.empty()) from = u"a";
        line("rep " + w(g.pick(u"abc", 12)) + " " + w(from) + " " + w(g.pick(u"abx", 3)));
        std::u16string dl = g.pick(u",| =", 2);
        if (dl.empty()) dl = u",";
        line("split " + w(g.pick(u"ab,| =", 14)) + " " + w(dl));
    }
    for (int k = 0; k < 400; ++k) {
        static const int lens[] = {0, 1, 3, 55, 56, 57, 63, 64, 65, 119, 120, 121, 128, 200};
        const int n = g.below(2) ? lens[g.below(14)] : g.below(300);
        std::string s;
        for (int j = 0; j < n; ++j) s.push_back(static_cast<char>(g.rng()));
        line("md5 " + b(s.data(), s.size()));
    }
    for (int k = 0; k < 3000; ++k) {
        std::string l = "pid";
        for (int j = 0; j < 8; ++j) {
            float v = g.anyFloat();
            if (j == 7 && g.below(10) == 0) v = 0.0f;
            l += " " + f(v);
        }
        line(l);
    }
    for (int k = 0; k < 1000; ++k) {
        line("kmh " + f(g.anyFloat()));
        line("mph " + f(g.anyFloat()));
        line("tokmh " + f(g.anyFloat()));
    }
    for (int k = 0; k < 200; ++k) {
        line("isub " + i(g.below(2)) + " " + i(g.below(2)) + " " + i(g.below(2)));
        const float acc = g.below(2) ? 0.0f : g.anyFloat();
        line("steady " + f(acc) + " " + f(g.anyFloat()) + " " + f(g.anyFloat()) + " " + i(g.below(2)));
    }
    for (int k = 0; k < 4000; ++k) line("jf " + f(g.anyFloat()));
    line("jf " + f(INFINITY));
    line("jf " + f(-INFINITY));
    line("jf " + f(NAN));
    line("jf " + f(-0.0f));
    for (const std::uint32_t nanBits : {0xffc00000u, 0x7fa00000u, 0xffa00000u, 0x7fffffffu, 0xffffffffu})
        line("jf " + f(asFloat(nanBits)));
    for (int k = 0; k < 500; ++k) line("ji " + i(static_cast<int>(g.rng())));
    for (int k = 0; k < 100; ++k) {
        std::string l = "jobj";
        const int n = g.below(5);
        for (int j = 0; j < n; ++j) {
            const int kind = g.below(4);
            l += " " + w(g.pick(u"ab\"", 4)) + " " + i(kind);
            if (kind == 0) l += " " + w(g.pick(text, 6));
            else if (kind == 1) l += " " + f(g.anyFloat());
            else if (kind == 2) l += " " + i(static_cast<int>(g.rng() % 1000));
            else {
                const int c = g.below(4);
                l += " " + i(c);
                for (int m = 0; m < c; ++m) l += " " + f(g.anyFloat());
            }
        }
        line(l);
    }
    for (int k = 0; k < 400; ++k) {
        std::u16string t;
        const int n = g.below(12);
        for (int j = 0; j < n; ++j) {
            switch (g.below(7)) {
            case 0: t += u"[" + g.pick(u"AB ", 3) + u"]"; break;
            case 1: t += u"]" + g.pick(u"AB", 2) + u"["; break;
            case 2: t += g.pick(u"ab ", 3) + u"=" + g.pick(u"12 .\t", 5); break;
            case 3: t += g.pick(u"ab", 2) + u"=" + g.pick(u"12", 2) + u";" + g.pick(u"c=", 3); break;
            case 4: t += u";" + g.pick(u"a=b", 4); break;
            case 5: t += g.pick(u"ab", 2) + u"= \r"; break;
            default: t += g.pick(u"ab=[]; ", 6); break;
            }
            t += g.below(4) == 0 ? u"\r\n" : u"\n";
        }
        line("ini " + w(t));
    }
    for (int k = 0; k < 6000; ++k) line("inif " + w(u(g.number())));
    for (int k = 0; k < 500; ++k) line("inii " + w(u(std::to_string(static_cast<int>(g.rng() % 2000001) - 1000000))));
    for (int k = 0; k < 300; ++k) {
        char buf[32];
        std::snprintf(buf, sizeof buf, g.below(2) ? "0x%x" : "%X", static_cast<unsigned>(g.rng() & 0x7fffffff));
        line("inih " + w(u(buf)));
    }
    for (int k = 0; k < 800; ++k) {
        std::string v = g.number();
        const int parts = g.below(5);
        // No ",,": the last token of getVector3/4 is the rest of the value
        // (L"\n\r" / L"\n"), and ",x" makes the original's stof throw.
        for (int j = 1; j < parts; ++j) v += "," + g.number();
        line((g.below(2) ? "inif3 " : "inif4 ") + w(u(v)));
    }
    for (int k = 0; k < 3000; ++k) line("wcstod " + w(u(g.number())));
    static const char* odd[] = {"inf", "INF", "-inf", "nan", "NaN", "infinity", "0x1p3", "0x10", "1e400", "1e-400",
                                "  .5", ".", "-", "+.e1", "1e", "1e+", "4.9e-324", "2.2250738585072014e-308", "1,5", "\t7"};
    for (const char* s : odd) line("wcstod " + w(u(s)));
    for (int k = 0; k < 500; ++k) line("wcstol " + w(u(std::to_string(static_cast<long long>(g.rng()) * (g.below(2) ? 1 : -3)))));
    static const char* oddl[] = {"2147483647", "2147483648", "-2147483648", "-2147483649", " 12x", "+5", "-", "0x10", ""};
    for (const char* s : oddl) line("wcstol " + w(u(s)));
    std::fclose(o);
}

int cmp(const char* casesPath, const char* resultsPath) {
    std::ifstream cases(casesPath), results(resultsPath);
    std::string c, r;
    std::map<std::string, std::pair<int, int>> stats; // cases, differing
    std::map<std::string, int> shown;
    int total = 0, bad = 0;
    while (std::getline(cases, c)) {
        if (!std::getline(results, r)) {
            std::printf("results end after %d cases (the original faulted on the next: %s)\n", total, c.substr(0, 120).c_str());
            break;
        }
        if (!r.empty() && r.back() == '\r') r.pop_back(); // written in text mode under Windows
        const auto parts = split(c);
        std::vector<Token> args(parts.size() - 1);
        for (std::size_t k = 1; k < parts.size(); ++k) parseToken(parts[k], args[k - 1]);
        std::string o;
        try {
            o = ours(parts[0], args);
        } catch (const std::exception& e) {
            o = std::string("threw ") + e.what();
        }
        auto& st = stats[parts[0]];
        ++st.first;
        ++total;
        if (o != r) {
            ++st.second;
            ++bad;
            if (shown[parts[0]]++ < 4)
                std::printf("DIFF %s\n  case %s\n  orig %s\n  ours %s\n", parts[0].c_str(), c.substr(0, 200).c_str(), r.substr(0, 200).c_str(),
                            o.substr(0, 200).c_str());
        }
    }
    for (const auto& [name, st] : stats) std::printf("%-8s %6d cases, %6d differ\n", name.c_str(), st.first, st.second);
    std::printf("total %d cases, %d differ\n", total, bad);
    return bad == 0 ? 0 : 1;
}

} // namespace

int main(int argc, char** argv) {
    if (argc >= 3 && std::string(argv[1]) == "gen") {
        gen(argv[2], argc > 3 ? static_cast<unsigned>(std::strtoul(argv[3], nullptr, 10)) : 1u);
        return 0;
    }
    if (argc == 4 && std::string(argv[1]) == "cmp") return cmp(argv[2], argv[3]);
    std::fprintf(stderr, "usage: kscommon_cmp gen <cases> [seed] | cmp <cases> <results>\n");
    return 2;
}
