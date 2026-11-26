#pragma once

// SkyBox (acs.pdb 0x80; docs/functions/KunosSim.md "The sky", "The clouds").

#include "core/random.h"
#include "render/resource_store.h"
#include "render/scene.h"

#include <memory>
#include <string>
#include <vector>

namespace oac::ks {
class INIReader;
}

namespace oac::render {

class SkyBox {
public:
    // SkyBox::CloudBillboard (0x38).
    struct CloudBillboard {
        float theta_rad = 0.0f; // 0x0
        float phi_rad = 0.0f;   // 0x4
        float radius_mt = 0.0f; // 0x8
        float speedMult = 0.0f; // 0xc
        Texture texture;        // 0x10
    };

    // SkyBox(graphics) (0x14021c790): skyboxGain 1; the cloud settings
    // {width 4, height 2, radius 4, baseSpeedMult 0.01, 100 clouds}; the
    // mesh ShapeBuilder::buildHemiSphere(10 (0x41200000), 12) with a
    // Material "SKYBOX MATERIAL": shader ksSky, depth mode off (2), blend
    // opaque, the mesh noCull; GraphicsManager::compile(mesh). Then
    // Documents' cfg/race.ini (INIReaderDocuments; `raceIni`, null when it
    // does not open) with a [WEATHER] section → updateCloudsGeneration(
    // [WEATHER] NAME) with the main thread's `rng`; the shaders ksClouds and
    // ksSkyCubemap; system/cfg/graphics.ini [DX11] SKYBOX_REFLECTION_GAIN →
    // skyboxGain.
    SkyBox(GraphicsManager& graphics, const ks::INIReader* raceIni, core::CrtRandom& rng);

    // render(ctx) (0x14021d0d0): not a cube-map camera → the mesh's render
    // (vtable +0x18); a cube-map camera draws it with ksSkyCubemap and the
    // lighting colours × skyboxGain. Then renderClouds.
    void render(const RenderContext& ctx);

    // updateCloudsGeneration(name) (0x14021db00): "Update Clouds Generation
    // to %ls"; clouds and cloudTextures cleared; content/weather/<name>/
    // weather.ini with a [CLOUDS] section → HEIGHT, WIDTH, RADIUS (getFloat),
    // numberOfClouds = (int)(NUMBER · ((float)worldDetail · 0.2)) (CVTTSS2SI),
    // BASE_SPEED_MULT; every file of content/texture/clouds/*.dds
    // (Path::getFiles: _wfindfirst/_wfindnext, directories skipped) through
    // the store; then for i = 0 .. numberOfClouds − 1, with K = 1/32767
    // (3.05185095e-5, 0x1404a6860) and D = 0.017453 (0x1414196dc):
    //   phi = (((rand·K − 0.5)·10 + 360/(float)number)·D)·(float)i;
    //   r2 = rand·K; i + 1; r3 = rand;
    //   theta = (((r3·K − 0.5)·5 + 15)·D)·(float)((i + 1) % 5)
    //         + ((r2 − 0.5)·30 + 20)·D;
    //   radius = (1 − cosf(theta))·4 + cloudRadius;
    //   speed = 0 when baseSpeedMult is 0, else (rand·K)·baseSpeedMult: > 1 →
    //           1, < 0.0005 (0x1404e9cd4) → 0.0005 (0x3a03126f);
    //   texture = cloudTextures[(uint64)((float)count · (rand·K))] (no bounds
    //           check in the original: rand 32767 reads one past the end —
    //           ours clamps, a difference).
    // Then commonBoundingSphere: centre (width·0.5, height·0.5, 0), radius
    // the larger of height·0.5 and width·0.5.
    void updateCloudsGeneration(const std::string& weatherName, core::CrtRandom& rng);

    // updateCloudsAnimation(dt) (0x14021dad0): each cloud's phi = dt ·
    // speedMult + phi (SunAnimator::update passes (dt·vel)·timeMult).
    void updateCloudsAnimation(float dt);

    float skyboxGain() const { return skyboxGain_; }

    GraphicsManager& graphics;             // 0x10
    core::sphere commonBoundingSphere;     // 0x18
    Shader* cloudsShader = nullptr;        // 0x28
    Shader* cubemapSkyShader = nullptr;    // 0x30
    // CloudSettings (0x3c, 0x14).
    float cloudWidth = 4.0f, cloudHeight = 2.0f, cloudRadius = 4.0f, baseSpeedMult = 0.00999999978f;
    int numberOfClouds = 100;
    std::vector<Texture> cloudTextures;    // 0x50
    std::vector<CloudBillboard> clouds;    // 0x68

private:
    // renderClouds(ctx) (0x14021d4b0).
    void renderClouds(const RenderContext& ctx);

    std::unique_ptr<Mesh> mesh_;           // 0x8
    float skyboxGain_ = 1.0f;              // 0x38
};

} // namespace oac::render
