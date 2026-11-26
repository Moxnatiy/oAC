#include "virtual_mirror_renderer.h"

#include "render/gl_renderer.h"
#include "render/graphics_manager.h"

#include <cstdio>
#include <memory>

namespace oac::app {

VirtualMirrorRenderer::VirtualMirrorRenderer(render::Node& rootNode, const config::Ini* gameplayIni, bool useMousePitstop,
                                             bool isVrConnected) {
    auto node = std::make_unique<render::Node>("VIRTUAL_MIRROR");
    nodeVirtualMirror = node.get();
    rootNode.addChild(std::move(node)); // vtable +8
    if (useMousePitstop && !isVrConnected) {
        nodeVirtualMirror->isActive = true;
        return;
    }
    nodeVirtualMirror->isActive = false;
    if (gameplayIni && gameplayIni->hasSection("VIRTUAL_MIRROR"))
        nodeVirtualMirror->isActive = gameplayIni->getInt("VIRTUAL_MIRROR", "ACTIVE").value_or(0) != 0;
}

void VirtualMirrorRenderer::update(bool f11Down, bool useMousePitstop, bool isVrConnected) {
    if (!keyboardTrigger.ignoreSubsequentTrue(f11Down) || isVrConnected) return;
    if (useMousePitstop) {
        nodeVirtualMirror->isActive = true;
        std::printf("SYSTEM MESSAGE (not ported): VIRTUAL MIRROR: Virtual Mirror is forced ON by the Server\n");
        return;
    }
    nodeVirtualMirror->isActive = !nodeVirtualMirror->isActive;
    std::printf("SYSTEM MESSAGE (not ported): VIRTUAL MIRROR: %s\n", nodeVirtualMirror->isActive ? "ON" : "OFF");
}

void VirtualMirrorRenderer::renderVirtualMirror(render::GraphicsManager& g, bool virtualMirrorOn,
                                                const render::Texture& mirrorTexture) {
    if (!virtualMirrorOn) return;
    g.setDepthMode(render::eDepthOff);
    g.setScreenSpaceMode();
    // h = (H · 1/1080) · 128, w = (h · 1/128) · 512, x = (W − w) · 0.5.
    const float h = (static_cast<float>(g.videoSettings.height) * 0.000925925910f) * 128.0f; // 0x3a72b9d6, 0x1404dfabc
    const float w = (h * 0.0078125f) * 512.0f;                                             // 0x1404dfab8, 0x1404c0b1c
    const float x = (static_cast<float>(g.videoSettings.width) - w) * 0.5f;                 // 0x1414196ec
    g.setBlendMode(render::eOpaque);
    g.setCullMode(render::eCullNone);
    render::GLRenderer& gl = *g.getGL();
    g.clearTextureSlot(0);
    g.setTexture(0, mirrorTexture.kid);
    // 0.3 (0x1404ada54) with videoSettings.ppHDREnabled (GM +0x48), else 1.
    const float c = g.videoSettings.ppHDREnabled ? 0.300000012f : 1.0f;
    gl.color3f(c, c, c);
    gl.begin(render::eQuads, nullptr);
    const float top = 85.0f; // 0x1404b3728
    const float bottom = h + 85.0f;
    const float right = x + w;
    gl.texCoord2f(1.0f, 0.0f);
    gl.vertex3f(x, top, 0.0f);
    gl.texCoord2f(1.0f, 1.0f);
    gl.vertex3f(x, bottom, 0.0f);
    gl.texCoord2f(0.0f, 1.0f);
    gl.vertex3f(right, bottom, 0.0f);
    gl.texCoord2f(0.0f, 0.0f);
    gl.vertex3f(right, top, 0.0f);
    gl.end();
    g.clearTextureSlot(0);
}

} // namespace oac::app
