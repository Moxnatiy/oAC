#pragma once

// CarMirrorManager (acs.exe 1.16.4, CarMirrorManager.obj; acs.pdb 0x78): a
// game object of the CarAvatar ("MIRROR_MANAGER") that puts the mirror
// texture on the car's mirror meshes — an emissive material seen from the
// cockpit, a reflective one from outside. docs/functions/acs.md "The
// mirrors".

#include "kscommon/ini_reader.h"
#include "render/resource_store.h"
#include "render/scene.h"

#include <memory>
#include <string>
#include <vector>

namespace oac::app {

// MirrorObject (acs.pdb 0x28).
struct MirrorObject {
    render::Mesh* mesh = nullptr;                  // 0x0
    std::shared_ptr<render::Material> inMaterial;  // 0x8: ksPerPixel, emissive
    std::shared_ptr<render::Material> outMaterial; // 0x18: ksPerPixelReflection
};

// Node::getNodeChild<Mesh>(name, recursive) (0x1400e5d50): each child in
// order — the first whose name equals `name` and that is a Mesh
// (__RTDynamicCast); else, recursive, the same search in that child's
// subtree; null when none.
render::Mesh* getNodeChildMesh(render::Node& node, const std::string& name, bool recursive);

class CarMirrorManager {
public:
    // CarMirrorManager(car, texture) (0x1400e5f20). `mirrorsIni`: the car's
    // data/mirrors.ini through CarAvatar::openINI (data.acd first); null
    // when not ready. `bodyTransform`: car->bodyTransform.
    CarMirrorManager(const ks::INIReader* mirrorsIni, render::Node& bodyTransform, render::GraphicsManager& graphics,
                     const render::Texture& texture);
    // update(dt) (0x1400e6fc0): each mesh's material = inMaterial when
    // ACCameraManager::isCameraOnBoard(car), else outMaterial.
    void update(bool onBoard);

    std::vector<MirrorObject> objects; // 0x60
};

} // namespace oac::app
