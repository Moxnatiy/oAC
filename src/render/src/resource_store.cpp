#include "render/resource_store.h"

#include "kscommon/path.h"

namespace oac::render {

ResourceStore::~ResourceStore() {
    for (auto& [key, t] : store_) kgl::kglDestroyTexture(t.kid);
}

bool ResourceStore::fileExists(const std::string& path) const {
    return ks::Path::fileExists((root_ / path).string(), false);
}

Texture ResourceStore::getTexture(const std::string& path, bool noLoad) {
    auto it = store_.find(path);
    if (it != store_.end()) return it->second;
    if (!fileExists(path) || noLoad) return {};
    Texture t{kgl::kglCreateTextureFromFile(root_ / path), path};
    store_[path] = t;
    return t;
}

Texture ResourceStore::getTextureFromBuffer(const std::string& key, const std::uint8_t* data, std::size_t size) {
    auto it = store_.find(key);
    if (it != store_.end()) return it->second;
    Texture t{kgl::kglCreateTextureFromBuffer(data, static_cast<unsigned>(size)), key};
    store_[key] = t;
    return t;
}

} // namespace oac::render
