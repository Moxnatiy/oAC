#pragma once

// KunosSim's scene graph: Material, Node, Mesh, the filters a pass draws
// through and the world-matrix traversal (docs/functions/KunosSim.md, "The
// 3D scene without post-processing"). Not ported yet: SkinnedMesh, the
// frustum test (BoundingFrustum::intersect), the PVS (PvsProcessor), the
// shadow pass.

#include "core/math.h"
#include "render/cbuffer.h"
#include "render/frustum.h"
#include "render/graphics_manager.h"
#include "render/shader.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace oac::render {

// RenderPassID (acs.pdb).
enum RenderPassID { Opaque = 0, Transparent = 1, Shadowgen = 2 };

// MaterialVar (acs.pdb, 0x90): the values by type and the variable on the
// material's own constant buffer.
struct MaterialVar {
    // MaterialVar(var) (0x140209c60): the variable's name, every value 0
    // (mValue too — not the identity), then set(): the zero of the
    // variable's type written into its buffer.
    explicit MaterialVar(ShaderVariable* v);

    std::string name;            // 0x0
    float fValue = 0.0f;         // 0x20
    core::vec2f fValue2;         // 0x24
    core::vec3f fValue3;         // 0x2c
    core::vec4f fValue4;         // 0x38
    core::mat44f mValue;         // 0x48
    ShaderVariable* var = nullptr; // 0x88
    // MaterialVar::set (0x14005d880): the value of the variable's type into
    // its buffer.
    void set();
    // setFloat(v) (0x14005d8d0): fValue = v, then set().
    void setFloat(float v) {
        fValue = v;
        set();
    }
    // setFloat3(v) (0x1400e03c0): fValue3 = v, then set().
    void setFloat3(const core::vec3f& v) {
        fValue3 = v;
        set();
    }
    // getFloat3 (0x1400ddff0).
    core::vec3f getFloat3() const { return fValue3; }
    // copyValues(other) (0x14020a850): all five values, then set().
    void copyValues(const MaterialVar& o);
};

// MaterialResource (acs.pdb, 0x50): a shader resource's slot, its texture
// and its name.
struct MaterialResource {
    int slot = 0;                       // 0x0
    kgl::KGLTexture* texture = nullptr; // 0x8 (Texture's kid)
    std::string fileName;               // 0x10 (Texture's fileName)
    std::string name;                   // 0x30
};

struct RenderContext;

// Material (acs.pdb, 0xb0).
class Material {
public:
    // Material(name, graphics) (0x140209970).
    Material(std::string name, GraphicsManager* graphics);
    // Material(const Material*) (0x140209a40): name, blend mode, doubleFace;
    // the same shader by name (createCBuffers, initShaderVars(true)); the
    // resources copied; each var's values copied (copyValues, by index); a
    // new guid; depth mode, doubleFaceShadow.
    explicit Material(const Material* other);
    // setTexture(resource, texture) (0x14020b740): the first resource of
    // that name gets the texture's kid and fileName; none → "ERROR:
    // Material::setTexture CANT FIND Resource %S for shader %S".
    void setTexture(const std::string& resource, const Texture& texture);
    // setVar(name, v) (0x14020b870 vec3f, 0x14020b910 vec4f, 0x14020b9b0
    // float): the var of that name (none: nothing) gets fValue3 / fValue4 /
    // fValue, then set().
    void setVar(const std::string& n, const core::vec3f& v);
    void setVar(const std::string& n, const core::vec4f& v);
    void setVar(const std::string& n, float v);
    // setShader(name) (0x14020b700): the shader by name; when it changed
    // and exists, createCBuffers and initShaderVars(false).
    void setShader(const std::string& shaderName);
    // getVar(name) (0x14020ab30): the material variable of that name.
    MaterialVar* getVar(const std::string& name);
    // getResourceIndex(name) (0x14020aa40): the resource of that name, −1
    // when none.
    int getResourceIndex(const std::string& name) const;
    // apply(ctx) (0x14020a6e0).
    void apply(const RenderContext& ctx);

    std::string name;                                   // 0x0
    Shader* shader = nullptr;                           // 0x20
    bool doubleFace = false;                            // 0x28
    bool wireFrame = false;                             // 0x29: not used yet
    GraphicsManager* graphics = nullptr;                // 0x30
    std::vector<std::unique_ptr<MaterialVar>> vars;     // 0x38
    std::vector<MaterialResource> resources;            // 0x50
    std::vector<std::unique_ptr<CBuffer>> cBuffers;     // 0x68
    std::vector<std::unique_ptr<ShaderVariable>> shaderVars; // 0x80
    int guid = 0;                                       // 0x98
    DepthMode depthMode = eDepthNormal;                 // 0x9c
    BlendMode blendMode = eOpaque;                      // 0xa0
    CullMode cullMode = eCullFront;                     // 0xa4
    bool doubleFaceShadow = false;                      // 0xa8: not used yet
    static int guidCount;

private:
    // createCBuffers (0x14020a940): one per shader constant buffer, the
    // shader's size and slot.
    void createCBuffers();
    // initShaderVars(keep) (0x14020ac30).
    void initShaderVars(bool keep);
    // resetVars (0x14020b540): each var's name emptied and the list
    // cleared (the original leaks the vars; ours frees them).
    void resetVars();
};

class Renderable;

// MaterialFilter (vtable +8 apply 0x140219d90): a material applied only
// when it differs from the last one.
class MaterialFilter {
public:
    virtual ~MaterialFilter() = default;
    virtual void apply(Material& m, const RenderContext& ctx);
    // resetMaterialCache (0x140219dd0).
    void resetMaterialCache() { lastMaterial_ = nullptr; }

private:
    Material* lastMaterial_ = nullptr;
};

// What CameraMeshFilter reads of its camera (acs.pdb Camera): matrix's
// translation (M41..M43, +0x3c), fov (+0x8, degrees), lodMultiplier
// (+0x1c0), frustum (+0xa0; null: no frustum test — a viewing aid only).
struct CameraLod {
    core::vec3f position;
    float fov = 0.0f;
    float lodMultiplier = 1.0f;
    const BoundingFrustum* frustum = nullptr;
};

// CameraMeshFilter(camera, pass, layer) (0x140219a90); isVisible (vtable
// +8, 0x140219af0).
class CameraMeshFilter {
public:
    CameraMeshFilter(const CameraLod* camera, RenderPassID pass, int layer) : camera_(camera), pass_(pass), layer_(layer) {}
    // `world`: the world matrix in force (Node::render set it).
    bool isVisible(const Renderable& mesh, const core::mat44f& world) const;
    RenderPassID passID() const { return pass_; }
    int maxLayer() const { return layer_; } // IMeshRenderFilter::maxLayer (+0xc)

private:
    const CameraLod* camera_;
    RenderPassID pass_;
    int layer_;
};

// RenderContext (acs.pdb): what a pass hands every node.
struct RenderContext {
    GraphicsManager* graphics = nullptr;
    MaterialFilter* materialFilter = nullptr;
    CameraMeshFilter* meshFilter = nullptr;
    // The camera rendering (SkyBox::render reads its isCubeMapCamera);
    // null where a pass has no PassCamera (the shadow maps').
    const struct PassCamera* camera = nullptr;
};

// Node (acs.pdb, 0xe0).
class Node {
public:
    // Node(name) (0x14020db10): active, identity matrices, needsMatrixWS 1.
    explicit Node(std::string name) : name(std::move(name)) {}
    // Node(const Node&) (0x14020d9c0): name, isActive, matrix, isWSIdentity,
    // matrixWS, priority, needsMatrixWS — no children, no parent.
    Node(const Node& o);
    Node& operator=(const Node&) = delete;
    virtual ~Node() = default;
    // addChild (0x14020dd80; vtable +8).
    virtual void addChild(std::unique_ptr<Node> child);
    // compile(ctx) (0x14020ddd0; vtable +0x10): each child's compile.
    virtual void compile(GraphicsManager* graphics);
    // render(ctx) (0x14020e510; vtable +0x18).
    virtual void render(const RenderContext& ctx);
    // removeChild(node) (0x14020e4a0; vtable +0x20): taken out of the list
    // (order kept), its parent cleared; ours hands it back.
    std::unique_ptr<Node> removeChild(Node* child);
    // findChildrenByName(name, out) (0x14020df50; vtable +0x30): this node
    // when its name equals, then each child's search.
    virtual void findChildrenByName(const std::string& name, std::vector<Node*>& out);
    // findChildrenByPrefix(prefix, out) (0x14020e050; vtable +0x38): this
    // node when wcsstr(name, prefix) is the name's start (the first
    // occurrence at 0), then each child's search.
    virtual void findChildrenByPrefix(const std::string& prefix, std::vector<Node*>& out);
    // getWorldMatrix (0x14020e190; vtable +0x40): matrix, times the
    // parent's getWorldMatrix (XMMatrixMultiply(matrix, parent's)) — a walk
    // up the tree, not matrixWS.
    virtual core::mat44f getWorldMatrix() const;
    // localToWorld(p) (0x14020e230): transform(p, getWorldMatrix(), false).
    core::vec3f localToWorld(const core::vec3f& p) const;
    // worldToLocal(p) (0x14020e730): p through XMMatrixInverse(world),
    // ((y·i21 + x·i11) + z·i31) + i41 per component.
    core::vec3f worldToLocal(const core::vec3f& p) const;
    // worldToLocalNormal(n) (0x14020e8d0): the same without the
    // translation.
    core::vec3f worldToLocalNormal(const core::vec3f& n) const;
    // visit(onVisit, onPostVisit) (0x14020e610): onVisit(this) true → each
    // child's visit, then onPostVisit(this) when it is set.
    void visit(const std::function<bool(Node*)>& onVisit, const std::function<void(Node*)>& onPostVisit);
    // getActive (0x1400663c0), setActive (0x1400a44f0), getParent
    // (0x14020e180).
    bool getActive() const { return isActive; }
    void setActive(bool a) { isActive = a; }
    Node* getParent() const { return parent; }
    // findChildByName(name, recursive) (0x14020de40; vtable +0x28): each
    // child in order — its name equal → it; else, when `recursive`, the
    // child's own search — depth first, pre-order. Null when none.
    Node* findChildByName(const std::string& name, bool recursive);

    core::mat44f matrix;                        // 0x8
    core::mat44f matrixWS;                      // 0x48
    bool isWSIdentity = false;                  // 0x88: not used yet
    std::vector<std::unique_ptr<Node>> nodes;   // 0x90
    Node* parent = nullptr;                     // 0xa8
    int priority = 0;                           // 0xb0: not used yet
    bool needsMatrixWS = true;                  // 0xb4: 1 from Node(name) (0x14020dc41)
    std::string name;                           // 0xb8
    bool isActive = true;                       // 0xd8
};

// NodeEvent (acs.pdb 0xf8: Node, evOnRender 0xe0 — Event<OnNodeRenderEvent>):
// a node whose render hands the context to its handlers first.
class NodeEvent : public Node {
public:
    // NodeEvent(name) (0x14021e4c0): Node(name), no handlers.
    explicit NodeEvent(std::string name) : Node(std::move(name)) {}
    // render(ctx) (0x14021e5c0): when isActive (+0xd8), every handler with
    // {this, ctx} in order; then Node::render.
    void render(const RenderContext& ctx) override;
    std::vector<std::function<void(const RenderContext&)>> evOnRender; // 0xe0
};

// Triangle (acs.pdb, 0x40: vtable, points 0x8, plane 0x2c).
// Triangle(a, b, c) (0x14020ba60): e1 = a − b and e2 = a − c, each scaled
// by 1/√((y² + x²) + z²) unless that root is 0 (UCOMISS/JZ); the normal
// e2 × e1 = (e2.z·e1.y − e2.y·e1.z, e2.x·e1.z − e2.z·e1.x, e2.y·e1.x −
// e2.x·e1.y), normalised the same way; d = −((n.x·a.x + n.y·a.y) + n.z·a.z).
struct Triangle {
    Triangle(const core::vec3f& a, const core::vec3f& b, const core::vec3f& c);
    core::vec3f points[3];
    plane4f plane;
};

// Renderable (acs.pdb, 0x108): what CameraMeshFilter reads of a mesh.
// Renderable(name) (0x14021c260): castShadows and isVisible true, the rest
// 0 (the sphere zeroed).
class Renderable : public Node {
public:
    explicit Renderable(std::string name) : Node(std::move(name)) {}
    bool castShadows = true;       // 0xe0
    bool isVisible = true;         // 0xe1
    bool isTransparent = false;    // 0xe2
    bool noCull = false;           // 0xe3
    core::sphere boundingSphere;   // 0xe4
    int layer = 0;                 // 0xf4
    float lodIN = 0.0f;            // 0xf8
    float lodOUT = 0.0f;           // 0xfc
    bool isStatic = false;         // 0x100
};

// Mesh (acs.pdb, 0x168).
class Mesh : public Renderable {
public:
    // Mesh(name) (0x140225be0): needsMatrixWS = 0 (0x140225c91) — a mesh is
    // drawn with its parent node's world matrix (Node::render sets it).
    explicit Mesh(std::string name) : Renderable(std::move(name)) { needsMatrixWS = false; }
    ~Mesh() override;
    // addChild (0x140225ee0): "ERROR:  Mesh::addChild is not allowed" and
    // ksGenerateCrash.
    void addChild(std::unique_ptr<Node> child) override;
    // render(ctx) (0x1402261a0).
    void render(const RenderContext& ctx) override;
    // compile (0x140225f00): the vertex and index buffers, the bounding
    // sphere, the compiled counts.
    void compile(GraphicsManager* graphics) override;
    // getTriangle(i) (0x140226120): Triangle(the positions of indices 3i,
    // 3i+1, 3i+2).
    Triangle getTriangle(int i) const;

    struct Vertex {
        float pos[3], normal[3], uv[2], tangent[3];
    };
    std::vector<Vertex> vertices;          // 0x108 (MeshVertex, 44 bytes)
    std::vector<std::uint16_t> indices;    // 0x120
    std::shared_ptr<Material> material;    // 0x138
    bool isRenderable = true;              // 0x148
    kgl::KGLVertexBuffer* vb = nullptr;    // 0x150
    kgl::KGLIndexBuffer* ib = nullptr;     // 0x158
    unsigned compiledIndicesCount = 0;     // 0x160
    unsigned compiledVerticesCount = 0;    // 0x164

private:
    // updateBoundingSphere (0x140226280).
    void updateBoundingSphere();
};

// SkinnedBone (acs.pdb, 0x68).
struct SkinnedBone {
    Node* bone = nullptr;          // 0x0
    core::mat44f offsetMatrix;     // 0x8
    std::string connectionName;    // 0x48: the bone node's name
};

// SkinnedMesh (acs.pdb, 0x188): a mesh whose vertices follow up to four
// bone nodes, the bone matrices in a constant buffer at slot 13.
class SkinnedMesh : public Renderable {
public:
    // SkinnedMesh(name) (0x14022bda0): castShadows and isVisible 1
    // (dword 0x101 at +0xe0), layer 0, needsMatrixWS 0 (0x14022be7b..8b).
    explicit SkinnedMesh(std::string name);
    ~SkinnedMesh() override;
    // render(ctx) (0x14022cdc0; vtable +0x18).
    void render(const RenderContext& ctx) override;
    // compile(ctx) (0x14022c910): the buffers, the bounding sphere, the
    // bones buffer, the compiled counts — all only when there are indices.
    void compile(GraphicsManager* graphics) override;
    // addBone(node, offset) (0x14022c7a0): {node, offset, node's name}
    // appended.
    void addBone(Node* bone, const core::mat44f& offset);

    struct Vertex {
        float pos[3], normal[3], uv[2], tangent[3], weights[4], bones[4];
    };
    std::vector<Vertex> vertices;          // 0x108 (SkinnedMeshVertex, 76 bytes)
    std::vector<std::uint16_t> indices;    // 0x120
    std::shared_ptr<Material> material;    // 0x138
    std::vector<SkinnedBone> bones;        // 0x148
    kgl::KGLVertexBuffer* vb = nullptr;    // 0x160
    kgl::KGLIndexBuffer* ib = nullptr;     // 0x168
    std::unique_ptr<CBuffer> bonesBuffer;  // 0x170
    std::vector<core::mat44f> bonesStagingBuffer; // 0x178 (new mat44f[n], zeroed)
    unsigned compiledIndicesCount = 0;     // 0x180
    unsigned compiledVerticesCount = 0;    // 0x184

private:
    // updateBoundingSphere (0x14022cf30).
    void updateBoundingSphere();
    // initBonesBuffer(graphics) (0x14022cb30).
    void initBonesBuffer();
    // updateBonesBuffer(ctx) (0x14022ce90).
    void updateBonesBuffer();
};

// Model (acs.pdb, 0x100): a node with the file it was loaded from;
// Model::load is render/scene_kn5.h's loadModel.
class Model : public Node {
public:
    // Model(name) (0x140217c20).
    explicit Model(std::string name) : Node(std::move(name)) {}
    std::string fileName; // 0xe0
};

// WorldMatrixTraverser::traverse (0x14021abf0): for an active node that
// needs a world matrix or has children, matrixWS = matrix (no parent) or
// matrix · parent's matrixWS; then the children.
void traverseWorldMatrices(Node& node);

} // namespace oac::render
