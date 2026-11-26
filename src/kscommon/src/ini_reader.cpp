#include "kscommon/ini_reader.h"

#include "kscommon/folder_encrypter.h"
#include "kscommon/kssystem.h"
#include "kscommon/path.h"

#include "core/crt_wcstod.h"

#include <climits>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cwctype>
#include <stdexcept>
#include <string>

namespace oac::ks {

// ---- the CRT's conversions (core/crt_wcstod.h) ---------------------------

namespace {
bool isWspace(char16_t c) { return c == u' ' || (c >= u'\t' && c <= u'\r'); }
} // namespace

double ksWcstod(const char16_t* s, const char16_t** end, bool& erange) { return core::crt::wcstod(s, end, erange); }

long ksWcstol32(const char16_t* s, const char16_t** end, bool& erange) { return core::crt::wcstol32(s, end, erange); }

float stof(const wstring& s) {
    const char16_t* end = nullptr;
    bool erange = false;
    const double d = ksWcstod(s.c_str(), &end, erange);
    if (end == s.c_str()) throw std::invalid_argument("invalid stof argument");
    if (erange) throw std::out_of_range("stof argument out of range");
    return static_cast<float>(d);
}

int stoi(const wstring& s) {
    const char16_t* end = nullptr;
    bool erange = false;
    const long v = ksWcstol32(s.c_str(), &end, erange);
    if (end == s.c_str()) throw std::invalid_argument("invalid stoi argument");
    if (erange) throw std::out_of_range("stoi argument out of range");
    return static_cast<int>(v);
}

// ---- INIReader -----------------------------------------------------------

namespace {

// trim2 (0x140238290): trailing " \t\r" removed; all blank → empty.
wstring trim2(const wstring& s) {
    const std::size_t last = s.find_last_not_of(u" \t\r");
    return last == wstring::npos ? wstring() : s.substr(0, last + 1);
}

std::string n(const wstring& w) { return narrow(w); }

// wcscpy_s into a buffer of `cap` code units: the text up to its first NUL;
// a longer text is the CRT's invalid-parameter path (ours: cut).
wstring bufferCopy(const wstring& s, std::size_t cap) {
    wstring t = s.substr(0, s.find(u'\0'));
    if (t.size() >= cap) t.resize(cap - 1);
    return t;
}

// wcstok_s over a buffer: the next token, or nullopt.
struct Tok {
    wstring buf;
    std::size_t pos = 0;
    bool next(const std::u16string_view delims, wstring& out) {
        const std::size_t start = buf.find_first_not_of(delims, pos);
        if (start == wstring::npos) {
            pos = buf.size();
            return false;
        }
        std::size_t stop = buf.find_first_of(delims, start);
        if (stop == wstring::npos) stop = buf.size();
        out = buf.substr(start, stop - start);
        pos = stop == buf.size() ? stop : stop + 1;
        return true;
    }
};

// Curve::load(path) (0x140206a50; KunosSim.md "Curve"): "Loading lut %S";
// getPath(path) + ".acd" existing → loadEncrypted(path, acd); else the file
// read. Ours delegates to config::Curve's parsers.
config::Curve curveLoad(const wstring& path) {
    std::printf("Loading lut %s\n", n(path).c_str());
    const wstring acd = Path::getPath(path) + u".acd";
    if (Path::fileExists(acd, false)) {
        const FolderEncrypter fe;
        const std::vector<char> b = fe.decryptFile(acd, Path::getFileName(path));
        return config::Curve::parseDecrypted(std::string_view(b.data(), b.size()));
    }
    const wstring text = Path::readAllText(path);
    if (text.empty() && !Path::fileExists(path, true)) {
        std::printf("ERROR: Lut file not found %s\n", n(path).c_str());
        return {};
    }
    return config::Curve::parseFile(narrow(text));
}

} // namespace

INIReader::INIReader(const wstring& name) {
    filename = name;
    if (useCache) {
        const auto it = cache.find(filename);
        if (it != cache.end()) {
            sections = it->second;
            ready = true;
            return;
        }
    }
    const wstring acd = Path::getPath(name) + u".acd";
    if (Path::fileExists(acd, false)) {
        loadEncrypt(Path::getFileName(name), acd);
        m_isEncrypted = true;
    } else {
        load(filename);
    }
    if (ready && useCache) cache[filename] = sections;
}

INIReader INIReader::fromText(const wstring& text) {
    INIReader r;
    r.code = text;
    r.parse();
    return r;
}

void INIReader::load(const wstring& name) {
    openedFiles.push_back(name);
    if (!Path::fileExists(name, true)) {
        ready = false;
        return;
    }
    ready = true;
    code = Path::readAllText(name);
    parse();
}

void INIReader::loadEncrypt(const wstring& name, const wstring& acd) {
    const FolderEncrypter fe;
    code = ksDecodeUtf8(fe.decryptFile(acd, name));
    ready = code != u"NOT FOUND";
    parse();
}

void INIReader::parse() {
    wstring current;
    std::size_t start = 0;
    while (start <= code.size()) {
        // getline(…, L'\n'): the last line has no '\n'; an empty tail after
        // a final '\n' is not a line.
        std::size_t end = code.find(u'\n', start);
        if (end == wstring::npos) {
            if (start == code.size()) break;
            end = code.size();
        }
        const wstring line = code.substr(start, end - start);
        start = end + 1;
        const std::size_t open = line.find(u'[');
        const std::size_t close = line.find(u']');
        if (open != wstring::npos && close != wstring::npos) {
            // substr(open + 1, close − open − 1): ']' before '[' makes the
            // count wrap — "to the end".
            const std::size_t count = close > open ? close - open - 1 : wstring::npos;
            current = line.substr(open + 1, count);
            sections[current].keys.clear();
            continue;
        }
        const std::size_t eq = line.find(u'=');
        const std::size_t semi = line.find(u';');
        if (eq == wstring::npos || current.empty() || (semi != wstring::npos && eq > semi)) continue;
        const wstring key = line.substr(0, eq);
        const wstring value = trim2(semi == wstring::npos ? line.substr(eq + 1) : line.substr(eq + 1, semi - eq - 1));
        auto& keys = sections[current].keys;
        const auto it = keys.find(key);
        if (it == keys.end()) {
            keys.emplace(key, value);
        } else if (it->second.empty()) {
            it->second = value;
        } else {
            errorReport(u"ERROR: MULTIPLE KEY FOUND IN FILE " + filename + u" [" + current + u"] " + key +
                        u" STILL USING OLD VALUE: " + it->second);
        }
    }
}

wstring INIReader::getString(const wstring& section, const wstring& key) const {
    const auto s = sections.find(section);
    if (s != sections.end() && s->second.hasKey(key)) return s->second.keys.find(key)->second;
    errorReport(u"KEY_NOT_FOUND: [" + section + u"] " + key);
    return {};
}

int INIReader::getInt(const wstring& section, const wstring& key) const {
    const wstring v = getString(section, key);
    if (v.empty()) return 0;
    if (verbose) std::printf("[%s] %s: %d\n", n(section).c_str(), n(key).c_str(), stoi(v));
    return stoi(v);
}

float INIReader::getFloat(const wstring& section, const wstring& key) const {
    const wstring v = getString(section, key);
    if (v.empty()) return 0.0f;
    // One code unit that is a space (isspace on its value): 0.
    // (isspace in the "C" locale: ' ', '\t'..'\r'.)
    if (v.size() == 1 && isWspace(v[0])) return 0.0f;
    if (verbose) std::printf("[%s] %s: %f\n", n(section).c_str(), n(key).c_str(), static_cast<double>(stof(v)));
    return stof(v);
}

int INIReader::getHex(const wstring& section, const wstring& key) const {
    const wstring v = getString(section, key);
    if (v.empty()) return -1;
    // `>> std::hex >> int`: leading spaces, an optional sign and "0x", the
    // hex digits; num_get's overflow and failure rules are MSVCP120's (not
    // measured beyond what the oracle covers).
    std::string ascii = narrow(v);
    int out = 0;
    try {
        out = static_cast<int>(std::stol(ascii, nullptr, 16));
    } catch (...) {
        out = 0;
    }
    if (verbose) std::printf("[%s] %s: %d\n", n(section).c_str(), n(key).c_str(), out);
    return out;
}

core::vec2f INIReader::getFloat2(const wstring& section, const wstring& key) const {
    core::vec2f r{0.0f, 0.0f};
    getVector2(section, key, r.x, r.y);
    return r;
}

core::vec3f INIReader::getFloat3(const wstring& section, const wstring& key) const {
    core::vec3f r{0.0f, 0.0f, 0.0f};
    getVector3(section, key, r.x, r.y, r.z);
    if (verbose)
        std::printf("[%s] %s: (%.3f,%.3f,%.3f)\n", n(section).c_str(), n(key).c_str(), static_cast<double>(r.x),
                    static_cast<double>(r.y), static_cast<double>(r.z));
    return r;
}

core::vec4f INIReader::getFloat4(const wstring& section, const wstring& key) const {
    core::vec4f r{0.0f, 0.0f, 0.0f, 0.0f};
    getVector4(section, key, r.x, r.y, r.z, r.w);
    return r;
}

void INIReader::getVector2(const wstring& section, const wstring& key, float& x, float& y) const {
    Tok t{bufferCopy(getString(section, key), 0x100)};
    wstring a;
    if (!t.next(u",", a)) ksGenerateCrash("INIReader::getVector2: no token (the original faults)");
    x = stof(a);
    if (!t.next(u",", a)) ksGenerateCrash("INIReader::getVector2: no second token (the original faults)");
    y = stof(a);
}

void INIReader::getVector3(const wstring& section, const wstring& key, float& x, float& y, float& z) const {
    const wstring v = getString(section, key);
    if (v.empty()) return;
    if (v.size() > 0x4e7) {
        errorReport(u"STRING_LONGER_THAN_1256: [" + section + u"] " + key);
        std::printf("ERROR: STRING_LONGER_THAN_1256 [%s] %s\n", n(section).c_str(), n(key).c_str());
        return;
    }
    Tok t{bufferCopy(v, 0x4e8)};
    const std::u16string_view delims[3] = {u",", u",", u"\n\r"};
    float* out[3] = {&x, &y, &z};
    for (int i = 0; i < 3; ++i) {
        wstring tok;
        if (!t.next(delims[i], tok)) {
            x = y = z = 0.0f;
            errorReport(u"NOT_3_ELEMENTS: [" + section + u"] " + key);
            return;
        }
        *out[i] = stof(tok);
    }
}

bool INIReader::getVector4(const wstring& section, const wstring& key, float& x, float& y, float& z, float& w) const {
    Tok t{bufferCopy(getString(section, key), 0x100)};
    float* out[4] = {&x, &y, &z, &w};
    for (float* o : out) *o = 0.0f;
    // Tokens 1–3 by L",", token 4 by L"\n" (the rest of the value) —
    // 0x140236ad0's fourth wcstok_s; measured: "1,2,3,,4" throws (",4").
    const std::u16string_view delims[4] = {u",", u",", u",", u"\n"};
    wstring tok;
    bool fourth = false;
    for (int i = 0; i < 4; ++i) {
        if (!t.next(delims[i], tok)) break;
        *out[i] = stof(tok);
        if (i == 3) fourth = true;
    }
    return fourth;
}

config::Curve INIReader::getCurve(const wstring& section, const wstring& key) const {
    wstring v = getString(section, key);
    const std::size_t open = v.find(u'(');
    const std::size_t close = v.find(u')');
    if (open == wstring::npos || close == wstring::npos) {
        const wstring file = Path::getPath(filename) + u"/" + v;
        if (Path::fileExists(file, false)) {
            std::printf("Loading curve from:%s\n", n(file).c_str());
            return curveLoad(file);
        }
        return {};
    }
    v = v.substr(open + 1, close - open - 1);
    config::Curve c;
    for (const wstring& part : ksSplitString(v, u"|")) {
        const std::vector<wstring> kv = ksSplitString(part, u"=");
        if (kv.size() == 2) {
            const float value = stof(kv[1]);
            const float reference = stof(kv[0]);
            c.addValue(reference, value);
        } else {
            const wstring msg = u"Error, the value in [" + section + u"] " + key + u" is not a valid curve, at value:" + part;
            std::printf("Kunos Simulazioni: CRITICAL ERROR\n%s\n", n(msg).c_str());
            ksGenerateCrash();
        }
    }
    return c;
}

bool INIReader::hasKey(const wstring& section, const wstring& key) const {
    if (!hasSection(section)) return false;
    std::vector<wstring> keys;
    getKeyes(section, keys);
    for (const wstring& k : keys)
        if (k == key) return true;
    return false;
}

void INIReader::getKeyes(const wstring& section, std::vector<wstring>& out) const {
    for (const auto& [k, v] : sections[section].keys) out.push_back(k);
}

std::vector<std::string> INIReader::getSections() const {
    std::vector<wstring> w;
    getSections(w);
    std::vector<std::string> out;
    for (const wstring& s : w) out.push_back(narrow(s));
    return out;
}

std::vector<std::string> INIReader::getKeyes(std::string_view section) const {
    std::vector<wstring> w;
    getKeyes(widen(section), w);
    std::vector<std::string> out;
    for (const wstring& s : w) out.push_back(narrow(s));
    return out;
}

void INIReader::getSections(std::vector<wstring>& out) const {
    for (const auto& [name, s] : sections) out.push_back(name);
}

void INIReader::errorReport(const wstring& message) const {
    if (errorHandler != nullptr && !suppressErrorReporting) errorHandler->onError(u"INIReader: " + filename + u" > " + message);
    if (crashAtError) {
        std::printf("INIReader Error: %s > %s\n", n(filename).c_str(), n(message).c_str());
        ksGenerateCrash();
    }
}

void INIReader::printCode() const { std::printf("%s\n", n(code).c_str()); }

} // namespace oac::ks
