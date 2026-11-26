#pragma once

// INIReader.obj (ksCommon): the engine's ini reader, its class whole
// (docs/functions/ksCommon.md "INIReader") — every ini of the engine is
// read through it.

#include "kscommon/string_utility.h"

#include "config/curve.h"
#include "core/math.h"

#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace oac::ks {

// INISection (acs.pdb 0x10): keys. ~INISection (0x14044dbc0, folded with
// ~TagDocumentReader): the map erased — ours, the implicit destructor.
struct INISection {
    // hasKey(key) (0x140237040): the key is in the map.
    bool hasKey(const wstring& key) const { return keys.count(key) != 0; }
    std::map<wstring, wstring> keys; // 0x0
};

// IErrorHandler: the interface errorReport calls (vtable +0, a wstring).
// Sim::Sim and Drivetrain::loadINI set INIReader::errorHandler; what they
// do is theirs.
class IErrorHandler {
public:
    virtual ~IErrorHandler() = default;
    virtual void onError(const wstring& message) = 0;
};

class INIReader {
public:
    // INIReader() (0x140234010): ready, suppressErrorReporting,
    // m_isEncrypted, verbose false; empty strings and map.
    INIReader() = default;
    // INIReader(filename) (0x1402340a0): filename set. With useCache and
    // the filename in `cache`: sections = the cached ones, ready = true,
    // done. Else acd = Path::getPath(filename) + L".acd": Path::fileExists(
    // acd, false) → loadEncrypt(Path::getFileName(filename), acd),
    // m_isEncrypted = true; else load(filename). Then, ready and useCache:
    // cache[filename] = sections.
    explicit INIReader(const wstring& filename);
    // INIReader(wstringstream&) (0x140234310): code = the stream's str(),
    // parse() (ready stays false).
    static INIReader fromText(const wstring& text);
    virtual ~INIReader() = default; // 0x140234400

    // load(filename) (0x140237140): openedFiles.push_back(filename); a
    // wifstream (UTF-8) on it: opened → ready = true, rdbuf() into a
    // wstringstream, code = its str(), parse(); not opened → ready = false.
    void load(const wstring& filename);
    // loadEncrypt(name, acd) (0x140237570): code = ksDecodeUtf8(
    // FolderEncrypter::decryptFile(acd, name)); ready = code ≠ L"NOT
    // FOUND"; parse().
    void loadEncrypt(const wstring& name, const wstring& acd);
    // parse() (0x140237680): docs/functions/ksCommon.md "parse".
    void parse();

    // getString(section, key) (0x1402360f0): the value; missing →
    // errorReport(L"KEY_NOT_FOUND: [" + section + L"] " + key), L"".
    wstring getString(const wstring& section, const wstring& key) const;
    // getInt (0x140235c70): an empty value → 0; else stoi (wcstol base 10,
    // a 32-bit long), with verbose "[%S] %S: %d\n" first.
    int getInt(const wstring& section, const wstring& key) const;
    // getFloat (0x1402358c0): empty, or one code unit that isspace → 0;
    // else stof, with verbose "[%S] %S: %f\n".
    float getFloat(const wstring& section, const wstring& key) const;
    // getHex (0x140235a70): the value through a wstringstream: empty → −1;
    // else `>> std::hex >> int`, verbose "[%S] %S: %d\n".
    int getHex(const wstring& section, const wstring& key) const;
    // getFloat2 (0x140235760): (0, 0) then getVector2.
    core::vec2f getFloat2(const wstring& section, const wstring& key) const;
    // getFloat3 (0x1402357a0): (0, 0, 0) then getVector3; verbose "[%S]
    // %S: (%.3f,%.3f,%.3f)\n".
    core::vec3f getFloat3(const wstring& section, const wstring& key) const;
    // getFloat4 (0x140235860): (0, 0, 0, 0) then getVector4.
    core::vec4f getFloat4(const wstring& section, const wstring& key) const;
    // getVector2 (0x140236300): the value wcscpy_s'd into 256 code units;
    // wcstok_s(L",") twice, each stof — a missing token is dereferenced
    // (the original faults; ours: ksGenerateCrash).
    void getVector2(const wstring& section, const wstring& key, float& x, float& y) const;
    // getVector3 (0x140236540): an empty value → nothing; longer than 1255
    // → errorReport(L"STRING_LONGER_THAN_1256: [" + section + L"] " + key)
    // and "ERROR: STRING_LONGER_THAN_1256 [%S] %S\n"; else wcscpy_s into
    // 1256: token 1 and 2 by L",", token 3 by L"\n\r" (the rest of the
    // value: "1,2,3,4" gives 3), each stof; a missing token → x, y, z = 0
    // and errorReport(L"NOT_3_ELEMENTS: [" + section + L"] " + key).
    void getVector3(const wstring& section, const wstring& key, float& x, float& y, float& z) const;
    // getVector4 (0x140236ad0): wcscpy_s into 256, the four outputs 0;
    // tokens 1–3 by wcstok_s(L","), token 4 by L"\n" (the rest), each stof,
    // stopping at the first missing one; whether the fourth was there.
    bool getVector4(const wstring& section, const wstring& key, float& x, float& y, float& z, float& w) const;
    // getCurve(section, key) (0x140235040): the value; with '(' and ')':
    // the text between, split by L"|" (ksSplitString), each part by L"=":
    // exactly two → addValue(stof(part 0), stof(part 1)) (part 1 converted
    // first); else "Kunos Simulazioni: CRITICAL ERROR\n%S\n" with L"Error,
    // the value in [" + section + L"] " + key + L" is not a valid curve, at
    // value:" + part, ksGenerateCrash. Without them: Path::getPath(filename)
    // + L"/" + value, when Path::fileExists: "Loading curve from:%S\n",
    // Curve::load of it.
    config::Curve getCurve(const wstring& section, const wstring& key) const;
    // hasSection (0x1402370b0).
    bool hasSection(const wstring& section) const { return sections.count(section) != 0; }
    // hasKey(section, key) (0x140236f00): hasSection, then the key among
    // getKeyes(section).
    bool hasKey(const wstring& section, const wstring& key) const;
    // getKeyes(section, out) (0x140235e10): sections[section] — a missing
    // section is inserted empty — each key pushed, in map order.
    void getKeyes(const wstring& section, std::vector<wstring>& out) const;
    // getSections(out) (0x140235fc0): every section's name, in map order.
    void getSections(std::vector<wstring>& out) const;
    // errorReport(message) (0x140234e70, message by value): errorHandler
    // set and not suppressErrorReporting → errorHandler(L"INIReader: " +
    // filename + L" > " + message); crashAtError → "INIReader Error: %S >
    // %S\n" (filename, message) and ksGenerateCrash.
    void errorReport(const wstring& message) const;
    // printCode (0x140238250): printf("%S\n", code).
    void printCode() const;
    // setVerboseMode(v) (0x140238270).
    void setVerboseMode(bool v) { verbose = v; }
    // getFileName() (0x140235720, folded with PyModule::getName): filename.
    const wstring& getFileName() const { return filename; }
    // clearCache() (0x140234910, static): the cache emptied. Callers:
    // Sim::Sim, and every FileChangeObserver user on its reload.
    static void clearCache() { cache.clear(); }

    // ---- ours: the engine's UTF-8 side -----------------------------------
    // Each widens its arguments (ksDecodeUtf8) and calls the original's
    // method above; strings come back through ksEncodeUtf8. No rule of its
    // own.
    explicit INIReader(const std::string& utf8Filename) : INIReader(widen(utf8Filename)) {}
    explicit INIReader(const char* utf8Filename) : INIReader(widen(utf8Filename)) {}
    static INIReader fromText(std::string_view utf8Text) { return fromText(widen(utf8Text)); }
    // INIReader(path) when it is ready, else none — the engine's `if (ini)`.
    static std::optional<INIReader> open(const std::string& utf8Filename) {
        INIReader r(utf8Filename);
        if (!r.ready) return std::nullopt;
        return r;
    }
    std::string getString(std::string_view s, std::string_view k) const { return narrow(getString(widen(s), widen(k))); }
    int getInt(std::string_view s, std::string_view k) const { return getInt(widen(s), widen(k)); }
    float getFloat(std::string_view s, std::string_view k) const { return getFloat(widen(s), widen(k)); }
    int getHex(std::string_view s, std::string_view k) const { return getHex(widen(s), widen(k)); }
    core::vec2f getFloat2(std::string_view s, std::string_view k) const { return getFloat2(widen(s), widen(k)); }
    core::vec3f getFloat3(std::string_view s, std::string_view k) const { return getFloat3(widen(s), widen(k)); }
    core::vec4f getFloat4(std::string_view s, std::string_view k) const { return getFloat4(widen(s), widen(k)); }
    config::Curve getCurve(std::string_view s, std::string_view k) const { return getCurve(widen(s), widen(k)); }
    bool hasSection(std::string_view s) const { return hasSection(widen(s)); }
    bool hasKey(std::string_view s, std::string_view k) const { return hasKey(widen(s), widen(k)); }
    std::vector<std::string> getSections() const;
    std::vector<std::string> getKeyes(std::string_view s) const;
    std::string fileName() const { return narrow(filename); }

    bool ready = false;                          // 0x8
    bool suppressErrorReporting = false;         // 0x9
    wstring filename;                            // 0x10
    // mutable: getKeyes inserts a missing section, as the original's
    // operator[] does, also on a reader the engine holds as const.
    mutable std::map<wstring, INISection> sections; // 0x30
    bool m_isEncrypted = false;                  // 0x40
    bool verbose = false;                        // 0x41
    wstring code;                                // 0x48

    // The statics (acs.pdb): errorHandler (0x14155a550), crashAtError
    // (0x14155a558), openedFiles, useCache (0x14151d0f9, 1 in .data),
    // cache.
    static inline IErrorHandler* errorHandler = nullptr;
    static inline bool crashAtError = false;
    static inline std::vector<wstring> openedFiles;
    static inline bool useCache = true;
    static inline std::map<wstring, std::map<wstring, INISection>> cache;
};

// std::stof and std::stoi as acs.exe inlines them (MSVCP120's _Stof is not
// called): errno = 0; wcstod (wcstol base 10) of the text; no character
// consumed → std::invalid_argument("invalid stof argument" / "invalid stoi
// argument"); ERANGE (or, for stoi, a value outside int) →
// std::out_of_range("stof argument out of range" / "stoi …"); the double
// narrowed to float without a range check.
float stof(const wstring& s);
int stoi(const wstring& s);
// msvcr120's wcstod / wcstol(…, 10) as the bottle's acts (ours: the
// accepted syntax decoded, the digits converted by the platform's
// correctly-rounded strtod — what tools/kscommon_oracle checks).
double ksWcstod(const char16_t* s, const char16_t** end, bool& erange);
long ksWcstol32(const char16_t* s, const char16_t** end, bool& erange);

} // namespace oac::ks
