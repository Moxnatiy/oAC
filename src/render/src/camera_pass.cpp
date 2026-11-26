#include "render/camera_pass.h"

namespace oac::render {

void clearBuffers(GraphicsManager& g, const PassCamera& c) {
    switch (c.clearMode) {
    case CameraClearMode::Color: g.clearRenderTarget(c.clearColor); return;
    case CameraClearMode::ColorAndDepth: g.clearRenderTarget(c.clearColor); [[fallthrough]];
    case CameraClearMode::Depth: g.clearRenderTargetDepth(c.clearDepth); return;
    case CameraClearMode::DontClear: return;
    }
}

namespace {

// The sky step of renderPass and Camera::render: world identity (rows at
// 0x1404ae810..0x1404af0a0), depth off, pvs begin(Classic, no shadow maps,
// no cube map), SkyBox::render, pvs end, depth normal.
void renderSky(GraphicsManager& g, PassCamera& c, const RenderContext& ctx, CameraMeshFilter& filter) {
    PvsProcessor& pvs = *g.pvsProcessor;
    g.setWorldMatrix(core::mat44f{});
    g.setDepthMode(eDepthOff);
    pvs.begin(&ctx, &c.lod, &filter, PvsRenderMode::Classic, nullptr, nullptr);
    c.skyBox(ctx);
    pvs.end();
    g.setDepthMode(eDepthNormal);
}

} // namespace

void renderPass(GraphicsManager& g, PassCamera& c, Node& root, const std::vector<kgl::KGLRenderTarget*>* shadowRT) {
    g.setDepthMode(eDepthNormal);
    c.lod.frustum = &c.frustum;
    const int layer = static_cast<int>(c.maxLayer); // CVTTSS2SI at 0x14020cf9d
    CameraMeshFilter opaque(&c.lod, Opaque, layer);
    MaterialFilter materials;
    const RenderContext ctx{&g, &materials, &opaque, &c};
    g.setCullMode(eCullFront);
    const ViewCameraParams vc{c.lod.position, c.nearPlane, c.farPlane, c.lod.fov};
    renderCamera(g, c.proj, c.view, c.isMirror, c.frustum, &vc);
    clearBuffers(g, c);
    PvsProcessor& pvs = *g.pvsProcessor;
    if (c.skyBox) renderSky(g, c, ctx, opaque);
    pvs.begin(&ctx, &c.lod, &opaque, PvsRenderMode::Classic, shadowRT, g.currentCubeMap);
    root.render(ctx);
    pvs.end();
    CameraMeshFilter transparent(&c.lod, Transparent, layer);
    const RenderContext tctx{&g, &materials, &transparent, &c};
    g.setDepthMode(eDepthNoWrite);
    pvs.begin(&tctx, &c.lod, &transparent, PvsRenderMode::Classic, nullptr, nullptr);
    root.render(tctx);
    pvs.end();
    g.setDepthMode(eDepthNormal);
}

void renderMirrorOpaque(GraphicsManager& g, PassCamera& c, Node& root) {
    c.lod.frustum = &c.frustum;
    CameraMeshFilter opaque(&c.lod, Opaque, static_cast<int>(c.maxLayer)); // CVTTSS2SI at 0x14021bda0
    MaterialFilter materials;
    const RenderContext ctx{&g, &materials, &opaque, &c};
    const ViewCameraParams vc{c.lod.position, c.nearPlane, c.farPlane, c.lod.fov};
    renderCamera(g, c.proj, c.view, c.isMirror, c.frustum, &vc);
    clearBuffers(g, c);
    PvsProcessor& pvs = *g.pvsProcessor;
    if (c.skyBox) {
        // The sky without a depth mode of its own; the depth cleared to the
        // camera's clearDepth (+0x90) after it (0x14021bea3).
        g.setWorldMatrix(core::mat44f{});
        pvs.begin(&ctx, &c.lod, &opaque, PvsRenderMode::Classic, nullptr, nullptr);
        c.skyBox(ctx);
        pvs.end();
        g.clearRenderTargetDepth(c.clearDepth);
    }
    pvs.begin(&ctx, &c.lod, &opaque, PvsRenderMode::Classic, nullptr, nullptr);
    root.render(ctx);
    pvs.end();
}

void renderMirrorTransparent(GraphicsManager& g, PassCamera& c, Node& root) {
    c.lod.frustum = &c.frustum;
    CameraMeshFilter transparent(&c.lod, Transparent, static_cast<int>(c.maxLayer)); // CVTTSS2SI at 0x14021bf50
    MaterialFilter materials;
    const RenderContext ctx{&g, &materials, &transparent, &c};
    g.setDepthMode(eDepthNoWrite);
    PvsProcessor& pvs = *g.pvsProcessor;
    pvs.begin(&ctx, &c.lod, &transparent, PvsRenderMode::Classic, nullptr, nullptr);
    root.render(ctx);
    pvs.end();
    g.setDepthMode(eDepthNormal);
}

void renderSimple(GraphicsManager& g, PassCamera& c, Node& root) {
    c.lod.frustum = &c.frustum;
    CameraMeshFilter opaque(&c.lod, Opaque, static_cast<int>(c.maxLayer));
    MaterialFilter materials;
    const RenderContext ctx{&g, &materials, &opaque, &c};
    const ViewCameraParams vc{c.lod.position, c.nearPlane, c.farPlane, c.lod.fov};
    renderCamera(g, c.proj, c.view, c.isMirror, c.frustum, &vc);
    clearBuffers(g, c);
    if (c.skyBox) renderSky(g, c, ctx, opaque);
    PvsProcessor& pvs = *g.pvsProcessor;
    pvs.begin(&ctx, &c.lod, &opaque, PvsRenderMode::Classic, nullptr, nullptr);
    root.render(ctx);
    pvs.end();
}

} // namespace oac::render
