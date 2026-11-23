#include "render/sky_box.h"

#include "config/ini.h"
#include "render/camera_pass.h"
#include "render/graphics_manager.h"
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
    if (ctx.camera == nullptr || !ctx.camera->isCubeMapCamera) {
        if (mesh_) mesh_->render(ctx);
    } else {
        // A cube-map camera (0x14021d0d0): the whole lightingSettings kept;
        // ambientHigh, ambientLow, horizonHigh, horizonLow, lightColor,
        // skyLow, skyHigh each × skyboxGain (gain · component, in that
        // order); the mesh's material's shader (+0x20) swapped for
        // ksSkyCubemap; updateLightingSetttings; the mesh (vtable +0x18);
        // every lighting field restored, updateLightingSetttings, the
        // shader back. (The mesh is dereferenced without a null check.)
        LightingSettings& l = graphics.lightingSettings;
        const LightingSettings saved = l;
        const float gain = skyboxGain_;
        for (core::vec3f* c : {&l.ambientHigh, &l.ambientLow, &l.horizonHigh, &l.horizonLow, &l.lightColor, &l.skyLow, &l.skyHigh}) {
            c->x = gain * c->x;
            c->y = gain * c->y;
            c->z = gain * c->z;
        }
        Shader* const shader = mesh_->material->shader;
        mesh_->material->shader = cubemapSkyShader;
        graphics.updateLightingSetttings();
        mesh_->render(ctx);
        l = saved;
        graphics.updateLightingSetttings();
        mesh_->material->shader = shader;
    }
    // renderClouds (0x14021d4b0): not ported.
}

} // namespace oac::render
