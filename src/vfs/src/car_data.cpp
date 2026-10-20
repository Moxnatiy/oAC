#include "vfs/car_data.h"

#include <fstream>
#include <iterator>

namespace oac::vfs {
namespace {

std::optional<std::vector<std::uint8_t>> readFile(const std::filesystem::path& p) {
    std::ifstream in(p, std::ios::binary);
    if (!in) return std::nullopt;
    return std::vector<std::uint8_t>(std::istreambuf_iterator<char>(in), {});
}

} // namespace

CarData CarData::open(const std::filesystem::path& carDir, const std::set<std::int32_t>& registeredKeys) {
    CarData d;
    d.dataDir_ = carDir / "data";
    const auto acdPath = carDir / "data.acd";
    std::error_code ec;
    if (!std::filesystem::exists(acdPath, ec)) {
        return d;
    }
    // The key comes from the name of the folder holding the archive
    // (decryptFile: getFileName(getPath(acd))).
    d.key_ = acdKey(carDir.filename().string());
    if (auto bytes = readFile(acdPath)) {
        d.archiveBytes_ = std::move(*bytes);
        d.archive_ = AcdArchive::parse(d.archiveBytes_, &d.archiveError_);
    } else {
        d.archiveError_ = "cannot read " + acdPath.string();
    }
    if (!d.archive_ && d.archiveError_.empty()) d.archiveError_ = "unreadable archive";
    if (d.archive_ && d.archive_->headerKeyId() && registeredKeys.count(*d.archive_->headerKeyId()) == 0) {
        d.keyRefused_ = true;
    }
    return d;
}

std::optional<std::vector<std::uint8_t>> CarData::read(const std::string& name) const {
    if (archive_) {
        if (keyRefused_) return std::vector<std::uint8_t>{}; // decryptFile's empty vector
        return archive_->decrypt(name, key_);
    }
    if (!archiveError_.empty()) {
        // The archive exists but could not be indexed: the original would still
        // pick the archive (the existence check decides), and find nothing.
        return std::nullopt;
    }
    return readFile(dataDir_ / name);
}

std::vector<std::string> CarData::names() const {
    std::vector<std::string> out;
    if (archive_) {
        for (const auto& e : archive_->entries()) out.push_back(e.name);
        return out;
    }
    std::error_code ec;
    for (const auto& e : std::filesystem::directory_iterator(dataDir_, ec)) {
        if (e.is_regular_file()) out.push_back(e.path().filename().string());
    }
    return out;
}

} // namespace oac::vfs
