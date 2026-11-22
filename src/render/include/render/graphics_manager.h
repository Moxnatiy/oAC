#pragma once

// KunosSim's GraphicsManager (acs.pdb, 0x4e0 bytes): the render states, the
// system constant buffers, the samplers, the shaders and the GL renderers
// over kgl (docs/functions/KunosSim.md). Ported: what the 2D layer goes
// through — the frame, the matrices, the states, textures, shaders. Not
// ported: the lighting settings' loading (loadLightingSettings,
// updateLightingSetttings), the GPU profiler, the PVS, cube maps, render
// targets as KunosSim's RenderTarget class, the stats.

#include "core/math.h"
#include "kgl/kgl.h"
#include "render/cbuffer.h"
#include "render/resource_store.h"
#include "render/shader_manager.h"

#include <array>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace oac::render {

class GLRenderer;
class PvsProcessor;

// acs.pdb's enums.
enum CullMode { eCullFront = 0, eCullBack = 1, eCullNone = 2, eCullBiased = 3, eCullWireFrame = 4, eCullFrontNoMS = 5 };
enum BlendMode { eOpaque = 0, eAlphaBlend = 1, eAlphaToCoverage = 2 };
enum DepthMode { eDepthNormal = 0, eDepthNoWrite = 1, eDepthOff = 2, eDepthLessEqual = 3 };
enum SamplerState { eDefaultSampler = 0, eLinearClamped = 1 };

// VideoSettings (0x50 bytes): the fields the ported part reads.
struct VideoSettings {
    int aaSamples = 1;          // 0x0
    int width = 0;              // 0x4
    int height = 0;             // 0x8
    int anisotropic = 0;        // 0x1c
    bool ppHDREnabled = false;  // 0x38
};

// RendererFlags (8 bytes).
struct RendererFlags {
    int maxFrameLatency = 0; // 0x0: not used yet
    float mipLodBias = 0.0f; // 0x4
};

// RenderState (0x1f8 bytes).
struct RenderState {
    std::array<kgl::KGLTexture*, 32> textures{}; // 0x0: maxTextureNumber 32
    CullMode cullMode = eCullFront;              // 0x100
    BlendMode blendMode = eOpaque;               // 0x104
    DepthMode depthState = eDepthNormal;         // 0x108
    void* material = nullptr;                    // 0x110: Material*, not ported
    core::mat44f projectionMatrix;               // 0x118
    core::mat44f viewMatrix;                     // 0x158
    core::mat44f worldMatrix;                    // 0x198
    Shader* shader = nullptr;                    // 0x1d8
    void* currentRenderTarget = nullptr;         // 0x1e0: not used yet
    void* currentDepth = nullptr;                // 0x1e8: not used yet
    bool overrideNoMS = false;                   // 0x1f0
};

// SamplerStates (0x38 bytes).
struct SamplerStates {
    kgl::KGLSampler* samplerAniso = nullptr;        // 0x0
    kgl::KGLSampler* samplerLinearShadow = nullptr; // 0x8
    kgl::KGLSampler* samplerShadow = nullptr;       // 0x10
    kgl::KGLSampler* samplerPoint = nullptr;        // 0x18
    kgl::KGLSampler* samplerPointClamp = nullptr;   // 0x20
    kgl::KGLSampler* samplerLinearSimple = nullptr; // 0x28
    kgl::KGLSampler* samplerLinearClamp = nullptr;  // 0x30
};

// SystemCBuffers (0xa0 bytes).
struct SystemCBuffers {
    CBuffer cbCamera;    // 0x0: slot 0, 0xe0 bytes
    CBuffer cbPerObject; // 0x28: slot 1, 0x40 bytes
    CBuffer cbLighting;  // 0x50: slot 2, 0xa0 bytes
    CBuffer cbShadowMap; // 0x78: slot 3, 0xd0 bytes ("cbShadowMaps" in the shaders)
};

class GraphicsManager {
public:
    // The ctor's part (0x140201620) after kglInit: initCBuffers,
    // initSamplerStates, then `gl` = GLRenderer(this, 32, true). kglInit
    // itself is the caller's (kgl::kglInit), as are the window and the
    // swapchain. `root`: the install (the original's working directory).
    GraphicsManager(const VideoSettings& video, const RendererFlags& flags, std::filesystem::path root);
    ~GraphicsManager();
    GraphicsManager(const GraphicsManager&) = delete;
    GraphicsManager& operator=(const GraphicsManager&) = delete;

    // beginScene() (0x140202580): kglSetDefaultState; cull none, depth
    // normal, blend opaque; the screen's targets unless aaSamples ≠ 1 with
    // HDR; the samplers; the viewport over the video size. Not ported: the
    // GPU profiler's frame, the stats, updateLightingSetttings.
    void beginScene();
    // endScene() (0x140202850): the "END_FRAME" query and kglSwapBuffers —
    // here the caller's submit; nothing left to do but the profiler (not
    // ported).
    void endScene() {}

    // setViewport(x, y, w, h) (0x140204ff0): kglSetViewport, and cbLighting
    // 0x54 = 1/w, 0x58 = 1/h (1.0f, 0x3f800000, over the float), touched.
    void setViewport(int x, int y, int width, int height);
    // setScreenRenderTargets() (0x140204880): the screen and its depth (no
    // depth when aaSamples ≠ 1 with HDR), the viewport over the video size.
    void setScreenRenderTargets();
    // clearRenderTarget(rgba) (0x140202640), clearRenderTargetDepth(d)
    // (0x140202650).
    void clearRenderTarget(const float* rgba) { kgl::kglClearColor(rgba); }
    void clearRenderTargetDepth(float d) { kgl::kglClearDepth(d); }

    // getCBuffer(name) (0x1402028f0): "cbCamera", "cbLighting",
    // "cbShadowMaps", "cbPerObject" → the system buffers; else cBuffersMap's,
    // else null.
    CBuffer* getCBuffer(const std::string& name);
    // commitShaderChanges() (0x1402026a0): cbCamera, cbLighting,
    // cbPerObject, cbShadowMap committed in that order.
    void commitShaderChanges();
    // getShader(name) (0x140202c60): the shader manager's.
    Shader* getShader(const std::string& name) { return shaderManager.getShader(name); }
    // setShader(s) (0x140204a00): applied when it differs from the state's.
    void setShader(Shader* s);

    // setProjectionMatrix(m) (0x140204660): cbCamera 0x40 = mᵀ; the state's.
    void setProjectionMatrix(const core::mat44f& m);
    // setViewMatrix(m, camera) (0x140204d00): the state's; cbCamera 0x00 =
    // mᵀ; with a camera its position (0xc0), near, far, fov (0xd0..0xd8) —
    // cameras are not ported, none is passed; 0x80 = (inverse(view ·
    // projection))ᵀ.
    void setViewMatrix(const core::mat44f& m);
    // setWorldMatrix(m) (0x1402050a0): the state's; cbPerObject 0x00 = mᵀ.
    void setWorldMatrix(const core::mat44f& m);
    const core::mat44f& getProjectionMatrix() const { return state.projectionMatrix; } // 0x140202c30
    const core::mat44f& getViewMatrix() const { return state.viewMatrix; }             // 0x140202cc0
    const core::mat44f& getWorldMatrix() const { return state.worldMatrix; }           // 0x140202cf0
    // setScreenSpaceMode() (0x1402048e0): the projection maps the video
    // size's pixels (y down) to clip space; view and world identity.
    void setScreenSpaceMode();

    // setTexture(slot, texture) (0x140204c70): kglSetTexture when it
    // differs from the state's; a null texture unbinds a bound slot.
    void setTexture(int slot, kgl::KGLTexture* texture);
    // clearTextureSlot(slot) (0x140202660).
    void clearTextureSlot(int slot);
    // setBlendMode (0x1402044e0), setDepthMode (0x140204580), setCullMode
    // (0x140204510; front becomes FrontNoMS under overrideNoMS): kgl's state
    // when it differs from the state's.
    void setBlendMode(BlendMode m);
    void setDepthMode(DepthMode m);
    void setCullMode(CullMode m);
    // resetRenderStates() (0x140204440): blend opaque, cull front, depth
    // normal (each set in kgl), no material, overrideNoMS false, no shader,
    // the 32 texture slots forgotten (not unbound).
    void resetRenderStates();

    // initSamplerStates (0x140203180), setSamplerState (0x140204800),
    // overrideSamplerState (0x140204410).
    void initSamplerStates();
    void setSamplerState();
    void overrideSamplerState(SamplerState s);

    // createGLRenderer(maxVertices) (0x140202710): a new GLRenderer without
    // the full-screen quad, kept in glRenderers.
    GLRenderer* createGLRenderer(unsigned maxVertices);
    // getGL() (0x1400244d0).
    GLRenderer* getGL() const { return gl; }

    VideoSettings videoSettings;                        // 0x10
    RendererFlags renderFlags;                          // 0x128
    bool suspendViewportUpdateOnSetRenderTarget = false; // 0x130: not used yet
    std::unique_ptr<PvsProcessor> pvsProcessor;         // 0x140: new PvsProcessor (0x9f030) in the ctor
    kgl::KGLTexture* currentCubeMap = nullptr;          // 0x148: CubeMap* (cube maps not ported)
    std::unique_ptr<ResourceStore> resourceStore;       // 0x180
    RenderState state;                                  // 0x188
    GLRenderer* gl = nullptr;                           // 0x380
    std::vector<GLRenderer*> glRenderers;               // 0x3b0
    SamplerStates samplerStates;                        // 0x3d0
    SystemCBuffers sysBuffers;                          // 0x408
    std::map<std::string, CBuffer*> cBuffersMap;        // 0x4a8: who fills it is not read
    ShaderManager shaderManager;                        // 0x4b8

private:
    // initCBuffers() (0x140202d20).
    void initCBuffers();
};

} // namespace oac::render
