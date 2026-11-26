#pragma once

// VirtualMirrorRenderer (acs.exe 1.16.4, VirtualMirrorRenderer.obj; acs.pdb
// 0x78): the mirror texture as a strip at the top of the screen in the
// cockpit and chase views, toggled with F11. docs/functions/acs.md "The
// mirrors".

#include "kscommon/ini_reader.h"
#include "kscommon/trigger.h"
#include "render/resource_store.h"
#include "render/scene.h"

namespace oac::app {

class VirtualMirrorRenderer {
public:
    // VirtualMirrorRenderer(sim) (0x1401d1ab0): the "VIRTUAL_MIRROR" node
    // under the root (only its isActive is used); the evOnPreGUI handler is
    // the caller's to register (renderVirtualMirror). With useMousePitstop
    // and no VR the node is active; else inactive, then Documents'
    // cfg/gameplay.ini [VIRTUAL_MIRROR] ACTIVE ≠ 0 when the section exists.
    VirtualMirrorRenderer(render::Node& rootNode, const ks::INIReader* gameplayIni, bool useMousePitstop, bool isVrConnected);
    // update(dt) (0x1401d2190): F11's press (Trigger::ignoreSubsequentTrue
    // on GetAsyncKeyState(0x7a)) without VR: with useMousePitstop the node
    // forced active, else toggled. The system message each time
    // (SystemMessage, phase 3) is not ported: a line on stdout instead.
    void update(bool f11Down, bool useMousePitstop, bool isVrConnected);
    // The evOnPreGUI handler (lambda b0a8ece4, 0x1401d1e70): only while
    // nodeVirtualMirror is active, renderVirtualMirror(dt) (0x1401d1ea0):
    // when ACCameraManager::isVirtualMirrorOn, the mirror texture as an
    // opaque quad 85 px from the top, centred, flipped left to right.
    void onPreGui(render::GraphicsManager& graphics, bool virtualMirrorOn, const render::Texture& mirrorTexture) {
        if (nodeVirtualMirror->isActive) renderVirtualMirror(graphics, virtualMirrorOn, mirrorTexture);
    }
    void renderVirtualMirror(render::GraphicsManager& graphics, bool virtualMirrorOn, const render::Texture& mirrorTexture);

    render::Node* nodeVirtualMirror = nullptr; // 0x58 (owned by the root node)
    ks::Trigger keyboardTrigger;             // 0x68
    int tripleScreenPassesCount = 0;           // 0x74: the ctor's 0; not used yet
};

} // namespace oac::app
