#include "vfs/dlc.h"

#include <array>
#include <fstream>
#include <iterator>
#include <string>

namespace oac::vfs {

std::span<const DlcKey> dlcTable() {
    // SteamInit (0x1401a7950): BIsDlcInstalled(appId) → addDLCKey(key) and
    // FolderEncrypter::keys.push_back(key); both values are immediates there.
    static constexpr std::array<DlcKey, 11> kTable{{
        {347990, 673425},
        {404430, 912125},
        {423630, 781233},
        {467980, 243591},
        {493190, 743221},
        {509350, 313233},
        {526060, 919969},
        {540710, 835647},
        {540711, 591346},
        {619680, 517311},
        {675590, 912346},
    }};
    return kTable;
}

std::set<std::int32_t> installedDlcKeys(const std::filesystem::path& appManifest) {
    std::set<std::int32_t> keys;
    std::ifstream in(appManifest);
    if (!in) return keys;
    const std::string text{std::istreambuf_iterator<char>(in), {}};
    // The manifest is Valve's KeyValues text; a DLC depot carries
    // "dlcappid"\t\t"<id>". Every such id names an installed DLC.
    const std::string tag = "\"dlcappid\"";
    for (auto pos = text.find(tag); pos != std::string::npos; pos = text.find(tag, pos + tag.size())) {
        const auto open = text.find('"', pos + tag.size());
        const auto close = open == std::string::npos ? std::string::npos : text.find('"', open + 1);
        if (close == std::string::npos) break;
        const auto id = std::stoul(text.substr(open + 1, close - open - 1));
        for (const auto& d : dlcTable()) {
            if (d.appId == id) keys.insert(d.key);
        }
    }
    return keys;
}

std::filesystem::path appManifestFor(const std::filesystem::path& gameRoot) {
    std::error_code ec;
    auto root = std::filesystem::canonical(gameRoot, ec); // `Game Files` is a symlink
    if (ec) root = std::filesystem::absolute(gameRoot);
    return root.parent_path().parent_path() / "appmanifest_244210.acf";
}

} // namespace oac::vfs
