#include "render/cube_map_renderer.h"

#include "render/graphics_manager.h"

namespace oac::render {

namespace {

// One face's rotation: row 1 (right), row 2 (up), row 3 (−forward); the
// translation row 0, M44 1 — the ctor's identities with the three rows
// written over them. The rows are the ctor's stored values, signed zeros
// included: row 3 is the negated view direction, row 1 normalize(up × row 3)
// with the length folded to SQRTSS(1) = 1 by the compiler.
core::mat44f faceMatrix(core::vec3f r1, core::vec3f r2, core::vec3f r3) {
    core::mat44f m;
    m.M11 = r1.x; m.M12 = r1.y; m.M13 = r1.z; m.M14 = 0.0f;
    m.M21 = r2.x; m.M22 = r2.y; m.M23 = r2.z; m.M24 = 0.0f;
    m.M31 = r3.x; m.M32 = r3.y; m.M33 = r3.z; m.M34 = 0.0f;
    m.M41 = 0.0f; m.M42 = 0.0f; m.M43 = 0.0f; m.M44 = 1.0f;
    return m;
}

} // namespace

CubeMapRenderer::CubeMapRenderer(GraphicsManager& g) : graphics(g) {
    // cameraMatrix[0..5] (0x14021e650, the stores after the identities).
    cameraMatrix[0] = faceMatrix({0.0f, 0.0f, -1.0f}, {0.0f, 1.0f, 0.0f}, {1.0f, -0.0f, -0.0f});
    cameraMatrix[1] = faceMatrix({0.0f, 0.0f, 1.0f}, {0.0f, 1.0f, 0.0f}, {-1.0f, -0.0f, -0.0f});
    cameraMatrix[2] = faceMatrix({-1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, -1.0f}, {-0.0f, -1.0f, -0.0f});
    cameraMatrix[3] = faceMatrix({-1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, {-0.0f, 1.0f, -0.0f});
    cameraMatrix[4] = faceMatrix({-1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {-0.0f, -0.0f, -1.0f});
    cameraMatrix[5] = faceMatrix({1.0f, -0.0f, -0.0f}, {0.0f, 1.0f, 0.0f}, {-0.0f, -0.0f, 1.0f});
    // Camera(L"CUBEMAP_RENDERER_CAMERA", graphics) (Camera's ctor: the
    // identity matrix, clear colour and depth, colour (0, 0, 0, 1) — the row
    // at 0x1404af0a0 —, depth 1, maxLayer 5, lodMultiplier 1), then
    // isCubeMapCamera = true (+0x38c), fov 90 (0x42b40000), near 0.01
    // (0x3c23d70a), far 350 (0x43af0000), aspectRatio 1 (0x3f800000).
    camera.fov = 90.0f;
    camera.nearPlane = 0.00999999978f;
    camera.farPlane = 350.0f;
    camera.aspectRatio = 1.0f;
    pass.clearMode = CameraClearMode::ColorAndDepth;
    pass.clearColor[0] = pass.clearColor[1] = pass.clearColor[2] = 0.0f;
    pass.clearColor[3] = 1.0f;
    pass.clearDepth = 1.0f;
    pass.maxLayer = 5.0f;
    pass.isCubeMapCamera = true;
}

void CubeMapRenderer::render(CubeMap& cubeMap, Node& root, const core::mat44f& sceneCameraMatrix,
                             const std::function<void(const RenderContext&)>& sceneSkyBox) {
    if (facesPerFrame > 0) {
        for (auto& h : evOnRenderBegin) h(0);
    }
    graphics.state.overrideNoMS = true;
    kgl::kglSetSamplerPS(graphics.samplerStates.samplerLinearSimple, 0);
    graphics.clearTextureSlot(10);
    graphics.currentCubeMap = nullptr;
    for (int n = 0; n < facesPerFrame; ++n) {
        cubeMap.beginFace(currentFace);
        camera.matrix = cameraMatrix[static_cast<std::size_t>(currentFace)];
        camera.matrix.M41 = sceneCameraMatrix.M41;
        camera.matrix.M42 = sceneCameraMatrix.M42;
        camera.matrix.M43 = sceneCameraMatrix.M43;
        pass.skyBox = sceneSkyBox;
        // Camera::render's view of the camera: the projection (vtable +0x10;
        // aspectRatio 1, so the screen's is not used), the view (+0x18), the
        // position, fov, lodMultiplier, near and far.
        pass.matrix = camera.matrix;
        pass.proj = camera.getPerspectiveMatrix(1.0f);
        pass.view = camera.getViewMatrix();
        pass.lod = {{camera.matrix.M41, camera.matrix.M42, camera.matrix.M43}, camera.fov, 1.0f, nullptr};
        pass.nearPlane = camera.nearPlane;
        pass.farPlane = camera.farPlane;
        renderSimple(graphics, pass, root);
        cubeMap.endFace();
        currentFace = currentFace + 1;
        if (currentFace > 5) currentFace = 0;
    }
    kgl::kglSetRenderTargets(nullptr, nullptr);
    cubeMap.generateMips(-1);
    cubeMap.apply(10);
    graphics.currentCubeMap = &cubeMap;
    kgl::kglSetSamplerPS(graphics.samplerStates.samplerAniso, 0);
    graphics.state.overrideNoMS = false;
    if (facesPerFrame > 0) {
        for (auto& h : evOnRenderEnd) h(0);
    }
}

} // namespace oac::render
