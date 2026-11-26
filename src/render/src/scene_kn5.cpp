#include "render/scene_kn5.h"

#include "kscommon/path.h"

#include <cstdio>
#include <map>

namespace oac::render {

Kn5Scene::~Kn5Scene() {
    root.reset();
    materials.clear();
}

namespace {

// KN5IO::getSkinOverridenTexturePath (0x140214f90): the first folder whose
// `folder + "/" + name` exists (Path::fileExists), with
// "SKINNED TEXTURE %S FOUND, OVERRIDING"; else "".
std::string skinOverride(const std::vector<std::string>& folders, const ResourceStore& store, const std::string& name) {
    for (const std::string& f : folders) {
        const std::string p = f + "/" + name;
        if (store.fileExists(p)) {
            std::printf("SKINNED TEXTURE %s FOUND, OVERRIDING\n", p.c_str());
            return p;
        }
    }
    return "";
}

// The second try both callers make when the first finds nothing: the name
// after its last ':' (find_last_of(L"::")), else the whole name, through
// Path::getFileName.
std::string skinOverrideAfterColon(const std::vector<std::string>& folders, const ResourceStore& store,
                                   const std::string& name) {
    const std::size_t i = name.find_last_of(':');
    const std::string sub = i == std::string::npos ? name : name.substr(i + 1);
    return skinOverride(folders, store, ks::Path::getFileName(sub));
}

// MaterialList::getTextureFromName (0x14022b6c0): the first texture whose
// fileName equals `name`; else an empty Texture.
Texture textureFromName(const std::vector<Texture>& textures, const std::string& name) {
    for (const Texture& t : textures) {
        if (t.fileName == name) return t;
    }
    return {};
}

// BoneSolvePair (acs.pdb, 0x68): a bone not in the tree yet when its
// skinned mesh was read.
struct BoneSolvePair {
    SkinnedMesh* skinnedMesh;
    std::string boneName;
    core::mat44f matrix;
};

// loadBinaryV2 (0x140215aa0): a node is made, read, added to its parent
// (vtable +8, 0x140215ed5) and only then are its children read — so a
// skinned mesh's bones are looked up (root->findChildByName(name, true))
// in the tree read so far, in file order.
struct Builder {
    const model::Kn5File& file;
    GraphicsManager& graphics;
    Kn5Scene& out;
    int version;
    Node& root;                            // KN5IO::root, load's own root
    std::vector<BoneSolvePair> bonesToSolve; // KN5IO::bonesToSolve 0xa8

    void node(const model::Kn5Node& n, Node& parent) {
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
        case model::Kn5NodeClass::eSkinnedMesh: {
            auto m = std::make_unique<SkinnedMesh>(n.name);
            m->castShadows = n.castShadows != 0;
            m->isVisible = n.isVisible != 0;
            m->isTransparent = n.isTransparent != 0;
            for (const model::Kn5Bone& b : n.bones) {
                if (Node* bone = root.findChildByName(b.name, true))
                    m->addBone(bone, b.bindMatrix);
                else
                    bonesToSolve.push_back({m.get(), b.name, b.bindMatrix});
            }
            m->vertices.resize(n.skinnedVertices.size());
            for (std::size_t i = 0; i < n.skinnedVertices.size(); ++i) {
                const model::Kn5SkinnedVertex& v = n.skinnedVertices[i];
                m->vertices[i] = {{v.pos.x, v.pos.y, v.pos.z},
                                  {v.normal.x, v.normal.y, v.normal.z},
                                  {v.texCoord.x, v.texCoord.y},
                                  {v.tangent.x, v.tangent.y, v.tangent.z},
                                  {v.weights.x, v.weights.y, v.weights.z, v.weights.w},
                                  {v.bones.x, v.bones.y, v.bones.z, v.bones.w}};
            }
            m->indices = n.indices;
            if (n.materialId >= 0 && static_cast<std::size_t>(n.materialId) < out.materials.size())
                m->material = out.materials[static_cast<std::size_t>(n.materialId)];
            else
                std::printf("ERROR: matid=%d\n", n.materialId);
            // Older files leave the constructor's values: layer 0; lodIN and
            // lodOUT are Renderable's (not read — 0).
            m->layer = n.layer.value_or(0);
            m->lodIN = n.lodIn.value_or(0.0f);
            m->lodOUT = n.lodOut.value_or(0.0f);
            made = std::move(m);
            break;
        }
        default:
            std::printf("ERROR newNode IS NULL\n");
            return;
        }
        made->isActive = n.isActive != 0;
        Node* self = made.get();
        parent.addChild(std::move(made));
        for (const model::Kn5Node& c : n.children) node(c, *self);
    }

    // load (0x1402151a0), after the file: each queued bone by name from the
    // root ("ERROR LATE SOLVING BONE: %S" when still missing), appended to
    // its mesh's bones (the lambda at 0x140214140).
    void solveBones() {
        for (const BoneSolvePair& p : bonesToSolve) {
            if (Node* bone = root.findChildByName(p.boneName, true))
                p.skinnedMesh->addBone(bone, p.matrix);
            else
                std::printf("ERROR LATE SOLVING BONE: %s\n", p.boneName.c_str());
        }
    }
};

} // namespace

Kn5Scene buildKn5Scene(const model::Kn5File& file, std::span<const std::uint8_t> bytes, GraphicsManager& graphics,
                       const std::string& fileName, const std::vector<std::string>& skinFolders) {
    Kn5Scene out;
    ResourceStore& store = *graphics.resourceStore;
    // KN5IO::load (0x1402151a0) prints both lines before the textures.
    std::printf("LOADING MODEL %s\n", fileName.c_str());
    std::printf("VERSION=%d\n", file.version);
    // Both loadTexture and the mappings key a texture by
    // Path::getPath(loadingFilename) + "::" + its name: the kn5's folder, so
    // the files of one folder (a car's LODs) share their textures.
    const std::string folder = ks::Path::getPath(fileName);
    // loadMaterialsBinary (0x140216240): the file's texture count first.
    std::printf("Loading %d textures\n", static_cast<int>(file.textures.size()));
    // loadTexture (0x1402171a0), for each active texture.
    for (const model::Kn5Texture& t : file.textures) {
        if (t.active == 0) continue;
        std::string over = skinOverride(skinFolders, store, ks::Path::getFileName(t.name));
        if (over.empty()) over = skinOverrideAfterColon(skinFolders, store, t.name);
        const std::string key = folder + "::" + t.name;
        Texture tex;
        if (!over.empty()) {
            // From the skin folder (LINEAR mips), its fileName replaced by
            // the key; the embedded bytes skipped.
            tex = store.getTexture(over, false);
            tex.fileName = key;
        } else if (store.hasTexture(key)) {
            tex = store.getTextureFromBuffer(key, nullptr, 0);
        } else {
            if (t.dataOffset + static_cast<std::size_t>(t.size) > bytes.size()) continue; // the reader's own bound
            tex = store.getTextureFromBuffer(key, bytes.data() + t.dataOffset, static_cast<std::size_t>(t.size));
        }
        out.textures.push_back(tex);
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
        // The mappings (loadMaterialsBinary, 0x140216240): a resource the
        // shader does not have is skipped silently.
        for (const model::Kn5TextureMapping& tm : km.mappings) {
            const int idx = m->getResourceIndex(tm.name);
            if (idx < 0) continue;
            MaterialResource& res = m->resources[static_cast<std::size_t>(idx)];
            const std::string key = folder + "::" + tm.texture;
            // The key is compared with L"NULL" first (never equal: it holds
            // "::"); equal, nothing is looked up.
            if (key != "NULL") {
                std::string over = skinOverride(skinFolders, store, tm.texture);
                if (over.empty()) over = skinOverrideAfterColon(skinFolders, store, tm.texture);
                Texture tex;
                if (over.empty()) {
                    // This file's textures by fileName (the key), then the
                    // store by the key (another file of the folder).
                    tex = textureFromName(out.textures, key);
                    if (tex.kid == nullptr) tex = store.getTexture(key, false);
                } else {
                    std::printf("Assign texture override for textureless kn5. RES: %s  FILENAME:%s\n", res.name.c_str(),
                                over.c_str());
                    tex = store.getTexture(over, false);
                }
                res.texture = tex.kid;
                res.fileName = tex.fileName;
            }
            if (res.texture == nullptr) {
                std::printf("ERROR [%s] couldn't set texture %s for mat: %s res:%s\n", fileName.c_str(), tm.texture.c_str(),
                            km.name.c_str(), tm.name.c_str());
                ++out.textureErrors;
            }
        }
        out.materials.push_back(std::move(m));
    }
    // loadBinaryV2 under load's own root; the bones solved; the root's first
    // child is the model (removeChild, the root deleted).
    Node loadRoot("");
    Builder b{file, graphics, out, file.version, loadRoot, {}};
    b.node(file.root, loadRoot);
    b.solveBones();
    if (!loadRoot.nodes.empty()) out.root = loadRoot.removeChild(loadRoot.nodes.front().get());
    // Compiling is the caller's in the original (KN5IO::load does not);
    // done here so a scene comes out drawable: Node::compile down the tree.
    if (out.root) out.root->compile(&graphics);
    return out;
}

void loadModel(Model& model, const model::Kn5File& file, std::span<const std::uint8_t> bytes, GraphicsManager& graphics,
               const std::string& fileName, std::vector<std::string>& importerFolders) {
    model.fileName = fileName;
    // importer->addTextureFolder(Path::getPath(file) + L"/texture") before
    // importer->load(file) — into the importer's own list, which the next
    // Model::load with the same importer keeps.
    importerFolders.push_back(ks::Path::getPath(fileName) + "/texture");
    Kn5Scene scene = buildKn5Scene(file, bytes, graphics, fileName, importerFolders);
    if (scene.root) model.addChild(std::move(scene.root));
}

} // namespace oac::render
