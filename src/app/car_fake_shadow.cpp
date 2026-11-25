#include "car_fake_shadow.h"

#include "gfx/camera.h"
#include "physics/car_physics_state.h"
#include "render/camera_pass.h"
#include "render/gl_renderer.h"
#include "render/graphics_manager.h"

#include <cmath>
#include <cstdio>
#include <system_error>

namespace oac::app {

namespace {

// A corner (x, 0, z) through bodyTransform's matrix, row vectors, as
// 0x1400e2491..: ((x·M1j + M2j·0) + z·M3j) + M4j.
core::vec3f corner(const core::mat44f& m, float x, float z) {
    const float zero = 0.0f;
    return {((x * m.M11 + m.M21 * zero) + z * m.M31) + m.M41, ((x * m.M12 + m.M22 * zero) + z * m.M32) + m.M42,
            ((x * m.M13 + m.M23 * zero) + z * m.M33) + m.M43};
}

// The corner's height on physicsState.groundPlane (0x1400e272d..): denom =
// (n.x·0 + n.y·−1) + n.z·0; 0 (UCOMISS/JZ, a NaN too) → 0; else
// ((((n.x·x + n.y·y) + n.z·z) + d) · (−1 / denom)) · −1 + y. Then + 0.01
// (0x1404ae7d8) either way.
float onGround(const physics::Plane4f& g, const core::vec3f& p) {
    const float zero = 0.0f, minusOne = -1.0f;
    const float denom = (g.normal.x * zero + g.normal.y * minusOne) + g.normal.z * zero;
    float y = 0.0f;
    if (!(denom == 0.0f) && !std::isnan(denom)) {
        const float k = minusOne / denom;
        y = ((((g.normal.x * p.x + g.normal.y * p.y) + g.normal.z * p.z) + g.d) * k) * minusOne + p.y;
    }
    return y + 0.00999999978f;
}

} // namespace

CarFakeShadow::CarFakeShadow(const std::filesystem::path& root, const std::string& carName, render::GraphicsManager& graphics,
                             render::NodeEvent& carFakeShadowsNode, const render::Node& carNode,
                             const render::Node& bodyTransform, const physics::CarPhysicsState& physicsState,
                             const config::Ini* ini)
    : graphics_(graphics), carNode_(carNode), bodyTransform_(bodyTransform), physicsState_(physicsState) {
    localGL_ = graphics_.createGLRenderer(6);
    carFakeShadowsNode.evOnRender.push_back([this](const render::RenderContext& ctx) { onNodeRenderEvent(ctx); });
    shFakeCarShadows_ = graphics_.getShader("ksFakeCarShadows");
    if (ini == nullptr) {
        width = 2.0f;
        length = 4.0f;
    } else {
        width = ini->getFloat("SETTINGS", "WIDTH").value_or(0.0f);
        length = ini->getFloat("SETTINGS", "LENGTH").value_or(0.0f);
    }
    std::error_code ec;
    if (std::filesystem::is_regular_file(root / ("content/cars/" + carName + "/body_shadow.png"), ec)) {
        loadShadows(carName);
    } else {
        std::printf("WARNING: CarFakeShadow::generateFakeShadow is not ported\n");
    }
}

void CarFakeShadow::loadShadows(const std::string& carName) {
    render::ResourceStore& store = *graphics_.resourceStore;
    txBody_ = store.getTexture("content/cars/" + carName + "/body_shadow.png", false);
    for (int i = 0; i < 4; ++i)
        txWheels_[static_cast<std::size_t>(i)] =
            store.getTexture("content/cars/" + carName + "/tyre_" + std::to_string(i) + "_shadow.png", false);
}

void CarFakeShadow::onNodeRenderEvent(const render::RenderContext& ctx) {
    if (ctx.meshFilter == nullptr || ctx.meshFilter->passID() != render::Opaque) return;
    if (!carNode_.isActive) return; // CarAvatar::isConnected (0x1400d8b40): carNode +0xd8
    if (ctx.camera != nullptr && ctx.camera->isCubeMapCamera) return;
    render::GraphicsManager& g = graphics_;
    render::GLRenderer& gl = *localGL_;
    gl.begin(render::eQuads, shFakeCarShadows_);
    gl.color3f(3.0f, 0.0f, 3.0f); // 0x40400000
    g.setWorldMatrix(core::mat44f{});
    g.setTexture(0, txBody_.kid);
    g.setDepthMode(render::eDepthNoWrite);
    g.setBlendMode(render::eAlphaBlend);
    g.setCullMode(render::eCullFront);
    const core::mat44f& b = bodyTransform_.matrix;
    const float w = width, l = length;
    core::vec3f c0 = corner(b, -w, -l), c1 = corner(b, -w, l), c2 = corner(b, w, l), c3 = corner(b, w, -l);
    const physics::Plane4f& ground = physicsState_.groundPlane;
    c0.y = onGround(ground, c0);
    c1.y = onGround(ground, c1);
    c2.y = onGround(ground, c2);
    c3.y = onGround(ground, c3);
    gl.texCoord2f(0.0f, 1.0f);
    gl.vertex3f(c0.x, c0.y, c0.z);
    gl.texCoord2f(0.0f, 0.0f);
    gl.vertex3f(c1.x, c1.y, c1.z);
    gl.texCoord2f(1.0f, 0.0f);
    gl.vertex3f(c2.x, c2.y, c2.z);
    gl.texCoord2f(1.0f, 1.0f);
    gl.vertex3f(c3.x, c3.y, c3.z);
    gl.end();
    for (int i = 0; i < 4; ++i) {
        gl.begin(render::eQuads, shFakeCarShadows_);
        g.setTexture(0, txWheels_[static_cast<std::size_t>(i)].kid);
        core::mat44f m = physicsState_.suspensionMatrix[i];
        const core::vec3f& n = physicsState_.tyreContactNormal[i];
        // heading = −row 3, its part along n removed (0x1400e2a7d..): dot =
        // ((hx·nx) + hy·ny) + hz·nz; h − dot·n; normalised by 1/√((y² + x²)
        // + z²) unless the root is 0 (UCOMISS/JZ).
        const float hx = -m.M31, hy = -m.M32, hz = -m.M33;
        const float dot = (hx * n.x + hy * n.y) + hz * n.z;
        core::vec3f h{hx - dot * n.x, hy - dot * n.y, hz - dot * n.z};
        const float len = std::sqrt((h.y * h.y + h.x * h.x) + h.z * h.z);
        if (!(len == 0.0f) && !std::isnan(len)) {
            const float inv = 1.0f / len;
            h = {inv * h.x, h.y * inv, h.z * inv};
        }
        const float x = m.M41, z = m.M43;
        gfx::setFromHeadingUp(m, h, n);
        m.M41 = x;
        m.M42 = physicsState_.tyreContactPoint[i].y;
        m.M43 = z;
        g.setWorldMatrix(m);
        const float s = tyreSideSize;
        gl.texCoord2f(0.0f, 1.0f);
        gl.vertex3f(-s, 0.00999999978f, -s);
        gl.texCoord2f(0.0f, 0.0f);
        gl.vertex3f(-s, 0.00999999978f, s);
        gl.texCoord2f(1.0f, 0.0f);
        gl.vertex3f(s, 0.00999999978f, s);
        gl.texCoord2f(1.0f, 1.0f);
        gl.vertex3f(s, 0.00999999978f, -s);
        gl.end();
    }
    g.setDepthMode(render::eDepthNormal);
    g.setCullMode(render::eCullFront);
}

} // namespace oac::app
