#include "render/scene_kn5.h"

#include <cstdio>
#include <map>

namespace oac::render {

Kn5Scene::~Kn5Scene() {
    root.reset();
    materials.clear();
    for (kgl::KGLTexture* t : textures) kgl::kglDestroyTexture(t);
}

namespace {

struct Builder {
    const model::Kn5File& file;
    GraphicsManager& graphics;
    Kn5Scene& out;
    int version;

    std::unique_ptr<Node> node(const model::Kn5Node& n) {
        std::unique_ptr<Node> made;
        switch (n.nodeClass) {
        case model::Kn5NodeClass::eNode:
        case model::Kn5NodeClass::eTransform: {
            auto o = std::make_unique<Node>(n.name);
            if (n.nodeClass == model::Kn5NodeClass::eTransform) o->matrix = n.matrix;
            made = std::move(o);
            break;
        }
        case model::Kn5NodeClass::eMesh: {
            auto m = std::make_unique<Mesh>(n.name);
            m->castShadows = n.castShadows != 0;
            m->isVisible = n.isVisible != 0;
            m->isTransparent = n.isTransparent != 0;
            m->vertices.resize(n.vertices.size());
            for (std::size_t i = 0; i < n.vertices.size(); ++i) {
                const model::Kn5Vertex& v = n.vertices[i];
                m->vertices[i] = {{v.pos.x, v.pos.y, v.pos.z},
                                  {v.normal.x, v.normal.y, v.normal.z},
                                  {v.texCoord.x, v.texCoord.y},
                                  {v.tangent.x, v.tangent.y, v.tangent.z}};
            }
            m->indices = n.indices;
            if (n.materialId >= 0 && static_cast<std::size_t>(n.materialId) < out.materials.size())
                m->material = out.materials[static_cast<std::size_t>(n.materialId)];
            else
                std::printf("ERROR: matid=%d\n", n.materialId);
            // Older files leave the engine object's own values: not measured — 0.
            m->layer = n.layer.value_or(0);
            m->lodIN = n.lodIn.value_or(0.0f);
            m->lodOUT = n.lodOut.value_or(0.0f);
            if (n.boundingSphere) m->boundingSphere = *n.boundingSphere;
            if (n.isRenderable) m->isRenderable = *n.isRenderable != 0;
            made = std::move(m);
            break;
        }
        case model::Kn5NodeClass::eSkinnedMesh:
            ++out.skinnedSkipped; // SkinnedMesh: not ported
            return nullptr;
        default:
            std::printf("ERROR newNode IS NULL\n");
            return nullptr;
        }
        made->isActive = n.isActive != 0;
        for (const model::Kn5Node& c : n.children) {
            if (auto child = node(c)) made->addChild(std::move(child));
        }
        return made;
    }
};

void compileAll(Node& n) {
    if (auto* m = dynamic_cast<Mesh*>(&n)) m->compile();
    for (auto& c : n.nodes) compileAll(*c);
}

} // namespace

Kn5Scene buildKn5Scene(const model::Kn5File& file, std::span<const std::uint8_t> bytes, GraphicsManager& graphics,
                       const std::string& fileName) {
    Kn5Scene out;
    std::printf("LOADING MODEL %s\n", fileName.c_str());
    // loadTexture: an active texture's bytes through the resource store
    // (ResourceStore::getTextureFromBuffer), by name.
    std::map<std::string, kgl::KGLTexture*> byName;
    for (const model::Kn5Texture& t : file.textures) {
        if (t.active == 0) continue;
        if (byName.count(t.name) != 0) continue;
        if (t.dataOffset + static_cast<std::size_t>(t.size) > bytes.size()) continue;
        kgl::KGLTexture* k = kgl::kglCreateTextureFromBuffer(bytes.data() + t.dataOffset, static_cast<unsigned>(t.size));
        if (k == nullptr) continue;
        out.textures.push_back(k);
        byName[t.name] = k;
    }
    // loadMaterialsBinary.
    for (const model::Kn5Material& km : file.materials) {
        auto m = std::make_shared<Material>(km.name, &graphics);
        m->setShader(km.shader);
        if (km.alphaBlend != 0) m->blendMode = eAlphaBlend;
        if (km.alphaTested != 0) m->blendMode = eAlphaToCoverage;
        if (file.version > 4 && km.depthMode) {
            switch (*km.depthMode) {
            case 1: m->depthMode = eDepthNoWrite; break;
            case 2: m->depthMode = eDepthOff; break;
            default: m->depthMode = eDepthNormal; break;
            }
        }
        for (const model::Kn5ShaderProperty& p : km.properties) {
            MaterialVar* v = m->getVar(p.name);
            if (v == nullptr || v->var == nullptr) continue;
            v->fValue = p.valueA;
            v->fValue2 = p.valueB;
            v->fValue3 = p.valueC;
            v->fValue4 = p.valueD;
            // ksSpecularEXP below 1 is set to 1 (1.0f at __real@3f800000).
            if (p.name == "ksSpecularEXP" && v->fValue < 1.0f) v->fValue = 1.0f;
            v->set();
        }
        for (const model::Kn5TextureMapping& tm : km.mappings) {
            const int idx = m->getResourceIndex(tm.name);
            auto t = byName.find(tm.texture);
            if (idx < 0 || t == byName.end()) {
                std::printf("ERROR [%s] couldn't set texture %s for mat: %s res:%s\n", fileName.c_str(), tm.texture.c_str(),
                            km.name.c_str(), tm.name.c_str());
                ++out.textureErrors;
                continue;
            }
            m->resources[static_cast<std::size_t>(idx)].texture = t->second;
        }
        out.materials.push_back(std::move(m));
    }
    // loadBinaryV2 under a root, whose first child is the model (step 8).
    Builder b{file, graphics, out, file.version};
    std::unique_ptr<Node> top = b.node(file.root);
    out.root = std::move(top);
    if (out.root) {
        compileAll(*out.root);
        out.root->parent = nullptr;
    }
    return out;
}

} // namespace oac::render
