#include "yebis/acs_image.h"

#include <cstring>
#include <fstream>
#include <iterator>

namespace oac::yebis {

namespace {

template <class T> T read(const std::vector<std::uint8_t>& b, std::size_t at) {
    T v{};
    if (at + sizeof(T) <= b.size()) std::memcpy(&v, b.data() + at, sizeof(T));
    return v;
}

} // namespace

bool AcsImage::load(const std::string& path, std::string* error) {
    std::ifstream f(path, std::ios::binary);
    if (!f) {
        if (error) *error = "cannot open " + path;
        return false;
    }
    bytes_.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    sections_.clear();
    const auto pe = read<std::uint32_t>(bytes_, 0x3c);
    if (bytes_.size() < 0x40 || read<std::uint32_t>(bytes_, pe) != 0x00004550u) {
        if (error) *error = path + " is not a PE image";
        return false;
    }
    const auto count = read<std::uint16_t>(bytes_, pe + 6);
    const auto optSize = read<std::uint16_t>(bytes_, pe + 20);
    if (read<std::uint16_t>(bytes_, pe + 24) != 0x20b) {
        if (error) *error = path + " is not PE32+";
        return false;
    }
    imageBase_ = read<std::uint64_t>(bytes_, pe + 24 + 24);
    for (std::uint32_t i = 0; i < count; ++i) {
        const std::size_t s = pe + 24 + optSize + 40 * i;
        sections_.push_back({read<std::uint32_t>(bytes_, s + 12), read<std::uint32_t>(bytes_, s + 8),
                             read<std::uint32_t>(bytes_, s + 20), read<std::uint32_t>(bytes_, s + 16)});
    }
    return true;
}

const std::uint8_t* AcsImage::at(std::uint64_t va, std::size_t size) const {
    if (va < imageBase_) return nullptr;
    const std::uint64_t rva = va - imageBase_;
    for (const Section& s : sections_) {
        if (rva >= s.rva && rva + size <= s.rva + s.rawSize) {
            const std::uint64_t off = s.rawOffset + (rva - s.rva);
            if (off + size <= bytes_.size()) return bytes_.data() + off;
        }
    }
    return nullptr;
}

} // namespace oac::yebis
