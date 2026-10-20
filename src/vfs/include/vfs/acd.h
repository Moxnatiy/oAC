#pragma once

// data.acd: the car's protected data folder (FolderEncrypter::decryptFile,
// acs.exe 0x14023bdd0; the key from ksSecurity::keyFromString, 0x1402cfe00).
// Rules: docs/functions/ksCommon.md and ksSecurity.md. Everything is decoded
// in memory; nothing is written anywhere (CLAUDE.md rule 5).

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oac::vfs {

// ksSecurity::keyFromString for a folder name given as code units (the
// original works on a wstring and uses each code unit's low byte; a car
// folder name is ASCII, so its bytes are those low bytes).
std::string acdKey(std::string_view folderName);

struct AcdEntry {
    std::string name;       // UTF-8, as stored
    std::size_t offset = 0; // first int32 of the data in the archive
    std::int32_t count = 0; // number of int32s (= decoded bytes)
};

class AcdArchive {
public:
    // Indexes the archive. `error` explains a failure (truncated entry, a name
    // longer than the original's 1024-byte buffer).
    static std::optional<AcdArchive> parse(std::span<const std::uint8_t> data, std::string* error = nullptr);

    // The -1111 header's key id, when the archive has one. The original then
    // requires the id to be in FolderEncrypter::keys (registration not
    // reversed yet).
    std::optional<std::int32_t> headerKeyId() const { return headerKeyId_; }
    const std::vector<AcdEntry>& entries() const { return entries_; }

    // The decoded bytes of the entry named exactly `name`; nullopt where the
    // original returns the text "NOT FOUND".
    std::optional<std::vector<std::uint8_t>> decrypt(std::string_view name, std::string_view key) const;

private:
    std::span<const std::uint8_t> data_;
    std::optional<std::int32_t> headerKeyId_;
    std::vector<AcdEntry> entries_;
};

} // namespace oac::vfs
