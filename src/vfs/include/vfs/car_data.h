#pragma once

// A car's data files as the engine sees them: `content/cars/<car>/data/` with
// `data.acd` taking precedence when it exists (INIReader::INIReader,
// 0x1402340a0; Curve::load, 0x140206a50 — the archive is
// `getPath(path) + ".acd"`, checked before the plain file).

#include "vfs/acd.h"

#include <filesystem>
#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace oac::vfs {

class CarData {
public:
    // `carDir` is content/cars/<car>. Reads data.acd into memory if present.
    // `registeredKeys` plays FolderEncrypter::keys: an archive whose -1111
    // header names a key not in it yields empty files, as decryptFile returns
    // an empty vector then.
    static CarData open(const std::filesystem::path& carDir, const std::set<std::int32_t>& registeredKeys);

    // The archive has a key header and that key is not registered.
    bool keyRefused() const { return keyRefused_; }

    bool fromArchive() const { return archive_.has_value(); }
    const std::optional<AcdArchive>& archive() const { return archive_; }
    const std::string& key() const { return key_; }
    const std::string& archiveError() const { return archiveError_; }

    // The bytes of data/<name>: from the archive when there is one (nullopt
    // where the original gets "NOT FOUND"), else from the folder.
    std::optional<std::vector<std::uint8_t>> read(const std::string& name) const;

    // Every file name available (the archive's entries, or the folder's files).
    std::vector<std::string> names() const;

private:
    std::filesystem::path dataDir_;
    std::vector<std::uint8_t> archiveBytes_;
    std::optional<AcdArchive> archive_;
    std::string key_;
    std::string archiveError_;
    bool keyRefused_ = false;
};

} // namespace oac::vfs
