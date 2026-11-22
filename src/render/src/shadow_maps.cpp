#include "render/shadow_maps.h"

#include "config/ini.h"
#include "core/crt.h"
#include "core/transform.h"
#include "render/pvs_processor.h"
#include "render/resource_store.h"

#include <cmath>

namespace oac::render {

namespace {

constexpr float k001 = 0.00100000005f; // 0x3a83126f (0x1404abae0)

// UCOMISS + JZ: equal, or a NaN.
bool ucomZero(float v) { return !(v < 0.0f) && !(v > 0.0f); }

} // namespace

// ---- MaterialFilterSM ------------------------------------------------------

MaterialFilterSM::MaterialFilterSM(GraphicsManager* g) : graphics_(g) {
    smNormal_ = g->getShader("ksShadowGen");
    if (smNormal_ != nullptr) smNormal_->useNullPS = true;
    smAlphaTested_ = g->getShader("ksShadowGenAT");
    smSkinned_ = g->getShader("ksShadowGenSKIN");
    if (smSkinned_ != nullptr) smSkinned_->useNullPS = true;
}

void MaterialFilterSM::apply(Material& m, const RenderContext&) {
    Shader* s;
    if (m.shader != nullptr && m.shader->ilType == 1) {
        s = smSkinned_;
    } else if (m.blendMode == eOpaque) {
        s = smNormal_;
    } else {
        for (const MaterialResource& r : m.resources) {
            if (r.slot == 0) {
                graphics_->setTexture(r.slot, r.texture);
                break;
            }
        }
        s = smAlphaTested_;
    }
    graphics_->setShader(s);
    graphics_->setBlendMode(eOpaque);
    if (m.blendMode != eOpaque) {
        for (auto& cb : m.cBuffers) {
            if (cb->slot == 4) cb->commit();
        }
    }
    graphics_->setCullMode(m.doubleFaceShadow ? eCullNone : eCullBack);
}

// ---- ShadowMaps ------------------------------------------------------------

ShadowMaps::ShadowMaps(GraphicsManager& g, int size) : graphics_(g) {
    // The settings (0x14020bf04..): {0, 1.8 0x3fe66666}, {1.8, 20
    // 0x41a00000}, {20, 180 0x43340000}, {180, 500 0x43fa0000}.
    shadowMapSettings_[0] = {0.0f, 1.79999995f, 0.0f};
    shadowMapSettings_[1] = {1.79999995f, 20.0f, 0.0f};
    shadowMapSettings_[2] = {20.0f, 180.0f, 0.0f};
    shadowMapSettings_[3] = {180.0f, 500.0f, 0.0f};
    for (int i = 0; i < 3; ++i) {
        // RenderTarget(graphics, eR32F, size, size, false, true, 1): no
        // colour, kglCreateRenderTargetDepth(size, size, 1, 1).
        ShadowRenderTarget rt;
        rt.kidDepth = kgl::kglCreateRenderTargetDepth(size, size, 1, 1);
        rt.width = rt.height = size;
        shadowRT_.push_back(rt);
    }
    // (bias·k)·0.001 with k 1.8 (0x1404eb428), 19.2 (0x4191999a,
    // 0x1404eb42c), 160 (0x1404ce064).
    g.setShadowMapBias(shadowBias_ * 1.79999995f * k001, shadowBias_ * 19.2000008f * k001,
                       shadowBias_ * 160.0f * k001);
    // system/cfg/lighting.ini [LIGHT] LIGHT_HEIGHT → every height.
    if (const auto ini = config::Ini::load((g.resourceStore->root() / "system" / "cfg" / "lighting.ini").string())) {
        if (ini->hasSection("LIGHT")) {
            for (ShadowMapSettings& s : shadowMapSettings_) s.height = ini->getFloat("LIGHT", "LIGHT_HEIGHT").value_or(0.0f);
        }
    }
}

ShadowMaps::~ShadowMaps() {
    for (ShadowRenderTarget& rt : shadowRT_) kgl::kglDestroyRenderTarget(rt.kidDepth);
}

void ShadowMaps::setShadowMapsSplits(float s0, float s1, float s2, float s3) {
    shadowMapSettings_[0].nearSplit = 0.0f;
    shadowMapSettings_[0].farSplit = s0;
    shadowMapSettings_[1].nearSplit = s0;
    shadowMapSettings_[1].farSplit = s1;
    shadowMapSettings_[2].nearSplit = s1;
    shadowMapSettings_[2].farSplit = s2;
    shadowMapSettings_[3].nearSplit = s2;
    shadowMapSettings_[3].farSplit = s3;
    graphics_.setShadowMapBias(shadowBias_ * s0 * k001, (s1 - s0) * shadowBias_ * k001, (s2 - s1) * shadowBias_ * k001);
}

void ShadowMaps::createShadowMapMatrix(const core::mat44f& m, float nearZ, float farZ, const core::vec3f& d,
                                       float /*height: not read*/, float fov, core::mat44f& view, core::mat44f& proj) {
    stableShadowMatrix_ = m;
    const core::vec3f pos{m.M41, m.M42, m.M43};
    // The camera's perspective for this split: aspect = (float)width /
    // (float)height of the video; t = tanf(fov·k·0.5) (k 0x3c8ef998, 0.5 at
    // 0x1414196ec); f = 1/t; M11 = f/aspect, M22 = f; d = 1/(near − far),
    // M33 = d·far, M34 = −1, M43 = (near·far)·d (0x14020c872..0x14020c940).
    const float aspect = static_cast<float>(graphics_.videoSettings.width) / static_cast<float>(graphics_.videoSettings.height);
    const float t = crt::tanf(fov * 0.0174529999f * 0.5f);
    const float f = 1.0f / t;
    core::mat44f p;
    p.M11 = f / aspect;
    p.M22 = f;
    const float dz = 1.0f / (nearZ - farZ);
    p.M33 = dz * farZ;
    p.M34 = -1.0f;
    p.M43 = nearZ * farZ * dz;
    p.M44 = 0.0f;
    // Its look-at: eye = the position, target = −row3 + position, up = row2.
    const core::vec3f target{-m.M31 + pos.x, -m.M32 + pos.y, -m.M33 + pos.z};
    const core::mat44f camView = core::createLookAt(pos, target, {m.M21, m.M22, m.M23});
    const BoundingFrustum frustum(core::mulXM(camView, p));
    const std::array<core::vec3f, 8> corners = frustum.getCorners();
    // The light's up: row3 minus its projection on the light direction,
    // (1, 0, 0) when that has zero length (0x14020ca6e..0x14020cbb8).
    const float dot = m.M31 * d.x + m.M32 * d.y + m.M33 * d.z;
    core::vec3f up{m.M31 - dot * d.x, m.M32 - dot * d.y, m.M33 - dot * d.z};
    if (ucomZero(up.y * up.y + up.x * up.x + up.z * up.z)) up = {1.0f, 0.0f, 0.0f};
    const float len = std::sqrt(up.y * up.y + up.x * up.x + up.z * up.z);
    if (!ucomZero(len)) {
        const float inv = 1.0f / len;
        up = {up.x * inv, up.y * inv, up.z * inv};
    }
    view = core::createLookAt(pos, {pos.x + d.x, pos.y + d.y, pos.z + d.z}, up);
    // The corners in light space; x and y bounds (z's are kept and unused):
    // min starts at 9999999 (0x4b18967f) / 999999 (0x497423f0), max at their
    // negatives; COMISS/JNC for the minimum, JBE for the maximum.
    float minX = 9999999.0f, minY = 999999.0f, maxX = -9999999.0f, maxY = -999999.0f;
    for (const core::vec3f& c : corners) {
        const float x = c.x * view.M11 + c.y * view.M21 + c.z * view.M31 + view.M41;
        const float y = c.x * view.M12 + c.y * view.M22 + c.z * view.M32 + view.M42;
        if (!(x >= minX)) minX = x;
        if (!(y >= minY)) minY = y;
        if (x > maxX) maxX = x;
        if (y > maxY) maxY = y;
    }
    // The orthographic projection (0x14020cd58..0x14020ce01): 2 (0x1404a6864)
    // / extent; M33 −0.001 (0xba83126f); M41, M42 (max + min)/(min − max);
    // M43 0.5, M44 1; the rest 0.
    proj = core::mat44f{};
    proj.M11 = 2.0f / (maxX - minX);
    proj.M22 = 2.0f / (maxY - minY);
    proj.M33 = -0.00100000005f;
    proj.M41 = (maxX + minX) / (minX - maxX);
    proj.M42 = (maxY + minY) / (minY - maxY);
    proj.M43 = 0.5f;
    proj.M44 = 1.0f;
}

void ShadowMaps::beginShadowMapPass(int i, PassCamera& camera, const core::mat44f& m, float nearPlane) {
    GraphicsManager& g = graphics_;
    g.setCullMode(eCullBack);
    g.setDepthMode(eDepthNormal);
    // The light direction normalised: (x² + y²) + z², unless 0.
    core::vec3f d = g.lightingSettings.lightDirection;
    const float len = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
    if (len != 0.0f) {
        const float inv = 1.0f / len;
        d = {d.x * inv, d.y * inv, d.z * inv};
    }
    const ShadowMapSettings& s = shadowMapSettings_[static_cast<std::size_t>(i)];
    core::mat44f view, proj;
    createShadowMapMatrix(m, nearPlane + s.nearSplit, nearPlane + s.farSplit, d, s.height, camera.lod.fov, view, proj);
    g.setProjectionMatrix(proj);
    g.setViewMatrix(view);
    shadowMatrices_[static_cast<std::size_t>(i)] = core::mulXM(view, proj);
    camera.frustum.setMatrix(shadowMatrices_[static_cast<std::size_t>(i)]);
    g.setShadowMapTexture(i, nullptr);
    const ShadowRenderTarget& rt = shadowRT_[static_cast<std::size_t>(i)];
    kgl::kglSetRenderTargets(nullptr, rt.kidDepth);
    g.setViewport(0, 0, rt.width, rt.height);
    kgl::kglRenderTargetClear(rt.kidDepth, nullptr, 1.0f);
}

void ShadowMaps::shadowMapPass(PassCamera& camera, const core::mat44f& cameraMatrix, float nearPlane, Node& root) {
    GraphicsManager& g = graphics_;
    g.setDepthMode(eDepthNormal);
    g.setBlendMode(eOpaque);
    MaterialFilterSM materials(&g);
    camera.lod.frustum = &camera.frustum;
    CameraMeshFilter filter(&camera.lod, Shadowgen, static_cast<int>(camera.maxLayer));
    const RenderContext ctx{&g, &materials, &filter};
    for (int i = 0; i < 3; ++i) {
        beginShadowMapPass(i, camera, cameraMatrix, nearPlane);
        g.pvsProcessor->begin(&ctx, &camera.lod, &filter, PvsRenderMode::Shadows, nullptr, nullptr);
        root.render(ctx);
        g.pvsProcessor->end();
        kgl::kglSetRenderTargets(nullptr, nullptr);
        g.setShadowMapTexture(i, shadowRT_[static_cast<std::size_t>(i)].kidDepth);
        g.setShadowMapMatrix(i, shadowMatrices_[static_cast<std::size_t>(i)]);
    }
}

} // namespace oac::render
