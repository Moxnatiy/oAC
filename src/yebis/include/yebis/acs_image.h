#pragma once

// acs.exe's data read in place from the user's install (rule 5: in
// memory, never written out): YEBIS's tables — the Gaussian noise, the
// lens tables, its compiled effects — are bytes of the binary, addressed
// by their acs.pdb VA (ImageBase 0x140000000).

#include <cstdint>
#include <string>
#include <vector>

namespace oac::yebis {

class AcsImage {
public:
    // The file's bytes and its section table; false (with `error`) when it
    // is not a PE32+ image.
    bool load(const std::string& path, std::string* error);
    // `size` bytes at a VA, null when outside every section's file data.
    const std::uint8_t* at(std::uint64_t va, std::size_t size) const;

private:
    struct Section {
        std::uint32_t rva, virtualSize, rawOffset, rawSize;
    };
    std::vector<std::uint8_t> bytes_;
    std::vector<Section> sections_;
    std::uint64_t imageBase_ = 0;
};

} // namespace oac::yebis
