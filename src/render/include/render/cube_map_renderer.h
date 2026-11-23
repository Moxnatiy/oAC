#pragma once

// CubeMapRenderer (acs.pdb 0x3e0; docs/functions/KunosSim.md "Cube maps"):
// draws a node into a CubeMap's faces from the scene camera's position,
// `facesPerFrame` faces a call, and leaves the cube at texture slot 10 as
// graphics->currentCubeMap.

#include "render/camera.h"
#include "render/camera_pass.h"
#include "render/cube_map.h"

#include <array>
#include <functional>
#include <vector>

namespace oac::render {

class GraphicsManager;

class CubeMapRenderer {
public:
    // CubeMapRenderer(graphics) (0x14021e650): the six face matrices (below);
    // a Camera "CUBEMAP_RENDERER_CAMERA" with isCubeMapCamera true, fov 90,
    // near 0.01, far 350, aspect 1 (the rest Camera's defaults: clear
    // colour and depth, colour (0, 0, 0, 1), depth 1, maxLayer 5,
    // lodMultiplier 1); facesPerFrame 6; currentFace 0.
    explicit CubeMapRenderer(GraphicsManager& graphics);

    // render(cubeMap, root, sceneCamera) (0x14021edb0):
    //  * facesPerFrame > 0: evOnRenderBegin's handlers;
    //  * overrideNoMS on; sampler slot 0 = samplerLinearSimple; texture
    //    slot 10 cleared; currentCubeMap = null;
    //  * facesPerFrame times: beginFace(currentFace); the camera's matrix =
    //    cameraMatrix[currentFace] with the translation (M41..M43) of the
    //    scene camera's; its skyBox the scene camera's; Camera::render(root)
    //    (vtable +8); endFace; currentFace = (currentFace + 1), 0 after 5;
    //  * GPUProfiler::triggerQuery("CUBEMAP") (not ported);
    //    kglSetRenderTargets(null, null); generateMips(−1); apply(10);
    //    currentCubeMap = the cube; sampler slot 0 = samplerAniso; the
    //    query again; overrideNoMS off;
    //  * facesPerFrame > 0: evOnRenderEnd's handlers.
    // `sceneCameraMatrix` is the scene camera's world matrix (Camera
    // +0xc), `sceneSkyBox` its skyBox (+0x98, empty: none).
    void render(CubeMap& cubeMap, Node& root, const core::mat44f& sceneCameraMatrix,
                const std::function<void(const RenderContext&)>& sceneSkyBox);

    // setCameraNearFarPlanes(near, far) (0x14021f110).
    void setCameraNearFarPlanes(float nearPlane, float farPlane) {
        camera.nearPlane = nearPlane;
        camera.farPlane = farPlane;
    }

    int facesPerFrame = 6;                                   // 0x8
    std::vector<std::function<void(int)>> evOnRenderBegin;    // 0x10 Event<int>
    std::vector<std::function<void(int)>> evOnRenderEnd;      // 0x28 Event<int>
    GraphicsManager& graphics;                               // 0x40
    std::array<core::mat44f, 6> cameraMatrix;                // 0x48
    Camera camera;                                           // 0x1c8
    PassCamera pass;                                         // the rest of camera's fields a pass reads
    int currentFace = 0;                                     // 0x3d8
};

} // namespace oac::render
