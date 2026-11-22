#pragma once

// CameraShadowMapped's shadow-map part (acs.pdb 0x2a0; docs/functions/
// KunosSim.md "The shadow maps"), the MaterialFilterSM it draws with, and
// GraphicsManager's three shadow-map setters.

#include "render/camera_pass.h"
#include "render/scene.h"

#include <array>

namespace oac::render {

// ShadowMapSettings (acs.pdb, 0xc).
struct ShadowMapSettings {
    float nearSplit = 0.0f; // 0x0
    float farSplit = 0.0f;  // 0x4
    float height = 0.0f;    // 0x8: [LIGHT] LIGHT_HEIGHT; createShadowMapMatrix does not use it
};

// A RenderTarget (acs.pdb, 0x28) as the shadow maps make it: no colour,
// a depth buffer (kidDepth +0x20), width +0xc, height +0x10.
struct ShadowRenderTarget {
    kgl::KGLRenderTarget* kidDepth = nullptr;
    int width = 0, height = 0;
};

// MaterialFilterSM (acs.pdb, 0x30): ksShadowGen (smNormal), ksShadowGenAT
// (smAlphaTested), ksShadowGenSKIN (smSkinned) from the shader manager
// (0x140229840; useNullPS set true on two — no code reads it). apply
// (0x140229a00): the material's shader's ilType 1 → smSkinned; blend
// opaque → smNormal; else the first resource at slot 0 bound and
// smAlphaTested; setShader; blend opaque; for an alpha material its CBuffer
// at slot 4 committed; cull none when doubleFaceShadow, else back.
class MaterialFilterSM : public MaterialFilter {
public:
    explicit MaterialFilterSM(GraphicsManager* graphics);
    void apply(Material& m, const RenderContext& ctx) override;

private:
    GraphicsManager* graphics_;          // 0x10
    Shader* smAlphaTested_ = nullptr;    // 0x18
    Shader* smNormal_ = nullptr;         // 0x20
    Shader* smSkinned_ = nullptr;        // 0x28
};

class ShadowMaps {
public:
    // CameraShadowMapped's ctor (0x14020bdd0), the shadow part: bias 0.003;
    // three depth targets of `size` (videoSettings.shadowMapSize); the
    // settings {0, 1.8}, {1.8, 20}, {20, 180}, {180, 500}; setShadowMapBias(
    // bias·1.8·0.001, bias·19.2·0.001, bias·160·0.001); [LIGHT]
    // LIGHT_HEIGHT of system/cfg/lighting.ini into every height.
    ShadowMaps(GraphicsManager& graphics, int size);
    ~ShadowMaps();
    ShadowMaps(const ShadowMaps&) = delete;
    ShadowMaps& operator=(const ShadowMaps&) = delete;

    // setShadowMapsSplits(s0..s3) (0x14020d5f0).
    void setShadowMapsSplits(float s0, float s1, float s2, float s3);

    // shadowMapPass(root, dt) (0x14020d6a0): depth normal, blend opaque; a
    // MaterialFilterSM and a CameraMeshFilter(Shadowgen, (int)maxLayer);
    // for each split: beginShadowMapPass(i, camera.matrix), the PVS in
    // Shadows mode around root->render, targets null, setShadowMapTexture(i,
    // rt[i]), setShadowMapMatrix(i, shadowMatrices[i]). `cameraMatrix`,
    // `nearPlane`, `fov`: the camera's (+0xc, +0x70, +0x8); the camera's
    // frustum (+0xa0) takes each split's matrix (renderPass's renderCamera
    // sets it back).
    void shadowMapPass(PassCamera& camera, const core::mat44f& cameraMatrix, float nearPlane, Node& root);

    // createShadowMapMatrix (0x14020c790).
    void createShadowMapMatrix(const core::mat44f& m, float nearZ, float farZ, const core::vec3f& lightDir,
                               float height, float fov, core::mat44f& view, core::mat44f& proj);

    const std::vector<ShadowRenderTarget>& targets() const { return shadowRT_; }

private:
    // beginShadowMapPass(i, ctx, m) (0x14020c4f0).
    void beginShadowMapPass(int i, PassCamera& camera, const core::mat44f& m, float nearPlane);

    GraphicsManager& graphics_;
    std::array<ShadowMapSettings, 4> shadowMapSettings_{}; // 0x210
    float shadowBias_ = 0.003f;                           // 0x228 (0x3b449ba6)
    std::vector<ShadowRenderTarget> shadowRT_;            // 0x230
    std::array<core::mat44f, 3> shadowMatrices_{};        // 0x248
    core::mat44f stableShadowMatrix_;                     // 0x260
};

} // namespace oac::render
