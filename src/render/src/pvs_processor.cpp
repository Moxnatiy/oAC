#include "render/pvs_processor.h"

#include "render/cube_map.h"

#include <algorithm>

namespace oac::render {

namespace {

constexpr std::uint16_t kCastShadows = 0x2, kTransparent = 0x4, kVisible = 0x8, kNoCull = 0x10;

core::mat44f transposed(const core::mat44f& m) {
    core::mat44f t;
    const float* s = &m.M11;
    float* d = &t.M11;
    for (int r = 0; r < 4; ++r)
        for (int c = 0; c < 4; ++c) d[c * 4 + r] = s[r * 4 + c];
    return t;
}

} // namespace

PvsProcessor::PvsProcessor()
    : meshPtrs_(kMaxMeshEntries, nullptr), flags_(kMaxMeshEntries, 0), layers_(kMaxMeshEntries, 0),
      bounds_(kMaxMeshEntries), lodIns_(kMaxMeshEntries, 0.0f), lodOuts_(kMaxMeshEntries, 0.0f),
      inPvs_(kMaxMeshEntries, false), drawCalls_(kMaxMeshEntries) {
    for (DrawCall& d : drawCalls_) d.worldMatrix.M11 = d.worldMatrix.M22 = d.worldMatrix.M33 = d.worldMatrix.M44 = 0.0f;
}

void PvsProcessor::begin(const RenderContext* rc, const CameraLod* camera, const CameraMeshFilter* meshFilter,
                         PvsRenderMode mode, const std::vector<kgl::KGLRenderTarget*>* shadowMaps,
                         const CubeMap* cubeMap) {
    rc_ = rc;
    camera_ = camera;
    meshFilter_ = meshFilter;
    renderMode_ = mode;
    shadowMaps_ = shadowMaps;
    meshCount_ = 0;
    cubeMap_ = cubeMap;
}

void PvsProcessor::submit(Mesh* m) {
    if (meshCount_ >= kMaxMeshEntries) return;
    const std::size_t i = static_cast<std::size_t>(meshCount_++);
    meshPtrs_[i] = m;
    flags_[i] = static_cast<std::uint16_t>((m->castShadows ? kCastShadows : 0) | (m->isTransparent ? kTransparent : 0) |
                                           (m->isVisible ? kVisible : 0) | (m->noCull ? kNoCull : 0));
    layers_[i] = m->layer;
    bounds_[i] = m->boundingSphere;
    lodIns_[i] = m->lodIN;
    lodOuts_[i] = m->lodOUT;
}

void PvsProcessor::end() {
    doExclusion();
    doDistanceAndLod();
    doFrustumCulling();
    switch (renderMode_) {
    case PvsRenderMode::Default:
        prepareDrawCallsDefault();
        doRenderCalls();
        return;
    case PvsRenderMode::Classic:
    case PvsRenderMode::Shadows: doRenderClassic(); return;
    }
}

void PvsProcessor::doExclusion() {
    for (int k = 0; k < meshCount_; ++k) {
        const std::size_t i = static_cast<std::size_t>(k);
        inPvs_[i] = false;
        if (meshFilter_ == nullptr || layers_[i] > meshFilter_->maxLayer()) continue;
        const RenderPassID pass = meshFilter_->passID();
        if (pass == Shadowgen && (flags_[i] & kCastShadows) == 0) continue;
        const bool transparent = (flags_[i] & kTransparent) != 0;
        if (transparent && static_cast<unsigned>(pass) - 1u >= 2u) continue;
        if (!transparent && pass == Transparent) continue;
        if (pass != Shadowgen && (flags_[i] & kVisible) == 0) continue;
        inPvs_[i] = true;
    }
}

// From the decompilation (unreachable in 1.16.4, not checked against the
// disassembly).
void PvsProcessor::doDistanceAndLod() {
    if (camera_ == nullptr) return;
    const float k = camera_->fov * 0.0125000002f; // 0x3c4ccccd
    float f = 1.0f;
    if (k <= 1.0f) f = k < 0.0f ? 0.0f : k;
    for (int n = 0; n < meshCount_; ++n) {
        const std::size_t i = static_cast<std::size_t>(n);
        if (!inPvs_[i] || (flags_[i] & kNoCull) != 0) continue;
        const float in = lodIns_[i], out0 = lodOuts_[i];
        if (in == 0.0f && out0 == 0.0f) continue;
        const float dy = camera_->position.y - bounds_[i].center.y;
        const float dx = camera_->position.x - bounds_[i].center.x;
        const float dz = camera_->position.z - bounds_[i].center.z;
        const float d = (dy * dy + dx * dx + dz * dz) * f * f;
        float out = out0;
        if (out0 <= bounds_[i].radius) out = bounds_[i].radius;
        if (d < in * in || out * out < d) inPvs_[i] = false;
    }
}

void PvsProcessor::doFrustumCulling() {
    for (int n = 0; n < meshCount_; ++n) {
        const std::size_t i = static_cast<std::size_t>(n);
        if (!inPvs_[i] || (flags_[i] & kNoCull) != 0) continue;
        inPvs_[i] = camera_ == nullptr || camera_->frustum == nullptr || camera_->frustum->intersect(bounds_[i]);
    }
}

void PvsProcessor::doRenderClassic() {
    for (int n = 0; n < meshCount_; ++n) {
        const std::size_t i = static_cast<std::size_t>(n);
        if (!inPvs_[i]) continue;
        Mesh* m = meshPtrs_[i];
        if (m->material && rc_->materialFilter != nullptr) rc_->materialFilter->apply(*m->material, *rc_);
        if (m->parent != nullptr) rc_->graphics->setWorldMatrix(m->parent->matrixWS);
        kgl::kglSetVertexBuffer(m->vb);
        kgl::kglSetIndexBuffer(m->ib);
        rc_->graphics->commitShaderChanges();
        kgl::kglDrawIndexed(m->compiledIndicesCount, 0, 0);
    }
}

void PvsProcessor::prepareDrawCallsDefault() {
    drawCallCount_ = 0;
    for (int n = 0; n < meshCount_; ++n) {
        const std::size_t i = static_cast<std::size_t>(n);
        if (!inPvs_[i]) continue;
        const Mesh* m = meshPtrs_[i];
        DrawCall& d = drawCalls_[static_cast<std::size_t>(drawCallCount_++)];
        d.shader = m->material->shader;
        d.material = m->material.get();
        d.blendMode = m->material->blendMode;
        d.cullMode = !rc_->graphics->state.overrideNoMS || m->material->cullMode != eCullFront ? m->material->cullMode
                                                                                                : eCullBack;
        d.depthMode = m->material->depthMode;
        d.vb = m->vb;
        d.ib = m->ib;
        d.indexCount = static_cast<int>(m->compiledIndicesCount);
        d.hasMatrix = m->parent != nullptr;
        if (d.hasMatrix) d.worldMatrix = transposed(m->parent->matrixWS);
    }
}

bool PvsProcessor::compareDrawCalls(const DrawCall& a, const DrawCall& b) {
    if (a.shader != b.shader) return a.shader < b.shader;
    if (a.material != b.material) return a.material < b.material;
    if (a.blendMode != b.blendMode) return a.blendMode < b.blendMode;
    if (a.cullMode != b.cullMode) return a.cullMode < b.cullMode;
    if (a.depthMode != b.depthMode) return a.depthMode < b.depthMode;
    if (a.vb != b.vb) return a.vb < b.vb;
    if (a.ib != b.ib) return a.ib < b.ib;
    return !a.hasMatrix && b.hasMatrix;
}

void PvsProcessor::doRenderCalls() {
    // std::sort (MSVC's introsort: equal elements' order is the library's).
    std::sort(drawCalls_.begin(), drawCalls_.begin() + drawCallCount_, compareDrawCalls);
    GraphicsManager& g = *rc_->graphics;
    for (CBuffer* cb : {&g.sysBuffers.cbCamera, &g.sysBuffers.cbLighting, &g.sysBuffers.cbShadowMap}) {
        cb->touch();
        cb->commit();
    }
    const std::size_t nShadow = shadowMaps_ != nullptr ? shadowMaps_->size() : 0;
    for (std::size_t s = 0; s < nShadow; ++s) kgl::kglSetTextureRT(static_cast<unsigned>(s + 6), (*shadowMaps_)[s]);
    // The cube map at slot 10 (0x14022ac80: kglSetTextureCubeMap(cubeMap->kid, 10)).
    if (cubeMap_ != nullptr) cubeMap_->apply(10);
    const DrawCall* prev = nullptr;
    for (int n = 0; n < drawCallCount_; ++n) {
        const DrawCall& d = drawCalls_[static_cast<std::size_t>(n)];
        if (prev == nullptr || d.shader != prev->shader) kgl::kglSetShader(d.shader->kid);
        if (prev == nullptr || d.material != prev->material) {
            for (const MaterialResource& r : d.material->resources) {
                const bool overShadow = shadowMaps_ != nullptr && r.slot >= 6 &&
                                        static_cast<std::size_t>(r.slot) < nShadow + 6;
                const bool overCube = cubeMap_ != nullptr && r.slot == 10;
                if (!overShadow && !overCube) kgl::kglSetTexture(static_cast<unsigned>(r.slot), r.texture);
            }
            for (auto& cb : d.material->cBuffers) cb->commit();
        }
        if (prev == nullptr || d.blendMode != prev->blendMode) kgl::kglSetBlendState(static_cast<unsigned>(d.blendMode));
        if (prev == nullptr || d.cullMode != prev->cullMode) kgl::kglSetCullState(static_cast<unsigned>(d.cullMode));
        if (prev == nullptr || d.depthMode != prev->depthMode) kgl::kglSetDepthState(static_cast<unsigned>(d.depthMode));
        if (prev == nullptr || d.vb != prev->vb) kgl::kglSetVertexBuffer(d.vb);
        if (prev == nullptr || d.ib != prev->ib) kgl::kglSetIndexBuffer(d.ib);
        if (d.hasMatrix) {
            g.sysBuffers.cbPerObject.set(&d.worldMatrix, 0, 0x40);
            g.sysBuffers.cbPerObject.commit();
        }
        kgl::kglDrawIndexed(static_cast<unsigned>(d.indexCount), 0, 0);
        prev = &d;
    }
}

} // namespace oac::render
