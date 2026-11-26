#include "car_mirror_manager.h"

namespace oac::app {

render::Mesh* getNodeChildMesh(render::Node& node, const std::string& name, bool recursive) {
    for (const auto& child : node.nodes) {
        if (child->name == name)
            if (auto* m = dynamic_cast<render::Mesh*>(child.get())) return m;
        if (recursive)
            if (render::Mesh* m = getNodeChildMesh(*child, name, true)) return m;
    }
    return nullptr;
}

CarMirrorManager::CarMirrorManager(const ks::INIReader* ini, render::Node& bodyTransform, render::GraphicsManager& graphics,
                                   const render::Texture& texture) {
    if (!ini) return;
    // MIRROR_0, MIRROR_1, … while the section exists.
    for (int i = 0;; ++i) {
        const std::string section = "MIRROR_" + std::to_string(i);
        if (!ini->hasSection(section)) break;
        const std::string name = ini->getString(section, "NAME");
        render::Mesh* mesh = getNodeChildMesh(bodyTransform, name, true);
        // A missing mesh, or one without a material, is skipped silently.
        if (mesh == nullptr || !mesh->material) continue;
        MirrorObject o;
        o.mesh = mesh;
        // Both materials are named "MIRROR_IN".
        o.inMaterial = std::make_shared<render::Material>("MIRROR_IN", &graphics);
        o.outMaterial = std::make_shared<render::Material>("MIRROR_IN", &graphics);
        render::Material& in = *o.inMaterial;
        in.setShader("ksPerPixel");
        in.setTexture("txDiffuse", texture);
        in.setVar("ksDiffuse", 0.0f);
        in.setVar("ksAmbient", 0.0f);
        in.setVar("ksEmissive", core::vec3f{1.0f, 1.0f, 1.0f});
        in.setVar("ksSpecular", 0.0f);
        in.setVar("ksSpecularEXP", 1.0f); // 0x3f800000
        render::Material& out = *o.outMaterial;
        out.setShader("ksPerPixelReflection");
        out.setTexture("txDiffuse", texture);
        out.setVar("ksDiffuse", 0.0f);
        out.setVar("ksAmbient", 0.0f);
        out.setVar("ksEmissive", core::vec3f{1.0f, 1.0f, 1.0f});
        out.setVar("ksSpecular", 0.0f);
        out.setVar("ksSpecularEXP", 255.0f); // 0x437f0000
        out.setVar("fresnelMaxLevel", 1.0f);  // 0x3f800000
        objects.push_back(std::move(o));
    }
}

void CarMirrorManager::update(bool onBoard) {
    for (MirrorObject& o : objects) o.mesh->material = onBoard ? o.inMaterial : o.outMaterial;
}

} // namespace oac::app
