#pragma once

// The engine's ini reader (INIReader, ksCommon; acs.exe 1.16.4). The line
// rules and the getters are in docs/functions/ksCommon.md. Text is kept as
// UTF-8 bytes; the original decodes the file to wchar_t first, which gives the
// same sections, keys and values for every byte sequence that is valid UTF-8.

#include "core/math.h"

#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace oac::config {

struct IniDiagnostic {
    std::string message; // the original's wording, e.g. "KEY_NOT_FOUND: [RACE] TRACK"
};

class Ini {
public:
    // INIReader::parse (0x140237680) over the whole text.
    static Ini parse(std::string_view text, std::string filename = {});
    // Reads the file and parses it; nullopt when it cannot be opened.
    static std::optional<Ini> load(const std::string& path);

    bool hasSection(const std::string& section) const;
    bool hasKey(const std::string& section, const std::string& key) const;

    // getString (0x1402360f0): "" and a KEY_NOT_FOUND diagnostic when missing.
    std::string getString(const std::string& section, const std::string& key) const;
    // getInt (0x140235c70) = std::stoi; getFloat (0x1402358c0) = std::stof.
    // The original throws on a value with no number; here that is nullopt plus
    // a diagnostic, and the caller decides.
    std::optional<int> getInt(const std::string& section, const std::string& key) const;
    std::optional<float> getFloat(const std::string& section, const std::string& key) const;
    // getVector3 (0x140236540): exactly three comma-separated stof values.
    std::optional<core::vec3f> getVector3(const std::string& section, const std::string& key) const;

    std::vector<std::string> sections() const;
    const std::map<std::string, std::string>* section(const std::string& name) const;

    const std::string& filename() const { return filename_; }
    // Everything the original would have reported (parse errors at load,
    // missing keys at lookup).
    const std::vector<IniDiagnostic>& diagnostics() const { return diagnostics_; }

private:
    void report(std::string message) const;

    std::string filename_;
    std::map<std::string, std::map<std::string, std::string>> sections_;
    mutable std::vector<IniDiagnostic> diagnostics_;
};

} // namespace oac::config
