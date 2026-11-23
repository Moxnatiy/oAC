#include "render/sky_box.h"

#include "config/ini.h"
#include "core/crt.h"
#include "render/camera_pass.h"
#include "render/gl_renderer.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <system_error>
#include "render/graphics_manager.h"
#include "render/resource_store.h"
#include "render/shape_builder.h"

namespace oac::render {

SkyBox::SkyBox(GraphicsManager& g, const config::Ini* raceIni, core::CrtRandom& rng) : graphics(g) {
    mesh_ = buildHemiSphere(10.0f, 12); // 0x41200000, 0xc
    auto material = std::make_shared<Material>("SKYBOX MATERIAL", &g);
    mesh_->material = material;
    material->setShader("ksSky");
    material->depthMode = eDepthOff; // +0x9c = 2
    material->blendMode = eOpaque;   // +0xa0 = 0
    mesh_->noCull = true;            // Renderable +0xe3
    mesh_->compile(&g);              // GraphicsManager::compile (0x1402026e0)
    if (raceIni != nullptr && raceIni->hasSection("WEATHER"))
        updateCloudsGeneration(raceIni->getString("WEATHER", "NAME"), rng);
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
    renderClouds(ctx);
}

void SkyBox::updateCloudsGeneration(const std::string& name, core::CrtRandom& rng) {
    std::printf("Update Clouds Generation to %s \n", name.c_str());
    clouds.clear();
    cloudTextures.clear();
    const auto root = graphics.resourceStore->root();
    if (const auto ini = config::Ini::load((root / ("content/weather/" + name + "/weather.ini")).string())) {
        if (ini->hasSection("CLOUDS")) {
            cloudHeight = ini->getFloat("CLOUDS", "HEIGHT").value_or(0.0f);
            cloudWidth = ini->getFloat("CLOUDS", "WIDTH").value_or(0.0f);
            cloudRadius = ini->getFloat("CLOUDS", "RADIUS").value_or(0.0f);
            // MULSS (float)worldDetail by 0.2 (0x1404ada48), then NUMBER by
            // that; CVTTSS2SI.
            const float wd = static_cast<float>(graphics.videoSettings.worldDetail) * 0.200000003f;
            numberOfClouds = static_cast<int>(ini->getFloat("CLOUDS", "NUMBER").value_or(0.0f) * wd);
            baseSpeedMult = ini->getFloat("CLOUDS", "BASE_SPEED_MULT").value_or(0.0f);
        }
    }
    // Path::getFiles("content/texture/clouds/*.dds"): the files, directories
    // skipped. _wfindfirst's order is the file system's; ours sorts by name
    // (the order the probe reads from the original: tools/ac_camera_probe).
    std::vector<std::string> files;
    std::error_code ec;
    for (const auto& e : std::filesystem::directory_iterator(root / "content/texture/clouds", ec)) {
        if (!e.is_regular_file(ec)) continue;
        const std::string n = e.path().filename().string();
        if (n.size() >= 4 && n.compare(n.size() - 4, 4, ".dds") == 0) files.push_back(n);
    }
    std::sort(files.begin(), files.end());
    for (const auto& f : files) cloudTextures.push_back(graphics.resourceStore->getTexture("content/texture/clouds/" + f, false));

    constexpr float K = 3.05185095e-05f;   // 0x1404a6860
    constexpr float D = 0.0174529999f;     // 0x1414196dc
    const float half = 0.5f;               // 0x1414196ec
    for (unsigned i = 0; i < static_cast<unsigned>(numberOfClouds);) {
        CloudBillboard c;
        // phi (0x14021e1ad): ((rand·K − 0.5)·10 + 360 / (float)number)·D·(float)i.
        float phi = static_cast<float>(rng.rand()) * K;
        phi = phi - half;
        phi = phi * 10.0f; // 0x14141970c
        phi = phi + 360.0f / static_cast<float>(numberOfClouds); // 0x1404b8654
        phi = phi * D;
        c.phi_rad = phi * static_cast<float>(i);
        const float r2 = static_cast<float>(rng.rand()) * K;
        ++i;
        float t = static_cast<float>(rng.rand()) * K;
        t = ((t - half) * 5.0f + 15.0f) * D; // 0x141419708, 0x1404a6dbc
        t = t * static_cast<float>(i % 5);
        const float t2 = ((r2 - half) * 30.0f + 20.0f) * D; // 0x141419710, 0x1404a686c
        c.theta_rad = t + t2;
        c.radius_mt = (1.0f - crt::cosf(c.theta_rad)) * 4.0f + cloudRadius; // 0x1404a6868
        if (baseSpeedMult == 0.0f) {
            c.speedMult = 0.0f;
        } else {
            const float s = static_cast<float>(rng.rand()) * K * baseSpeedMult;
            if (s > 1.0f) c.speedMult = 1.0f;
            else if (s < 0.000500000024f) c.speedMult = 0.000500000024f; // 0x1404e9cd4 → 0x3a03126f
            else c.speedMult = s;
        }
        const float r5 = static_cast<float>(rng.rand()) * K;
        const float idx = static_cast<float>(cloudTextures.size()) * r5;
        std::size_t k = static_cast<std::size_t>(idx);
        if (!cloudTextures.empty()) {
            if (k >= cloudTextures.size()) k = cloudTextures.size() - 1; // the original reads past the end
            c.texture = cloudTextures[k];
        }
        clouds.push_back(c);
    }
    const float hh = cloudHeight * half, hw = cloudWidth * half;
    commonBoundingSphere.radius = hh > hw ? hh : hw; // COMISS/JBE
    commonBoundingSphere.center = {hw, hh, 0.0f};
}

void SkyBox::updateCloudsAnimation(float dt) {
    for (CloudBillboard& c : clouds) c.phi_rad = dt * c.speedMult + c.phi_rad;
}

namespace {

// |v| and the normalisation as renderClouds does each (SQRTSS of the sum
// in the order given, UCOMISS/JZ against 0: a NaN skips it too).
void normalize3(float& x, float& y, float& z, float sum) {
    const float l = std::sqrt(sum);
    if (l == 0.0f || std::isnan(l)) return;
    const float inv = 1.0f / l;
    x = x * inv;
    y = y * inv;
    z = z * inv;
}

} // namespace

void SkyBox::renderClouds(const RenderContext& ctx) {
    if (clouds.empty() || ctx.camera == nullptr) return;
    GraphicsManager& g = graphics;
    g.setCullMode(eCullFront);
    g.setDepthMode(eDepthOff);
    g.setBlendMode(eAlphaBlend);
    GLRenderer& gl = *g.getGL();
    for (const CloudBillboard& c : clouds) {
        const core::mat44f& cam = ctx.camera->matrix;
        core::mat44f m = cam;
        // The position (0x14021d5..): s = r·sinf(θ); (cosf(φ)·s, cosf(θ)·r,
        // −(sinf(φ)·s)) added to the camera's.
        const float s = c.radius_mt * crt::sinf(c.theta_rad);
        const float cphi = crt::cosf(c.phi_rad) * s;
        const float cth = crt::cosf(c.theta_rad) * c.radius_mt;
        const float sphi = crt::sinf(c.phi_rad) * s;
        m.M41 = cam.M41 + cphi;
        m.M42 = cam.M42 + cth;
        m.M43 = cam.M43 + -sphi;
        // f = the direction from the camera, normalised ((y² + x²) + z²).
        float fx = m.M41 - cam.M41, fy = m.M42 - cam.M42, fz = m.M43 - cam.M43;
        normalize3(fx, fy, fz, (fy * fy + fx * fx) + fz * fz);
        // a = f × (0, −1, 0) (−1 at 0x1404abb9c), the zeros multiplied.
        const float zero = 0.0f, m1 = -1.0f;
        const float fy0 = fy * zero, fz0 = fz * zero, fx0 = fx * zero;
        float ax = fy0 - fz * m1, ay = fz0 - fx0, az = fx * m1 - fy0;
        normalize3(ax, ay, az, (ay * ay + ax * ax) + az * az);
        if (ax == 0.0f && ay == 0.0f && az == 0.0f) {
            ax = fy - fz0;
            ay = fz0 - fx;
            az = fx0 - fy0;
        }
        // b = a × f; c = b × f.
        float bx = az * fy - ay * fz, by = ax * fz - az * fx, bz = ay * fx - ax * fy;
        normalize3(bx, by, bz, (by * by + bx * bx) + bz * bz);
        float cx = bz * fy - by * fz, cy = bx * fz - bz * fx, cz = by * fx - bx * fy;
        normalize3(cx, cy, cz, (cy * cy + cx * cx) + cz * cz);
        m.M11 = cx; m.M12 = cy; m.M13 = cz;
        m.M21 = bx; m.M22 = by; m.M23 = bz;
        m.M31 = -fx; m.M32 = -fy; m.M33 = -fz;
        commonBoundingSphere.center = {m.M41, m.M42, m.M43};
        if (!ctx.camera->frustum.intersect(commonBoundingSphere)) continue;
        g.setWorldMatrix(m);
        g.setTexture(0, c.texture.kid);
        gl.begin(eQuads, cloudsShader);
        gl.color4f(0.0f, -1.0f, 0.0f, 0.0f);
        const float w = cloudWidth, h = cloudHeight;
        gl.texCoord2f(0.0f, 1.0f);
        gl.vertex3f(w * -0.5f, h * -0.5f, 0.0f);
        gl.texCoord2f(1.0f, 1.0f);
        gl.vertex3f(w * 0.5f, h * -0.5f, 0.0f);
        gl.texCoord2f(1.0f, 0.0f);
        gl.vertex3f(w * 0.5f, h * 0.5f, 0.0f);
        gl.texCoord2f(0.0f, 0.0f);
        gl.vertex3f(w * -0.5f, h * 0.5f, 0.0f);
        gl.end();
    }
}

} // namespace oac::render
