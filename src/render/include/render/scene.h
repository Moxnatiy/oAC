#pragma once

// KunosSim's scene graph: Material, Node, Mesh, the filters a pass draws
// through and the world-matrix traversal (docs/functions/KunosSim.md, "The
// 3D scene without post-processing"). Not ported yet: SkinnedMesh, the
// frustum test (BoundingFrustum::intersect), the PVS (PvsProcessor), the
// shadow pass.

#include "core/math.h"
#include "render/cbuffer.h"
#include "render/graphics_manager.h"
#include "render/shader.h"

#include <memory>
#include <string>
#include <vector>

namespace oac::render {

// RenderPassID (acs.pdb).
enum RenderPassID { Opaque = 0, Transparent = 1, Shadowgen = 2 };

// MaterialVar (acs.pdb, 0x90): the values by type and the variable on the
// material's own constant buffer.
struct MaterialVar {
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
};

class Mesh;

// MaterialFilter (vtable +8 apply 0x140219d90): a material applied only
// when it differs from the last one.
class MaterialFilter {
public:
    void apply(Material& m, const RenderContext& ctx);
    // resetMaterialCache (0x140219dd0).
    void resetMaterialCache() { lastMaterial_ = nullptr; }

private:
    Material* lastMaterial_ = nullptr;
};

// What CameraMeshFilter reads of its camera: Camera::matrix's translation
// (M41..M43), fov (degrees), lodMultiplier.
struct CameraLod {
    core::vec3f position;
    float fov = 0.0f;
    float lodMultiplier = 1.0f;
};

// CameraMeshFilter(camera, pass, layer) (0x140219a90); isVisible (vtable
// +8, 0x140219af0).
class CameraMeshFilter {
public:
    CameraMeshFilter(const CameraLod* camera, RenderPassID pass, int layer) : camera_(camera), pass_(pass), layer_(layer) {}
    // `world`: the world matrix in force (Node::render set it).
    bool isVisible(const Mesh& mesh, const core::mat44f& world) const;
    RenderPassID passID() const { return pass_; }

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
};

// Node (acs.pdb, 0xe0).
class Node {
public:
    explicit Node(std::string name) : name(std::move(name)) {}
    virtual ~Node() = default;
    // render(ctx) (0x14020e510; vtable +0x18).
    virtual void render(const RenderContext& ctx);
    // addChild (0x14020dd80).
    void addChild(std::unique_ptr<Node> child);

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

// Mesh (acs.pdb, 0x168) with Renderable's fields (0xe0..0x100).
class Mesh : public Node {
public:
    // Mesh(name) (0x140225be0): needsMatrixWS = 0 (0x140225c91) — a mesh is
    // drawn with its parent node's world matrix (Node::render sets it).
    explicit Mesh(std::string name) : Node(std::move(name)) { needsMatrixWS = false; }
    ~Mesh() override;
    // render(ctx) (0x1402261a0).
    void render(const RenderContext& ctx) override;
    // compile (0x140225f00): the vertex and index buffers, the bounding
    // sphere, the compiled counts.
    void compile();

    // Renderable
    bool castShadows = false;      // 0xe0
    bool isVisible = true;         // 0xe1
    bool isTransparent = false;    // 0xe2
    bool noCull = false;           // 0xe3
    core::sphere boundingSphere;   // 0xe4
    int layer = 0;                 // 0xf4
    float lodIN = 0.0f;            // 0xf8
    float lodOUT = 0.0f;           // 0xfc
    bool isStatic = false;         // 0x100
    // Mesh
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

// WorldMatrixTraverser::traverse (0x14021abf0): for an active node that
// needs a world matrix or has children, matrixWS = matrix (no parent) or
// matrix · parent's matrixWS; then the children.
void traverseWorldMatrices(Node& node);

} // namespace oac::render
