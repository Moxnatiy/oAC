#pragma once

// A kn5 file as KN5IO::load builds it (docs/functions/KunosSim.md "KN5IO"):
// the textures, the materials (shader, blend and depth modes, properties
// into the material variables, texture mappings into the shader
// resources), the node tree with its meshes, each mesh compiled. Textures
// go through GraphicsManager's ResourceStore under "<kn5's folder>::<name>"
// and skin folders override them (KN5IO::addTextureFolder,
// getSkinOverridenTexturePath); skinned meshes with their bones (looked up
// as the file is read, the rest after it). Not ported yet: the DLC gate
// (the caller checks `dlcKey`).

#include "model/kn5.h"
#include "render/resource_store.h"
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
    std::vector<Texture> textures; // MaterialList::textures; the store owns them
    int textureErrors = 0;
    Kn5Scene() = default;
    Kn5Scene(Kn5Scene&&) = default;
    Kn5Scene& operator=(Kn5Scene&&) = delete;
    ~Kn5Scene();
};

// `bytes`: the whole file (the textures' data is read from it).
// `fileName`: KN5IO::loadingFilename, the path relative to the install as
// the caller passes it (e.g. "content/cars/<car>/<car>.kn5").
// `skinFolders`: KN5IO::skinOverridePath in addTextureFolder order, each
// relative to the install (CarLodManager::loadLod adds
// "content/cars/<car>/skins/<skin>").
Kn5Scene buildKn5Scene(const model::Kn5File& file, std::span<const std::uint8_t> bytes, GraphicsManager& graphics,
                       const std::string& fileName, const std::vector<std::string>& skinFolders = {});

// Model::load(file, graphics, importer) (0x140217d30): fileName kept;
// the importer's addTextureFolder(Path::getPath(file) + "/texture") (vtable
// +0), then its load(file) (vtable +8), whose node, when not null, becomes
// the model's child. `skinFolders`: those the caller added to the importer
// before (they come first). `importerFolders`: the importer's
// skinOverridePath, kept across calls with the same importer (the
// "<folder>/texture" entries accumulate, as in the original). The scene's
// materials are not kept by the model (the original's KN5IO keeps them in
// its MaterialList, its own). Callers: TrackAvatar::init3D, PitStop::PitStop.
void loadModel(Model& model, const model::Kn5File& file, std::span<const std::uint8_t> bytes, GraphicsManager& graphics,
               const std::string& fileName, std::vector<std::string>& importerFolders);

} // namespace oac::render
