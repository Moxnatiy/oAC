#include "skin_choice.h"

#include <algorithm>
#include <cstdio>
#include <system_error>

namespace oac::app {

bool isSkinAvailable(const std::filesystem::path& root, const std::string& model, const std::string& skin) {
    std::error_code ec;
    return std::filesystem::is_directory(root / "content/cars" / model / "skins" / skin, ec);
}

std::vector<std::string> getModelSkins(const std::filesystem::path& root, const std::string& model) {
    std::vector<std::string> out;
    std::error_code ec;
    for (std::filesystem::directory_iterator it(root / "content/cars" / model / "skins", ec), end; !ec && it != end;
         it.increment(ec)) {
        std::error_code dec;
        if (!it->is_directory(dec)) continue;
        // directory_iterator never yields "." and ".." (getFolders skips
        // them by name).
        out.push_back(it->path().filename().string());
    }
    std::sort(out.begin(), out.end());
    return out;
}

std::string chooseSkin(const std::filesystem::path& root, const std::string& model, const std::string& skin,
                       std::map<std::string, int>& counters, core::CrtRandom& rng) {
    if (isSkinAvailable(root, model, skin) && !skin.empty()) return skin;
    std::printf("Skin %s not available, selecting random skin\n", skin.c_str());
    const std::vector<std::string> skins = getModelSkins(root, model);
    if (skins.empty()) return skin;
    auto found = counters.find(model);
    if (found == counters.end()) {
        // (float)(longlong)size · ksRand(), truncated (CVTTSS2SI).
        const float n = static_cast<float>(static_cast<long long>(skins.size()));
        found = counters.emplace(model, static_cast<int>(n * core::ksRand(rng))).first;
    }
    const std::string chosen = skins[static_cast<std::size_t>(found->second)];
    ++found->second;
    if (skins.size() <= static_cast<std::size_t>(static_cast<long long>(found->second))) found->second = 0;
    return chosen;
}

} // namespace oac::app
