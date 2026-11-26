#pragma once

// ResourceStore (acs.pdb, 0x20): the textures by key, shared by every
// model a GraphicsManager loads (docs/functions/KunosSim.md
// "ResourceStore and skin overrides").
//
// * getTexture(path, noLoad) (0x1402000d0): the stored one; else, when
//   Path::fileExists(path) and `noLoad` is false, Texture(path) —
//   kglCreateTextureFromFile, D3DX's default load info (LINEAR mips) —
//   stored under the path; else an empty Texture.
// * getTextureFromBuffer(key, data, size) (0x140200250): the stored one;
//   else Texture(data, size) — kglCreateTextureFromBuffer (TRIANGLE mips)
//   — with fileName = key, stored under the key.
// * hasTexture(key) (0x1402003c0).
//
// The store owns every texture it made (kglDestroyTexture on destruction).

#include "kgl/kgl.h"

#include <cstdint>
#include <filesystem>
#include <map>
#include <string>

namespace oac::render {

// Texture (acs.pdb, 0x28).
struct Texture {
    kgl::KGLTexture* kid = nullptr; // 0x0
    std::string fileName;           // 0x8
};

class ResourceStore {
public:
    explicit ResourceStore(std::filesystem::path root) : root_(std::move(root)) {}
    ~ResourceStore();
    ResourceStore(const ResourceStore&) = delete;
    ResourceStore& operator=(const ResourceStore&) = delete;

    // `path` as the original passes it: relative to the install (its
    // working directory).
    Texture getTexture(const std::string& path, bool noLoad = false);
    Texture getTextureFromBuffer(const std::string& key, const std::uint8_t* data, std::size_t size);
    bool hasTexture(const std::string& key) const { return store_.count(key) != 0; }
    // Path::fileExists(path, false) (0x1402305e0; ks::Path) for a texture
    // path: the folder's `.acd` first (FolderEncrypter::fileExists), then
    // the file.
    bool fileExists(const std::string& path) const;
    const std::filesystem::path& root() const { return root_; }
    std::size_t size() const { return store_.size(); }

private:
    std::filesystem::path root_;
    std::map<std::string, Texture> store_; // 0x8
};

} // namespace oac::render
