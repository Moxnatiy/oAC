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
class CubeMap;
class RenderTarget;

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
    int shadowMapSize = 2048;   // 0x24 (video.ini [VIDEO] SHADOW_MAP_SIZE, 0 → 2048)
    int worldDetail = 5;        // 0x34 (video.ini [ASSETTOCORSA] WORLD_DETAIL)
    bool ppHDREnabled = false;  // 0x38
};

// LightingSettings (acs.pdb, 0xb4). The ctor's values (0x140201da0; bits
// from its immediates): direction (0, −1, 0); lightColor (1, 0.97
// 0x3f7851ec, 0.92 0x3f6b851f); every horizon/sky/sun/ambient colour 1;
// angle and headingAngle 0, pitchAngle 45; fog (0.1 0x3dcccccd, 0.7
// 0x3f333333, 0.9 0x3f666666), fogLinear 2000, fogBlend 0.5; clouds cover
// 0.6 (0x3f19999a), cutoff 0.7, colour 0.2 (0x3e4ccccd), offset 0;
// saturation 1, gameTime 0, sunAngleGamma 1.
struct LightingSettings {
    core::vec3f lightDirection{0.0f, -1.0f, 0.0f};      // 0x0
    core::vec3f lightColor{1.0f, 0.970000029f, 0.920000017f}; // 0xc
    core::vec3f horizonLow{1.0f, 1.0f, 1.0f};           // 0x18
    core::vec3f horizonHigh{1.0f, 1.0f, 1.0f};          // 0x24
    core::vec3f skyLow{1.0f, 1.0f, 1.0f};               // 0x30
    core::vec3f skyHigh{1.0f, 1.0f, 1.0f};              // 0x3c
    core::vec3f sunLow{1.0f, 1.0f, 1.0f};               // 0x48
    core::vec3f sunHigh{1.0f, 1.0f, 1.0f};              // 0x54
    float angle = 0.0f;                                 // 0x60
    float headingAngle = 0.0f;                          // 0x64
    float pitchAngle = 45.0f;                           // 0x68
    core::vec3f ambientLow{1.0f, 1.0f, 1.0f};           // 0x6c
    core::vec3f ambientHigh{1.0f, 1.0f, 1.0f};          // 0x78
    core::vec3f fogColor{0.100000001f, 0.699999988f, 0.899999976f}; // 0x84
    float fogLinear = 2000.0f;                          // 0x90
    float fogBlend = 0.5f;                              // 0x94
    float cloudCover = 0.600000024f;                    // 0x98
    float cloudCutoff = 0.699999988f;                   // 0x9c
    float cloudColor = 0.200000003f;                    // 0xa0
    float cloudOffset = 0.0f;                           // 0xa4
    float saturation = 1.0f;                            // 0xa8
    float gameTime = 0.0f;                              // 0xac
    float sunAngleGamma = 1.0f;                         // 0xb0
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
    // HDR; the samplers; the viewport over the video size; the stats
    // zeroed (not kept here); updateLightingSetttings. Not ported: the GPU
    // profiler's frame.
    void beginScene();

    // loadLightingSettings(path) (0x140203250): the file (INIReader; not
    // there → nothing). [HEADER] VERSION; mult = 1, or [HEADER]
    // HDR_OFF_MULT when ppHDREnabled is off. VERSION ≥ 2: each of HORIZON,
    // SKY, SUN, AMBIENT × HIGH, LOW a getFloat4 (r, g, b, w) → each channel
    // ((w·c)·(1/255))·mult (1/255 = 0x3b808081 at 0x1404abae4). VERSION <
    // 2: getFloat3 · (1/255), no mult — and AMBIENT HIGH taken raw
    // (0x1402041ef). Then [HEADER] ANGLE_GAMMA → sunAngleGamma, and
    // updateLightingSetttings.
    void loadLightingSettings(const std::string& path);
    // loadLightingSettings() (0x1402042b0): "system/cfg/colorCurves.ini".
    void loadLightingSettings();
    // updateLightingSetttings (sic, 0x140205190): the light direction —
    // customSunDirection when useCustomSunDirection, else (0, −1, 0)
    // through createFromAxisAngle((1,0,0), pitch·k) · ((0,0,1), angle·k) ·
    // ((0,1,0), heading·k) (k = 0.0174530 0x3c8ef998; XMMatrixMultiply),
    // normalised; then g = powf(1 − clamp(−dir.y, 0, 1), sunAngleGamma)
    // and cbLighting: 0x00 dir (w 0), 0x10 ambient, 0x20 sun (w 0), 0x30
    // horizon, 0x40 sky — each (low − high)·g + high — 0x5c fogLinear,
    // 0x60 fogBlend, 0x64 fogColor, 0x70 cloudCover, 0x74 cloudCutoff, 0x78
    // cloudColor, 0x7c cloudOffset, 0x90 saturation, 0x94 gameTime.
    void updateLightingSetttings();
    // setShadowMapBias(a, b, c) (0x140204a40): shadowMapSize < 2040 → each
    // ×2 (2.0 at 0x1404a6864); < 1020 → ×2 again; cbShadowMap 0xc0 ← (a,
    // b, c).
    void setShadowMapBias(float a, float b, float c);
    // setShadowMapMatrix(i, m) (0x140204af0): mᵀ into cbShadowMap at 0x00
    // (i 0), 0x40 (1), else 0x80.
    void setShadowMapMatrix(int i, const core::mat44f& m);
    // setShadowMapTexture(i, rt) (0x140204bf0): a target → its depth at
    // pixel slot 6 + i (kglSetTextureRT) and cbShadowMap 0xcc = 1/width;
    // none → kglSetTexture(6 + i, null).
    void setShadowMapTexture(int i, kgl::KGLRenderTarget* depth);
    // setCustomSunDirection(v) (0x140204560): customSunDirection = v (the
    // flag is not touched).
    void setCustomSunDirection(const core::vec3f& v) { customSunDirection = v; }
    // getLDRColor(c) (0x140202a70): with HDR on, c; else m = the largest
    // channel (as the binary's compares pick it); m ≤ 1 → c; else c / m
    // as (1/m)·c, printing "Converting color: %f %f %f to ldr %f %f %f".
    core::vec3f getLDRColor(const core::vec3f& c) const;
    // getLDRScale(c) (0x140202bb0): HDR on → 1; else max(1, the largest
    // channel).
    float getLDRScale(const core::vec3f& c) const;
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
    // setRenderTarget(rt) (0x140204760): null → the screen's colour and
    // depth, the viewport over the video size; a colour without a depth →
    // kglSetRenderTarget(colour); else kglSetRenderTargets(colour or null,
    // depth), the viewport over the target's width and height — neither
    // viewport while suspendViewportUpdateOnSetRenderTarget (+0x130).
    void setRenderTarget(const RenderTarget* rt);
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
    // mᵀ; with a camera its matrix's translation (M41..M43) at 0xc0, its
    // nearPlane 0xd0, farPlane 0xd4, fov 0xd8; then 0x80 =
    // (XMMatrixInverse(XMMatrixMultiply(view, projection)))ᵀ.
    struct ViewCamera {
        core::vec3f position;
        float nearPlane = 0.0f, farPlane = 0.0f, fov = 0.0f;
    };
    void setViewMatrix(const core::mat44f& m, const ViewCamera* camera = nullptr);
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

    bool useCustomSunDirection = false;                 // 0x8
    VideoSettings videoSettings;                        // 0x10
    LightingSettings lightingSettings;                  // 0x74
    core::vec3f customSunDirection;                     // 0x388
    RendererFlags renderFlags;                          // 0x128
    bool suspendViewportUpdateOnSetRenderTarget = false; // 0x130: read by setRenderTarget; who sets it is not read
    std::unique_ptr<PvsProcessor> pvsProcessor;         // 0x140: new PvsProcessor (0x9f030) in the ctor
    CubeMap* currentCubeMap = nullptr;                  // 0x148: set by CubeMapRenderer::render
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
