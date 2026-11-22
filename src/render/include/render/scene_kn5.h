#pragma once

// A kn5 file as KN5IO::load builds it (docs/functions/KunosSim.md "KN5IO"):
// the textures, the materials (shader, blend and depth modes, properties
// into the material variables, texture mappings into the shader
// resources), the node tree with its meshes, each mesh compiled. Not
// ported yet: skin overrides (getSkinOverridenTexturePath), the resource
// store's sharing across files, skinned meshes (class 3 nodes are skipped
// and counted), the DLC gate (the caller checks `dlcKey`).

#include "model/kn5.h"
#include "render/scene.h"

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace oac::render {

struct Kn5Scene {
    std::unique_ptr<Node> root;
    std::vector<std::shared_ptr<Material>> materials;
    std::vector<kgl::KGLTexture*> textures; // owned
    int skinnedSkipped = 0;
    int textureErrors = 0;
    Kn5Scene() = default;
    Kn5Scene(Kn5Scene&&) = default;
    Kn5Scene& operator=(Kn5Scene&&) = delete;
    ~Kn5Scene();
};

// `bytes`: the whole file (the textures' data is read from it).
Kn5Scene buildKn5Scene(const model::Kn5File& file, std::span<const std::uint8_t> bytes, GraphicsManager& graphics,
                       const std::string& fileName);

} // namespace oac::render
