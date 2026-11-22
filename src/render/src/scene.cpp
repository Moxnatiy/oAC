#include "render/scene.h"

#include <cmath>
#include <cstdio>

namespace oac::render {

int Material::guidCount = 0;

void MaterialVar::set() {
    if (var == nullptr) return;
    switch (var->type) {
    case VariableType::Float: var->set(&fValue); break;
    case VariableType::Float2: var->set(&fValue2); break;
    case VariableType::Float3: var->set(&fValue3); break;
    case VariableType::Float4: var->set(&fValue4); break;
    case VariableType::Matrix: var->set(&mValue); break;
    default: break;
    }
}

Material::Material(std::string n, GraphicsManager* g) : name(std::move(n)), graphics(g) {
    guid = guidCount++;
}

void Material::setShader(const std::string& shaderName) {
    Shader* s = graphics->getShader(shaderName);
    if (s == shader) return;
    shader = s;
    if (shader == nullptr) return;
    createCBuffers();
    initShaderVars(false);
}

void Material::createCBuffers() {
    cBuffers.clear();
    for (const auto& cb : shader->cBuffers) cBuffers.push_back(std::make_unique<CBuffer>(cb->slot, cb->size));
}

// For each shader variable: the material's buffer with the variable's
// slot, a ShaderVariable(name, buffer, offset, size) on it and a
// MaterialVar over that; with `keep`, the old values by name. Then the
// resources from the shader's (name, slot), a kept texture by name or slot.
void Material::initShaderVars(bool keep) {
    std::vector<std::unique_ptr<MaterialVar>> old = std::move(vars);
    vars.clear();
    shaderVars.clear();
    for (const auto& sv : shader->vars) {
        CBuffer* buffer = nullptr;
        for (auto& cb : cBuffers) {
            if (cb->slot == sv->buffer->slot) {
                buffer = cb.get();
                break;
            }
        }
        if (buffer == nullptr) {
            std::printf("ERROR: Material::getBufferFromSlot, Buffer not found! slot:%d\n", sv->buffer->slot);
            buffer = sv->buffer;
        }
        shaderVars.push_back(std::make_unique<ShaderVariable>(sv->name, buffer, sv->offset, sv->size));
        auto mv = std::make_unique<MaterialVar>();
        mv->name = sv->name;
        mv->var = shaderVars.back().get();
        if (keep) {
            for (const auto& o : old) {
                if (o->name == mv->name) {
                    mv->fValue = o->fValue;
                    mv->fValue2 = o->fValue2;
                    mv->fValue3 = o->fValue3;
                    mv->fValue4 = o->fValue4;
                    mv->mValue = o->mValue;
                    break;
                }
            }
        }
        vars.push_back(std::move(mv));
    }
    std::vector<MaterialResource> oldRes = std::move(resources);
    resources.clear();
    for (const ShaderResource& r : shader->resources) {
        MaterialResource m;
        m.slot = r.slot;
        m.name = r.name;
        if (keep) {
            // Every old resource is visited; one with the same name or the
            // same slot gives its Texture (kid and fileName), the last such
            // wins (initShaderVars, 0x14020b14b: `name == || slot ==`).
            for (const auto& o : oldRes) {
                if (o.name == r.name || o.slot == r.slot) {
                    m.texture = o.texture;
                    m.fileName = o.fileName;
                }
            }
        }
        resources.push_back(m);
    }
}

MaterialVar* Material::getVar(const std::string& n) {
    for (auto& v : vars) {
        if (v->name == n) return v.get();
    }
    return nullptr;
}

int Material::getResourceIndex(const std::string& n) const {
    for (std::size_t i = 0; i < resources.size(); ++i) {
        if (resources[i].name == n) return static_cast<int>(i);
    }
    return -1;
}

void Material::apply(const RenderContext& ctx) {
    graphics->setBlendMode(blendMode);
    graphics->setCullMode(cullMode);
    if (ctx.meshFilter != nullptr && ctx.meshFilter->passID() == Opaque) graphics->setDepthMode(depthMode);
    if (doubleFace) graphics->setCullMode(eCullNone);
    for (const MaterialResource& r : resources) graphics->setTexture(r.slot, r.texture);
    graphics->setShader(shader);
    for (auto& cb : cBuffers) cb->commit();
}

void MaterialFilter::apply(Material& m, const RenderContext& ctx) {
    if (&m == lastMaterial_) return;
    m.apply(ctx);
    lastMaterial_ = &m;
}

// isVisible (0x140219af0): the layer, the pass (shadows only for casters,
// transparent meshes only in the transparent and shadow passes, opaque
// ones not in the transparent pass), visibility outside the shadow pass,
// then unless `noCull` the LOD range from the camera: the squared distance
// times (clamp(fov · 0.0125 (0x3c4ccccd), 0, 1) · lodMultiplier)² against
// lodIN² and max(lodOUT, radius)²; then the camera's frustum. Branches as
// the disassembly takes them (0x140219af0..0x140219d2a).
bool CameraMeshFilter::isVisible(const Renderable& m, const core::mat44f& world) const {
    if (layer_ < m.layer) return false;
    if (pass_ == Shadowgen && !m.castShadows) return false;
    if (m.isTransparent) {
        if (static_cast<unsigned>(pass_) - 1u > 1u) return false;
    } else if (pass_ == Transparent) {
        return false;
    }
    if (pass_ != Shadowgen && !m.isVisible) return false;
    if (m.noCull || camera_ == nullptr) return true;
    // f = clamp(fov · 0.0125 (0x3c4ccccd at 0x1404ec5c8), 0, 1): above 1 →
    // 1 (COMISS/JA); not ≥ 0 → 0 (JNC: a NaN gives 0); times lodMultiplier.
    const float k = camera_->fov * 0.0125000002f;
    float f;
    if (k > 1.0f)
        f = 1.0f;
    else if (k >= 0.0f)
        f = k;
    else
        f = 0.0f;
    f = f * camera_->lodMultiplier;
    // isStatic: the stored sphere for both tests (0x140219c76); else the
    // sphere through the world matrix (sphere::transform, 0x140219bc2): its
    // centre for the distance, the stored radius for lodOUT's floor, the
    // whole transformed sphere for the frustum.
    const core::sphere s = m.isStatic ? m.boundingSphere : transformSphere(m.boundingSphere, world);
    // The LOD range unless lodIN and lodOUT are both 0 (UCOMISS + JNZ/JZ).
    const bool inZero = !(m.lodIN < 0.0f) && !(m.lodIN > 0.0f);
    const bool outZero = !(m.lodOUT < 0.0f) && !(m.lodOUT > 0.0f);
    if (!(inZero && outZero)) {
        const float dy = camera_->position.y - s.center.y;
        const float dx = camera_->position.x - s.center.x;
        const float dz = camera_->position.z - s.center.z;
        const float d = (dy * dy + dx * dx + dz * dz) * f * f;
        const float out = m.lodOUT > m.boundingSphere.radius ? m.lodOUT : m.boundingSphere.radius;
        if (!(d >= m.lodIN * m.lodIN)) return false; // JC: below, or a NaN
        if (d > out * out) return false;              // JA
    }
    // BoundingFrustum::intersect on the camera's frustum (Camera +0xa0).
    return camera_->frustum == nullptr || camera_->frustum->intersect(s);
}

void Node::addChild(std::unique_ptr<Node> child) {
    child->parent = this;
    nodes.push_back(std::move(child));
}

void Node::render(const RenderContext& ctx) {
    ctx.graphics->setWorldMatrix(matrixWS);
    for (auto& c : nodes) {
        if (c->isActive) c->render(ctx);
    }
}

Node* Node::findChildByName(const std::string& n, bool recursive) {
    for (auto& c : nodes) {
        if (c->name == n) return c.get();
        if (recursive) {
            if (Node* f = c->findChildByName(n, true)) return f;
        }
    }
    return nullptr;
}

SkinnedMesh::SkinnedMesh(std::string n) : Renderable(std::move(n)) {
    castShadows = true;
    isVisible = true;
    needsMatrixWS = false;
}

SkinnedMesh::~SkinnedMesh() {
    if (vb != nullptr) kgl::kglDestroyVertexBuffer(vb);
    if (ib != nullptr) kgl::kglDestroyIndexBuffer(ib);
}

void SkinnedMesh::addBone(Node* bone, const core::mat44f& offset) { bones.push_back({bone, offset, bone->name}); }

void SkinnedMesh::compile(GraphicsManager* graphics) {
    // CompileContext::graphics goes to initBonesBuffer, whose CBuffer does
    // not use it (CBuffer(slot, size) takes none).
    (void)graphics;
    if (ib != nullptr || vb != nullptr) std::printf("WARNING: Skinned Mesh %s is already compiled\n", name.c_str());
    if (vertices.empty()) {
        std::printf("WARNING ZERO VERTICES IN SKINNED MESH %s\n", name.c_str());
        std::fflush(nullptr);
    }
    if (indices.empty()) return;
    if (!material) std::printf("WARNING: SKINNED MESH %s has NULL material\n", name.c_str());
    if (vertices.size() > 0xfffa) std::printf("WARNING,SKINNED MESH %s HAS %zu vertices\n", name.c_str(), vertices.size());
    if (vb != nullptr) kgl::kglDestroyVertexBuffer(vb);
    if (ib != nullptr) kgl::kglDestroyIndexBuffer(ib);
    vb = kgl::kglCreateVertexBuffer(static_cast<unsigned>(vertices.size() * sizeof(Vertex)), sizeof(Vertex), vertices.data());
    ib = kgl::kglCreateIndexBuffer(static_cast<unsigned>(indices.size() * 2), indices.data());
    updateBoundingSphere();
    initBonesBuffer();
    compiledIndicesCount = static_cast<unsigned>(indices.size());
    compiledVerticesCount = static_cast<unsigned>(vertices.size());
}

// CBuffer(13, bones · 0x40) and a zeroed staging array of one matrix per
// bone.
void SkinnedMesh::initBonesBuffer() {
    bonesBuffer = std::make_unique<CBuffer>(13, static_cast<int>(bones.size()) * 0x40);
    core::mat44f zero;
    zero.M11 = zero.M22 = zero.M33 = zero.M44 = 0.0f;
    bonesStagingBuffer.assign(bones.size(), zero);
}

// Each bone: staging[i] = offsetMatrix · bone's matrixWS (XMMatrixMultiply
// inlined, 0x14022b850: core::mulXM); then CBuffer::map(staging, n · 0x40)
// and commit.
void SkinnedMesh::updateBonesBuffer() {
    for (std::size_t i = 0; i < bones.size(); ++i)
        bonesStagingBuffer[i] = core::mulXM(bones[i].offsetMatrix, bones[i].bone->matrixWS);
    bonesBuffer->map(bonesStagingBuffer.data(), static_cast<int>(bones.size()) * 0x40);
    bonesBuffer->commit();
}

// More than 2 indices compiled; the mesh filter; the material; the
// buffers; commitShaderChanges; the bones; drawPrimitive; then
// Node::render (the world matrix and the children).
void SkinnedMesh::render(const RenderContext& ctx) {
    if (compiledIndicesCount <= 2) return;
    if (ctx.meshFilter != nullptr && !ctx.meshFilter->isVisible(*this, ctx.graphics->getWorldMatrix())) return;
    if (material && ctx.materialFilter != nullptr) ctx.materialFilter->apply(*material, ctx);
    kgl::kglSetVertexBuffer(vb);
    kgl::kglSetIndexBuffer(ib);
    ctx.graphics->commitShaderChanges();
    updateBonesBuffer();
    kgl::kglDrawIndexed(compiledIndicesCount, 0, 0);
    Node::render(ctx);
}

// As Mesh::updateBoundingSphere but always run and from zero: the centroid
// (sum · (1/count), 0x14022d06b), the radius the largest (dy² + dx²) + dz²
// root (0x14022d113..0x14022d13d).
void SkinnedMesh::updateBoundingSphere() {
    core::vec3f c;
    for (const Vertex& v : vertices) {
        c.x = c.x + v.pos[0];
        c.y = c.y + v.pos[1];
        c.z = c.z + v.pos[2];
    }
    const float inv = 1.0f / static_cast<float>(vertices.size());
    c.x = inv * c.x;
    c.y = inv * c.y;
    c.z = inv * c.z;
    float r = 0.0f;
    for (const Vertex& v : vertices) {
        const float dx = v.pos[0] - c.x, dy = v.pos[1] - c.y, dz = v.pos[2] - c.z;
        const float s = dy * dy + dx * dx + dz * dz;
        const float d = s == 0.0f ? 0.0f : std::sqrt(s);
        if (d > r) r = d;
    }
    boundingSphere.center = c;
    boundingSphere.radius = r;
}

Mesh::~Mesh() {
    if (vb != nullptr) kgl::kglDestroyVertexBuffer(vb);
    if (ib != nullptr) kgl::kglDestroyIndexBuffer(ib);
}

void Mesh::render(const RenderContext& ctx) {
    if (ib == nullptr || vb == nullptr || !isRenderable) return;
    if (ctx.meshFilter != nullptr && !ctx.meshFilter->isVisible(*this, ctx.graphics->getWorldMatrix())) return;
    if (material && ctx.materialFilter != nullptr) ctx.materialFilter->apply(*material, ctx);
    kgl::kglSetVertexBuffer(vb); // GraphicsManager::setVB (0x140204cf0)
    kgl::kglSetIndexBuffer(ib);  // GraphicsManager::setIB (0x140204650)
    ctx.graphics->commitShaderChanges();
    // GraphicsManager::drawPrimitive(count, 0, 0, vertices) (0x1402027f0):
    // kglDrawIndexed(count, 0, 0) and the stats.
    kgl::kglDrawIndexed(compiledIndicesCount, 0, 0);
}

void Mesh::compile() {
    if (ib != nullptr || vb != nullptr) {
        std::printf("WARNING: Mesh %s is already compiled, recompiling\n", name.c_str());
        boundingSphere.radius = 0.0f;
    }
    if (vertices.empty()) std::printf("WARNING: ZERO VERTICES IN MESH %s\n", name.c_str());
    if (!indices.empty() && isRenderable) {
        if (!material) std::printf("WARNING: MESH %s HAS NULL MATERIAL\n", name.c_str());
        if (vertices.size() > 0xfffa) std::printf("WARNING: MESH %s HAS %zu vertices\n", name.c_str(), vertices.size());
        if (vb != nullptr) kgl::kglDestroyVertexBuffer(vb);
        if (ib != nullptr) kgl::kglDestroyIndexBuffer(ib);
        vb = kgl::kglCreateVertexBuffer(static_cast<unsigned>(vertices.size() * sizeof(Vertex)), sizeof(Vertex), vertices.data());
        ib = kgl::kglCreateIndexBuffer(static_cast<unsigned>(indices.size() * 2), indices.data());
        // A radius of 0 — none stored (kn5 v ≤ 3), or zeroed by a
        // recompile (0x140225f51) — is recomputed (0x1402260b9).
        if (boundingSphere.radius == 0.0f) updateBoundingSphere();
    }
    compiledIndicesCount = static_cast<unsigned>(indices.size());
    compiledVerticesCount = static_cast<unsigned>(vertices.size());
}

// The centroid (the sum times 1/count), the radius the largest distance
// to it: (dy² + dx²) + dz², SQRTSS unless 0 (0x140226449..0x14022648e).
// The centroid's grouping is the decompilation's (not checked).
void Mesh::updateBoundingSphere() {
    core::vec3f c;
    for (const Vertex& v : vertices) {
        c.x = c.x + v.pos[0];
        c.y = c.y + v.pos[1];
        c.z = c.z + v.pos[2];
    }
    const float inv = 1.0f / static_cast<float>(vertices.size());
    c.x = inv * c.x;
    c.y = inv * c.y;
    c.z = inv * c.z;
    float r = 0.0f;
    for (const Vertex& v : vertices) {
        const float dx = v.pos[0] - c.x, dy = v.pos[1] - c.y, dz = v.pos[2] - c.z;
        const float s = dy * dy + dx * dx + dz * dz;
        const float d = s == 0.0f ? 0.0f : std::sqrt(s);
        if (d > r) r = d;
    }
    boundingSphere.center = c;
    boundingSphere.radius = r;
}

void traverseWorldMatrices(Node& n) {
    if (!n.isActive || (!n.needsMatrixWS && n.nodes.empty())) return;
    // XMMatrixMultiply(matrix, parent's matrixWS) (CALL 0x140056cf0 at
    // 0x14021ac79): core::mulXM, its grouping read in the disassembly.
    n.matrixWS = n.parent == nullptr ? n.matrix : core::mulXM(n.matrix, n.parent->matrixWS);
    for (auto& c : n.nodes) traverseWorldMatrices(*c);
}

} // namespace oac::render
