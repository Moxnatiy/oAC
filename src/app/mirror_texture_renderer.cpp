#include "mirror_texture_renderer.h"

#include "car_avatar.h"
#include "core/math.h"
#include "render/graphics_manager.h"
#include "render/pvs_processor.h"

#include <cstdio>

namespace oac::app {

namespace {

// A verbose INIReader::getFloat (0x1402358c0): a non-empty value printed as
// "[%S] %S: %f\n" (0x1404ef600); an empty one is 0, silently.
float verboseFloat(const config::Ini& ini, const char* section, const char* key) {
    const auto v = ini.getFloat(section, key);
    if (!v) return 0.0f;
    std::printf("[%s] %s: %f\n", section, key, static_cast<double>(*v));
    return *v;
}

} // namespace

MirrorTextureRenderer::MirrorTextureRenderer(render::GraphicsManager& graphics, const config::Ini* videoIni,
                                             const config::Ini* acIni,
                                             std::function<void(const render::RenderContext&)> skyBox)
    : graphics_(graphics) {
    // video.ini [MIRROR] HQ > 0, SIZE (getInt: a missing key is 0).
    highQuality = (videoIni ? videoIni->getInt("MIRROR", "HQ").value_or(0) : 0) > 0;
    const int size = videoIni ? videoIni->getInt("MIRROR", "SIZE").value_or(0) : 0;
    // size / 4 as a signed division (CDQ, AND 3, SAR 2 at 0x140113e3b).
    const int height = size / 4;
    if (highQuality)
        renderTargetMS =
            std::make_unique<render::RenderTarget>(graphics, render::eR16G16B16A16_MS, size, height, true, true, 1);
    renderTargetNormal = std::make_unique<render::RenderTarget>(graphics, render::eR16G16B16A16, size, height, true, true, 1);
    nullShadowRenderTarget = std::make_unique<render::RenderTarget>(graphics, render::eR32F, 1, 1, false, true, 1);
    // Texture(renderTargetNormal) (0x1401fde40): kglCreateTextureFromRT(kidColor), no file name.
    texture.kid = kgl::kglCreateTextureFromRT(renderTargetNormal->kidColor);
    // new CameraMirror("MIRROR_CAMERA", graphics): Camera::Camera
    // (0x14020ea40) — fov 60, the identity matrix, near 0.1 (0x3dcccccd),
    // far 5000, eColorAndDepth, clear colour (0, 0, 0, 1), clearDepth 1,
    // aspect −1, maxLayer 5, lodMultiplier 1.
    camera.fov = 60.0f;
    camera.nearPlane = 0.100000001f;
    camera.farPlane = 5000.0f;
    camera.aspectRatio = -1.0f;
    pass.clearMode = render::CameraClearMode::ColorAndDepth;
    pass.clearColor[0] = 0.0f;
    pass.clearColor[1] = 0.0f;
    pass.clearColor[2] = 0.0f;
    pass.clearColor[3] = 1.0f;
    pass.clearDepth = 1.0f;
    // camera->renderTarget = renderTargetMS (null without HQ: render() sets
    // the target itself); skyBox = the scene camera's; maxLayer = 0.
    pass.skyBox = std::move(skyBox);
    pass.maxLayer = 0.0f;
    // system/cfg/assetto_corsa.ini, verbose: [MIRRORS] FOV, FAR_PLANE when
    // the section exists; else 10 (0x41200000), 400 (0x43c80000).
    if (acIni && acIni->hasSection("MIRRORS")) {
        camera.fov = verboseFloat(*acIni, "MIRRORS", "FOV");
        camera.farPlane = verboseFloat(*acIni, "MIRRORS", "FAR_PLANE");
    } else {
        camera.fov = 10.0f;
        camera.farPlane = 400.0f;
    }
    // (float)size / (float)height (CVTDQ2PS both, DIVSS at 0x14011423f).
    camera.aspectRatio = static_cast<float>(size) / static_cast<float>(height);
    // With HQ, farPlane 800 (0x44480000).
    if (highQuality) camera.farPlane = 800.0f;
    // video.ini again (INIReaderDocuments): when ready, [EFFECTS]
    // RENDER_SMOKE_IN_MIRROR > 0.
    if (videoIni) renderSmoke = videoIni->getInt("EFFECTS", "RENDER_SMOKE_IN_MIRROR").value_or(0) > 0;
}

MirrorTextureRenderer::~MirrorTextureRenderer() {
    // Texture::release: the texture over the target's view (not owning it).
    if (texture.kid) kgl::kglDestroyTexture(texture.kid);
}

void MirrorTextureRenderer::render(float /*dt*/, const MirrorRenderScene& scene) {
    rendering = true;
    // The ideal line hidden for the pass (its Node isActive, +0xd8).
    const bool idealLineActive = scene.idealLine ? scene.idealLine->isActive : false;
    if (scene.idealLine) scene.idealLine->isActive = false;
    // No shadows in the mirror: a cleared 1×1 depth in all four slots, the
    // identity in the first three matrices (not the fourth).
    nullShadowRenderTarget->clear();
    for (int i = 0; i < 4; ++i) graphics_.setShadowMapTexture(i, nullShadowRenderTarget->kidDepth);
    for (int i = 0; i < 3; ++i) graphics_.setShadowMapMatrix(i, core::mat44f{});
    // The MS target with samplerAniso (GM +0x3d0) at slot 0, else the
    // normal one with samplerLinearSimple (GM +0x3f8).
    render::RenderTarget* target;
    if (renderTargetMS) {
        kgl::kglSetSamplerPS(graphics_.samplerStates.samplerAniso, 0);
        target = renderTargetMS.get();
    } else {
        kgl::kglSetSamplerPS(graphics_.samplerStates.samplerLinearSimple, 0);
        target = renderTargetNormal.get();
    }
    graphics_.setRenderTarget(target);
    graphics_.setViewport(0, 0, renderTargetNormal->width, renderTargetNormal->height);
    // The focused car's body matrix, the car hidden, then camera->matrix =
    // XMMatrixMultiply(T, matrix), T the identity with the fourth row
    // (mirrorPosition, 1.0) — the camera at the mirror position in the
    // body's frame, looking along its −z.
    CarAvatar* car = scene.car;
    if (car && car->bodyTransform) camera.matrix = car->bodyTransform->matrix;
    if (car) car->setVisible(false);
    core::mat44f t;
    if (car) {
        t.M41 = car->mirrorPosition.x;
        t.M42 = car->mirrorPosition.y;
        t.M43 = car->mirrorPosition.z;
    }
    t.M44 = 1.0f; // 0x1414196f0
    camera.matrix = core::mulXM(t, camera.matrix);
    // The pass's camera: CameraMirror's own fields (renderCamera's
    // projection, view, frustum; the LOD's position and fov).
    pass.matrix = camera.matrix;
    pass.proj = camera.getPerspectiveMatrix(camera.aspectRatio);
    pass.view = camera.getViewMatrix();
    pass.nearPlane = camera.nearPlane;
    pass.farPlane = camera.farPlane;
    pass.lod = {{camera.matrix.M41, camera.matrix.M42, camera.matrix.M43}, camera.fov, 1.0f, nullptr};
    if (scene.rootNode) render::renderMirrorOpaque(graphics_, pass, *scene.rootNode);
    if (!highQuality) {
        if (renderSmoke && scene.particlesNode) render::renderMirrorTransparent(graphics_, pass, *scene.particlesNode);
    } else if (scene.particlesNode && scene.rootNode) {
        const bool particlesActive = scene.particlesNode->isActive;
        scene.particlesNode->isActive = renderSmoke;
        render::renderMirrorTransparent(graphics_, pass, *scene.rootNode);
        scene.particlesNode->isActive = particlesActive;
    }
    if (scene.beforeCarsNode) render::renderMirrorTransparent(graphics_, pass, *scene.beforeCarsNode);
    if (car) car->setVisible(true);
    // kglResolveRenderTarget(MS, normal, 1): the MS colour into the normal.
    if (renderTargetMS) kgl::kglResolveRenderTarget(renderTargetMS->kidColor, renderTargetNormal->kidColor, 1);
    kgl::kglSetSamplerPS(graphics_.samplerStates.samplerAniso, 0);
    rendering = false;
    if (scene.idealLine) scene.idealLine->isActive = idealLineActive;
    hasBeenRendered = true;
}

} // namespace oac::app
