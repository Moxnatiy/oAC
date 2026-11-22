#include "render/sky_box.h"

#include "config/ini.h"
#include "render/resource_store.h"
#include "render/shape_builder.h"

namespace oac::render {

SkyBox::SkyBox(GraphicsManager& g) : graphics(g) {
    mesh_ = buildHemiSphere(10.0f, 12); // 0x41200000, 0xc
    auto material = std::make_shared<Material>("SKYBOX MATERIAL", &g);
    mesh_->material = material;
    material->setShader("ksSky");
    material->depthMode = eDepthOff; // +0x9c = 2
    material->blendMode = eOpaque;   // +0xa0 = 0
    mesh_->noCull = true;            // Renderable +0xe3
    mesh_->compile(&g);              // GraphicsManager::compile (0x1402026e0)
    // race.ini [WEATHER] NAME → updateCloudsGeneration: not ported.
    cloudsShader = g.getShader("ksClouds");
    cubemapSkyShader = g.getShader("ksSkyCubemap");
    if (const auto ini = config::Ini::load((g.resourceStore->root() / "system" / "cfg" / "graphics.ini").string())) {
        skyboxGain_ = ini->getFloat("DX11", "SKYBOX_REFLECTION_GAIN").value_or(0.0f);
    }
}

void SkyBox::render(const RenderContext& ctx) {
    // The cube-map camera branch is not ported (no cube-map camera yet).
    if (mesh_) mesh_->render(ctx);
    // renderClouds (0x14021d4b0): not ported.
}

} // namespace oac::render
