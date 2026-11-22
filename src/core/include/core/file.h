#pragma once

// A whole file into memory with one read (the size from a seek to the
// end) — not byte by byte through istreambuf_iterator, which is slow on
// the install's large files (magione.kn5 is 312 MB).

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <optional>
#include <vector>

namespace oac::core {

// Empty optional when the file cannot be opened or read whole.
inline std::optional<std::vector<std::uint8_t>> readFile(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in) return std::nullopt;
    const std::streamoff size = in.tellg();
    if (size < 0) return std::nullopt;
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
    in.seekg(0);
    if (size > 0 && !in.read(reinterpret_cast<char*>(bytes.data()), size)) return std::nullopt;
    return bytes;
}

} // namespace oac::core
