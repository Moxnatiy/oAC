#pragma once

// CameraShadowMapped::renderPass (0x14020cf20) — the main pass — with
// Camera::renderCamera (0x14020f5d0) and Camera::clearBuffers (0x14020ee60)
// (docs/functions/KunosSim.md "CameraShadowMapped::renderPass").
// The sky (SkyBox::render) and the shadow maps are the caller's to supply:
// neither is ported yet.

#include "render/frustum.h"
#include "render/pvs_processor.h"
#include "render/scene.h"

#include <functional>
#include <vector>

namespace oac::render {

// eCameraClearMode (acs.pdb).
enum class CameraClearMode { Color = 0, Depth = 1, ColorAndDepth = 2, DontClear = 3 };

// What renderPass reads of its Camera (acs.pdb, 0x210).
struct PassCamera {
    core::mat44f matrix;                   // 0xc: the camera's world matrix (SkyBox::renderClouds reads it)
    core::mat44f proj;                     // vtable +0x10, getPerspectiveMatrix
    core::mat44f view;                     // vtable +0x18, getViewMatrix
    CameraLod lod;                         // matrix's translation, fov 0x8, lodMultiplier 0x1c0
    BoundingFrustum frustum;               // 0xa0 (set by renderCamera)
    CameraClearMode clearMode = CameraClearMode::Color; // 0x78
    float clearColor[4] = {0, 0, 0, 0};    // 0x80
    float clearDepth = 1.0f;               // 0x90
    float maxLayer = 0.0f;                 // 0x1ac: the filters' layer, CVTTSS2SI (truncated)
    float nearPlane = 0.0f;                // 0x70 (cbCamera 0xd0)
    float farPlane = 0.0f;                 // 0x74 (cbCamera 0xd4)
    bool isMirror = false;                 // 0x1bc
    bool isCubeMapCamera = false;          // 0x1c4 (CubeMapRenderer's camera: true)
    // SkyBox::render(ctx) (skyBox 0x98): null → no sky (not ported).
    std::function<void(const RenderContext&)> skyBox;
};

// clearBuffers (0x14020ee60): Color → the colour; Depth → the depth;
// ColorAndDepth → both; DontClear → nothing.
void clearBuffers(GraphicsManager& graphics, const PassCamera& camera);

// renderPass(root, dt) (0x14020cf20):
//  1. depth normal; a CameraMeshFilter(camera, Opaque, (int)maxLayer), a
//     MaterialFilter, a RenderContext {graphics, filters, camera};
//  2. (a render target of the camera's own: setRenderTarget — none here);
//     cull front; renderCamera; clearBuffers;
//  3. with a sky: world identity, depth off, pvs begin(Classic, no shadow
//     maps, no cube map), SkyBox::render, pvs end, depth normal;
//  4. pvs begin(Classic, shadowRT, graphics->currentCubeMap), root->render,
//     pvs end; (renderAxis by axisRenderingMode: not ported);
//  5. a CameraMeshFilter(camera, Transparent, (int)maxLayer) with **the same
//     MaterialFilter** (its last material kept from the opaque pass); depth
//     no-write; pvs begin(Classic, none, none), root->render, pvs end;
//     depth normal.
void renderPass(GraphicsManager& graphics, PassCamera& camera, Node& root,
                const std::vector<kgl::KGLRenderTarget*>* shadowRT = nullptr);

// Camera::render(root, dt) (0x14020f160) — a plain Camera's draw (the cube
// map's faces): a CameraMeshFilter(camera, Opaque, (int)maxLayer), a
// MaterialFilter, a RenderContext; renderCamera; clearBuffers; with a sky
// the same sky step as renderPass's; pvs begin(Classic, no shadow maps, no
// cube map), root->render, pvs end. No depth or cull mode of its own, no
// transparent pass.
void renderSimple(GraphicsManager& graphics, PassCamera& camera, Node& root);

// CameraMirror::renderOpaque(root, dt) (0x14021bd80): a CameraMeshFilter(
// Opaque, (int)maxLayer), a MaterialFilter, a context; renderCamera;
// clearBuffers; with a sky: world identity, pvs begin(Classic, none, none),
// SkyBox::render, pvs end, then clearRenderTargetDepth(clearDepth) — no
// depth mode set around the sky; pvs begin(Classic, none, none),
// root->render, pvs end. No depth, cull or render target of its own.
void renderMirrorOpaque(GraphicsManager& graphics, PassCamera& camera, Node& root);
// CameraMirror::renderTransparent(root, dt) (0x14021bf30): a
// CameraMeshFilter(Transparent, (int)maxLayer), a new MaterialFilter; depth
// no-write; pvs begin(Classic, none, none), root->render, pvs end; depth
// normal. No renderCamera (renderOpaque's camera buffer stays).
void renderMirrorTransparent(GraphicsManager& graphics, PassCamera& camera, Node& root);

} // namespace oac::render
