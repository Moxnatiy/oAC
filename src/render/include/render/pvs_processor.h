#pragma once

// PvsProcessor (acs.pdb, 0x9f030; docs/functions/KunosSim.md
// "PvsProcessor"): a batch of up to 4096 meshes, culled (exclusion,
// distance and LOD, frustum) and drawn one by one (Classic, Shadows) or as
// sorted draw calls (Default).
//
// **Nothing in acs.exe 1.16.4 feeds it.** `submitMesh` is in acs.pdb's
// type but has no symbol and no inlined copy: no instruction writes
// `meshPtrs`, `flags` or the other arrays (FindOperand over the whole
// binary: only the stages read them). `begin` sets `meshCount` 0, so `end`
// runs its stages over no mesh and the passes draw through Node::render /
// Mesh::render and CameraMeshFilter instead. Ported whole all the same
// (rule 3); `submit` stands for the absent submitMesh, its encoding of
// `flags` taken from what the stages test (bit 0x2 cast shadows, 0x4
// transparent, 0x8 visible, 0x10 no culling).

#include "render/scene.h"

#include <array>
#include <cstdint>
#include <vector>

namespace oac::render {

class CubeMap;

// PvsRenderMode (acs.pdb).
enum class PvsRenderMode { Classic = 0, Default = 1, Shadows = 2 };

class PvsProcessor {
public:
    static constexpr int kMaxMeshEntries = 4096; // MAX_MESH_ENTRIES

    // PvsProcessor() (0x140201ef0): everything zero.
    PvsProcessor();

    // begin(rc, mode, shadowMaps, cubeMap) (0x14022a8c0): kept;
    // meshCount = 0. `camera`: what the stages read of rc->camera
    // (matrix's translation, fov, frustum).
    void begin(const RenderContext* rc, const CameraLod* camera, const CameraMeshFilter* meshFilter, PvsRenderMode mode,
               const std::vector<kgl::KGLRenderTarget*>* shadowMaps, const CubeMap* cubeMap);
    // submitMesh: absent from the binary (see above).
    void submit(Mesh* mesh);
    // end (0x14022b120): doExclusion, doDistanceAndLod, doFrustumCulling;
    // Default → prepareDrawCallsDefault, doRenderCalls; Classic and
    // Shadows → doRenderClassic.
    void end();

    // DrawCall (acs.pdb, 0x78).
    struct DrawCall {
        Shader* shader = nullptr;       // 0x0
        Material* material = nullptr;   // 0x8
        BlendMode blendMode = eOpaque;  // 0x10
        CullMode cullMode = eCullFront; // 0x14
        DepthMode depthMode = eDepthNormal; // 0x18
        kgl::KGLVertexBuffer* vb = nullptr; // 0x20
        kgl::KGLIndexBuffer* ib = nullptr;  // 0x28
        int indexCount = 0;             // 0x30
        bool hasMatrix = false;         // 0x34
        core::mat44f worldMatrix;       // 0x38: the parent's matrixWS, transposed
    };
    // compareDrawCalls (0x14022a8e0): by shader, material (pointers), blend,
    // cull, depth mode, vb, ib (pointers); then one without a matrix first.
    static bool compareDrawCalls(const DrawCall& a, const DrawCall& b);

    int meshCount() const { return meshCount_; }
    int drawCallCount() const { return drawCallCount_; }

private:
    // doExclusion (0x14022aae0): inPvs = layer ≤ maxLayer, Shadowgen only
    // for casters, transparent only in Transparent and Shadowgen, opaque not
    // in Transparent, visible unless Shadowgen.
    void doExclusion();
    // doDistanceAndLod (0x14022a970): for those in, without no-culling, with
    // lodIN or lodOUT: the camera's distance² to the stored centre times
    // f² (f = fov·0.0125 (0x3c4ccccd), above 1 or a NaN → 1, below 0 → 0 —
    // no lodMultiplier here); out when below lodIN² or above max(lodOUT,
    // radius)².
    void doDistanceAndLod();
    // doFrustumCulling (0x14022abc0): for those in, without no-culling,
    // inPvs = camera frustum ∩ the stored sphere.
    void doFrustumCulling();
    // doRenderClassic (0x14022afe0): each mesh in: its material through the
    // material filter; with a parent, world = parent's matrixWS; VB, IB,
    // commitShaderChanges, drawPrimitive.
    void doRenderClassic();
    // prepareDrawCallsDefault (0x14022b1c0): a DrawCall per mesh in — the
    // material's shader, blend mode, cull mode (the material's; but 1 —
    // eCullBack, not FrontNoMS as GraphicsManager::setCullMode does — when
    // the state's overrideNoMS is set and the material's is 0), depth mode,
    // buffers,
    // count, the parent's matrixWS transposed.
    void prepareDrawCallsDefault();
    // doRenderCalls (0x14022ac80): sort (compareDrawCalls); cbCamera,
    // cbLighting, cbShadowMap touched and committed; shadow maps at slots
    // 6..; the cube map at 10 (kglSetTextureCubeMap(cubeMap->kid, 10)); then
    // each call, setting only what changed from the previous one: shader,
    // the material's textures (not over the shadow maps' and the cube map's
    // slots) and CBuffers, blend, cull, depth, vb, ib; a matrix into
    // cbPerObject; kglDrawIndexed.
    void doRenderCalls();

    const RenderContext* rc_ = nullptr;                            // 0x0
    const CameraLod* camera_ = nullptr;                            // rc->camera
    const CameraMeshFilter* meshFilter_ = nullptr;                 // rc->meshFilter
    PvsRenderMode renderMode_ = PvsRenderMode::Classic;            // 0x8
    const std::vector<kgl::KGLRenderTarget*>* shadowMaps_ = nullptr; // 0x10
    const CubeMap* cubeMap_ = nullptr;                             // 0x18
    int meshCount_ = 0;                                            // 0x20
    std::vector<Mesh*> meshPtrs_;                                  // 0x28
    std::vector<std::uint16_t> flags_;                             // 0x8028
    std::vector<int> layers_;                                      // 0xa028
    std::vector<core::sphere> bounds_;                             // 0xe028
    std::vector<float> lodIns_;                                    // 0x1e028
    std::vector<float> lodOuts_;                                   // 0x22028
    std::vector<bool> inPvs_;                                      // 0x26028
    std::vector<DrawCall> drawCalls_;                              // 0x27028
    int drawCallCount_ = 0;                                        // 0x9f028
};

} // namespace oac::render
