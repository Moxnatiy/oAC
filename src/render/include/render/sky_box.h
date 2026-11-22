#pragma once

// SkyBox (acs.pdb 0x80; docs/functions/KunosSim.md "The sky").

#include "render/scene.h"

#include <memory>

namespace oac::render {

class SkyBox {
public:
    // SkyBox(graphics) (0x14021c790): skyboxGain 1; the cloud settings
    // {width 4, height 2, radius 4, baseSpeedMult 0.01, 100 clouds}; the
    // mesh ShapeBuilder::buildHemiSphere(10 (0x41200000), 12) with a
    // Material "SKYBOX MATERIAL": shader ksSky, depth mode off (2), blend
    // opaque, the mesh noCull; GraphicsManager::compile(mesh). Then
    // race.ini [WEATHER] NAME → updateCloudsGeneration (not ported); the
    // shaders ksClouds and ksSkyCubemap; system/cfg/graphics.ini [DX11]
    // SKYBOX_REFLECTION_GAIN → skyboxGain.
    explicit SkyBox(GraphicsManager& graphics);

    // render(ctx) (0x14021d0d0): not a cube-map camera → the mesh's render
    // (vtable +0x18); a cube-map camera (not ported) draws it with
    // ksSkyCubemap and the lighting colours × skyboxGain. Then renderClouds
    // (not ported).
    void render(const RenderContext& ctx);

    float skyboxGain() const { return skyboxGain_; }

    // The fields the ported part does not read yet (the cube-map branch,
    // the clouds) are kept, as acs.pdb lays them out.
    GraphicsManager& graphics;             // 0x10
    Shader* cloudsShader = nullptr;        // 0x28
    Shader* cubemapSkyShader = nullptr;    // 0x30
    // CloudSettings (0x3c, 0x14): not used yet.
    float cloudWidth = 4.0f, cloudHeight = 2.0f, cloudRadius = 4.0f, baseSpeedMult = 0.00999999978f;
    int numberOfClouds = 100;

private:
    std::unique_ptr<Mesh> mesh_;           // 0x8
    float skyboxGain_ = 1.0f;              // 0x38
};

} // namespace oac::render
