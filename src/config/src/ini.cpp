#include "config/ini.h"

#include "core/crt_wcstod.h"

#include <cstdlib>
#include <fstream>
#include <iterator>

namespace oac::config {
namespace {

// trim2 (0x140238290): drop trailing " \t\r"; an all-blank string becomes empty.
void trim2(std::string& s) {
    const auto last = s.find_last_not_of(" \t\r");
    if (last == std::string::npos) {
        s.clear();
    } else {
        s.resize(last + 1);
    }
}

// std::stof's acceptance as acs.exe inlines it: msvcr120's wcstod
// (core/crt_wcstod.h — no inf/nan/hex, ERANGE as the bottle sets it) must
// consume at least one character; ERANGE is "out of range".
std::optional<double> stod(const std::string& s, bool& outOfRange) {
    outOfRange = false;
    const char* begin = s.c_str();
    const char* end = nullptr;
    bool erange = false;
    const double v = core::crt::wcstod(begin, &end, erange);
    if (end == begin) {
        return std::nullopt;
    }
    if (erange) {
        outOfRange = true;
        return std::nullopt;
    }
    return v;
}

} // namespace

Ini Ini::parse(std::string_view text, std::string filename) {
    Ini ini;
    ini.filename_ = std::move(filename);
    std::string current;
    std::size_t start = 0;
    while (start <= text.size()) {
        // getline(…, L'\n'): the last line has no '\n'; an empty tail after a
        // final '\n' is not a line.
        auto end = text.find('\n', start);
        if (end == std::string_view::npos) {
            if (start == text.size()) {
                break;
            }
            end = text.size();
        }
        const std::string_view line = text.substr(start, end - start);
        start = end + 1;

        const auto open = line.find('[');
        const auto close = line.find(']');
        if (open != std::string_view::npos && close != std::string_view::npos) {
            // substr(open + 1, close - open - 1); with ']' before '[' the
            // original's count goes negative and becomes "to the end".
            const auto count = close > open ? close - open - 1 : std::string_view::npos;
            current = std::string(line.substr(open + 1, count));
            ini.sections_[current].clear();
            continue;
        }
        const auto eq = line.find('=');
        const auto semi = line.find(';');
        if (eq == std::string_view::npos || current.empty() || (semi != std::string_view::npos && eq > semi)) {
            continue;
        }
        std::string key(line.substr(0, eq));
        std::string value(semi == std::string_view::npos ? line.substr(eq + 1) : line.substr(eq + 1, semi - eq - 1));
        trim2(value);
        auto& keys = ini.sections_[current];
        const auto it = keys.find(key);
        if (it == keys.end()) {
            keys.emplace(std::move(key), std::move(value));
        } else if (it->second.empty()) {
            it->second = std::move(value);
        } else {
            ini.report("ERROR: MULTIPLE KEY FOUND IN FILE " + ini.filename_ + " [" + current + "] " + key +
                       " STILL USING OLD VALUE: " + it->second);
        }
    }
    return ini;
}

std::optional<Ini> Ini::load(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        return std::nullopt;
    }
    const std::string text{std::istreambuf_iterator<char>(in), {}};
    return parse(text, path);
}

bool Ini::hasSection(const std::string& section) const { return sections_.count(section) != 0; }

bool Ini::hasKey(const std::string& section, const std::string& key) const {
    const auto s = sections_.find(section);
    return s != sections_.end() && s->second.count(key) != 0;
}

std::string Ini::getString(const std::string& section, const std::string& key) const {
    const auto s = sections_.find(section);
    if (s != sections_.end()) {
        const auto k = s->second.find(key);
        if (k != s->second.end()) {
            return k->second;
        }
    }
    report("KEY_NOT_FOUND: [" + section + "] " + key);
    return {};
}

std::optional<int> Ini::getInt(const std::string& section, const std::string& key) const {
    const auto value = getString(section, key);
    const char* begin = value.c_str();
    const char* end = nullptr;
    bool erange = false;
    // msvcr120's wcstol(…, 10) with a 32-bit long (core/crt_wcstod.h).
    const long v = core::crt::wcstol32(begin, &end, erange);
    if (end == begin) {
        report("invalid stoi argument: [" + section + "] " + key + " = " + value);
        return std::nullopt;
    }
    if (erange) {
        report("stoi argument out of range: [" + section + "] " + key + " = " + value);
        return std::nullopt;
    }
    return static_cast<int>(v);
}

std::optional<float> Ini::getFloat(const std::string& section, const std::string& key) const {
    const auto value = getString(section, key);
    bool outOfRange = false;
    const auto d = stod(value, outOfRange);
    if (!d) {
        report(std::string(outOfRange ? "stof argument out of range: [" : "invalid stof argument: [") + section + "] " + key +
               " = " + value);
        return std::nullopt;
    }
    return static_cast<float>(*d);
}

std::optional<core::vec3f> Ini::getVector3(const std::string& section, const std::string& key) const {
    const auto value = getString(section, key);
    if (value.size() > 1256) {
        report("ERROR: STRING_LONGER_THAN_1256 [" + section + "] " + key);
        return std::nullopt;
    }
    // Tokens 1 and 2 by wcstok_s(…, L","), token 3 by L"\n\r" — the rest of
    // the value, commas included ("1,2,3,4" gives 3: stof stops at the
    // comma). Measured against acs.exe's getVector3 (0x140236540,
    // tools/kscommon_cmp `inif3`); ks::INIReader has the whole rule.
    std::vector<std::string> parts;
    std::size_t i = 0;
    for (int n = 0; n < 3; ++n) {
        const char* delims = n < 2 ? "," : "\n\r";
        const auto start = value.find_first_not_of(delims, i);
        if (start == std::string::npos) break;
        auto stop = value.find_first_of(delims, start);
        if (stop == std::string::npos) stop = value.size();
        parts.emplace_back(value.substr(start, stop - start));
        i = stop == value.size() ? stop : stop + 1;
    }
    if (parts.size() != 3) {
        report("NOT_3_ELEMENTS: [" + section + "] " + key);
        return std::nullopt;
    }
    float out[3];
    for (int n = 0; n < 3; ++n) {
        bool outOfRange = false;
        const auto d = stod(parts[n], outOfRange);
        if (!d) {
            report("invalid stof argument: [" + section + "] " + key + " = " + value);
            return std::nullopt;
        }
        out[n] = static_cast<float>(*d);
    }
    return core::vec3f{out[0], out[1], out[2]};
}

std::optional<std::array<float, 4>> Ini::getFloat4(const std::string& section, const std::string& key) const {
    const auto value = getString(section, key);
    std::array<float, 4> out{0.0f, 0.0f, 0.0f, 0.0f};
    // Tokens 1–3 by wcstok_s(…, L","), token 4 by L"\n" — the rest of the
    // value (getVector4 0x140236ad0, measured by tools/kscommon_cmp
    // `inif4`: "1,2,3,,4" makes the original's stof throw on ",4").
    std::size_t i = 0;
    for (int n = 0; n < 4; ++n) {
        const char* delims = n < 3 ? "," : "\n";
        const auto start = value.find_first_not_of(delims, i);
        if (start == std::string::npos) break;
        auto stop = value.find_first_of(delims, start);
        if (stop == std::string::npos) stop = value.size();
        bool outOfRange = false;
        const auto d = stod(value.substr(start, stop - start), outOfRange);
        if (!d || outOfRange) {
            report("invalid stof argument: [" + section + "] " + key + " = " + value);
            return std::nullopt;
        }
        out[static_cast<std::size_t>(n)] = static_cast<float>(*d);
        i = stop == value.size() ? stop : stop + 1;
    }
    return out;
}

std::optional<std::array<float, 2>> Ini::getFloat2(const std::string& section, const std::string& key) const {
    const auto value = getString(section, key);
    std::array<float, 2> out{0.0f, 0.0f};
    std::size_t i = 0;
    int n = 0;
    while (i < value.size() && n < 2) {
        const auto comma = value.find(',', i);
        const auto stop = comma == std::string::npos ? value.size() : comma;
        if (stop > i) {
            bool outOfRange = false;
            const auto d = stod(value.substr(i, stop - i), outOfRange);
            if (!d || outOfRange) {
                report("invalid stof argument: [" + section + "] " + key + " = " + value);
                return std::nullopt;
            }
            out[static_cast<std::size_t>(n++)] = static_cast<float>(*d);
        }
        i = stop + 1;
    }
    return out;
}

std::vector<std::string> Ini::sections() const {
    std::vector<std::string> names;
    for (const auto& [name, keys] : sections_) {
        names.push_back(name);
    }
    return names;
}

const std::map<std::string, std::string>* Ini::section(const std::string& name) const {
    const auto s = sections_.find(name);
    return s == sections_.end() ? nullptr : &s->second;
}

void Ini::report(std::string message) const { diagnostics_.push_back({std::move(message)}); }

} // namespace oac::config
