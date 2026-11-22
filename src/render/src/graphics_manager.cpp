#include "render/graphics_manager.h"

#include "render/gl_renderer.h"
#include "render/pvs_processor.h"

#include <cmath>

namespace oac::render {
namespace {

// The transpose: the constant buffers hold column-major matrices (each
// set* above writes M11, M21, M31, M41, M12, …).
core::mat44f transposed(const core::mat44f& m) {
    core::mat44f t;
    t.M11 = m.M11, t.M12 = m.M21, t.M13 = m.M31, t.M14 = m.M41;
    t.M21 = m.M12, t.M22 = m.M22, t.M23 = m.M32, t.M24 = m.M42;
    t.M31 = m.M13, t.M32 = m.M23, t.M33 = m.M33, t.M34 = m.M43;
    t.M41 = m.M14, t.M42 = m.M24, t.M43 = m.M34, t.M44 = m.M44;
    return t;
}

// A general 4×4 inverse (cofactors over the determinant) standing in for
// DirectX::XMMatrixInverse (0x14006c280): the result is the inverse, its
// last bits are not XMMatrixInverse's (its SSE operation order is not
// ported). What XMMatrixInverse gives for a singular matrix is not read;
// zeros here.
core::mat44f inverse(const core::mat44f& m) {
    const float a[16] = {m.M11, m.M12, m.M13, m.M14, m.M21, m.M22, m.M23, m.M24,
                         m.M31, m.M32, m.M33, m.M34, m.M41, m.M42, m.M43, m.M44};
    float inv[16];
    inv[0] = a[5] * a[10] * a[15] - a[5] * a[11] * a[14] - a[9] * a[6] * a[15] + a[9] * a[7] * a[14] + a[13] * a[6] * a[11] - a[13] * a[7] * a[10];
    inv[4] = -a[4] * a[10] * a[15] + a[4] * a[11] * a[14] + a[8] * a[6] * a[15] - a[8] * a[7] * a[14] - a[12] * a[6] * a[11] + a[12] * a[7] * a[10];
    inv[8] = a[4] * a[9] * a[15] - a[4] * a[11] * a[13] - a[8] * a[5] * a[15] + a[8] * a[7] * a[13] + a[12] * a[5] * a[11] - a[12] * a[7] * a[9];
    inv[12] = -a[4] * a[9] * a[14] + a[4] * a[10] * a[13] + a[8] * a[5] * a[14] - a[8] * a[6] * a[13] - a[12] * a[5] * a[10] + a[12] * a[6] * a[9];
    inv[1] = -a[1] * a[10] * a[15] + a[1] * a[11] * a[14] + a[9] * a[2] * a[15] - a[9] * a[3] * a[14] - a[13] * a[2] * a[11] + a[13] * a[3] * a[10];
    inv[5] = a[0] * a[10] * a[15] - a[0] * a[11] * a[14] - a[8] * a[2] * a[15] + a[8] * a[3] * a[14] + a[12] * a[2] * a[11] - a[12] * a[3] * a[10];
    inv[9] = -a[0] * a[9] * a[15] + a[0] * a[11] * a[13] + a[8] * a[1] * a[15] - a[8] * a[3] * a[13] - a[12] * a[1] * a[11] + a[12] * a[3] * a[9];
    inv[13] = a[0] * a[9] * a[14] - a[0] * a[10] * a[13] - a[8] * a[1] * a[14] + a[8] * a[2] * a[13] + a[12] * a[1] * a[10] - a[12] * a[2] * a[9];
    inv[2] = a[1] * a[6] * a[15] - a[1] * a[7] * a[14] - a[5] * a[2] * a[15] + a[5] * a[3] * a[14] + a[13] * a[2] * a[7] - a[13] * a[3] * a[6];
    inv[6] = -a[0] * a[6] * a[15] + a[0] * a[7] * a[14] + a[4] * a[2] * a[15] - a[4] * a[3] * a[14] - a[12] * a[2] * a[7] + a[12] * a[3] * a[6];
    inv[10] = a[0] * a[5] * a[15] - a[0] * a[7] * a[13] - a[4] * a[1] * a[15] + a[4] * a[3] * a[13] + a[12] * a[1] * a[7] - a[12] * a[3] * a[5];
    inv[14] = -a[0] * a[5] * a[14] + a[0] * a[6] * a[13] + a[4] * a[1] * a[14] - a[4] * a[2] * a[13] - a[12] * a[1] * a[6] + a[12] * a[2] * a[5];
    inv[3] = -a[1] * a[6] * a[11] + a[1] * a[7] * a[10] + a[5] * a[2] * a[11] - a[5] * a[3] * a[10] - a[9] * a[2] * a[7] + a[9] * a[3] * a[6];
    inv[7] = a[0] * a[6] * a[11] - a[0] * a[7] * a[10] - a[4] * a[2] * a[11] + a[4] * a[3] * a[10] + a[8] * a[2] * a[7] - a[8] * a[3] * a[6];
    inv[11] = -a[0] * a[5] * a[11] + a[0] * a[7] * a[9] + a[4] * a[1] * a[11] - a[4] * a[3] * a[9] - a[8] * a[1] * a[7] + a[8] * a[3] * a[5];
    inv[15] = a[0] * a[5] * a[10] - a[0] * a[6] * a[9] - a[4] * a[1] * a[10] + a[4] * a[2] * a[9] + a[8] * a[1] * a[6] - a[8] * a[2] * a[5];
    const float det = a[0] * inv[0] + a[1] * inv[4] + a[2] * inv[8] + a[3] * inv[12];
    const float r = det != 0.0f ? 1.0f / det : 0.0f;
    core::mat44f o;
    float* d = &o.M11;
    for (int i = 0; i < 16; ++i) d[i] = inv[i] * r;
    return o;
}

} // namespace

GraphicsManager::GraphicsManager(const VideoSettings& video, const RendererFlags& flags, std::filesystem::path root)
    : videoSettings(video), renderFlags(flags), shaderManager(this, root) {
    // pvsProcessor = new PvsProcessor (operator new(0x9f030)), cube map
    // null — before the event lists, in the ctor (0x140201620).
    pvsProcessor = std::make_unique<PvsProcessor>();
    initCBuffers();
    initSamplerStates();
    // resourceStore = new ResourceStore(this) (operator new(0x20)), after
    // setShadowMapBias in the ctor (0x140201620). Paths resolve against the
    // install root.
    resourceStore = std::make_unique<ResourceStore>(std::move(root));
    // gl = GLRenderer(this, 32 (0x20), true): the full-screen quad's
    // initFullScreenQuad (0x1401feb30) is not ported.
    gl = new GLRenderer(this, 32, false);
}

GraphicsManager::~GraphicsManager() {
    for (GLRenderer* r : glRenderers) delete r;
    delete gl;
    shaderManager.cleanup();
    for (kgl::KGLSampler* s : {samplerStates.samplerAniso, samplerStates.samplerLinearShadow, samplerStates.samplerShadow,
                               samplerStates.samplerPoint, samplerStates.samplerPointClamp, samplerStates.samplerLinearSimple,
                               samplerStates.samplerLinearClamp}) {
        if (s != nullptr) kgl::kglDestroySampler(s);
    }
}

void GraphicsManager::initCBuffers() {
    sysBuffers.cbCamera.init(0, 0xe0);
    sysBuffers.cbPerObject.init(1, 0x40);
    CBuffer& l = sysBuffers.cbLighting;
    l.init(2, 0xa0);
    // 0x20: lightingSettings.lightColor — LightingSettings' ctor is not
    // read: left zero (not measured).
    // 0x00: (1, −1, 0) normalised: 1/sqrtf(2) (0x3f800000 / sqrt(0x40000000)),
    // y = that · −1, z = that · 0.
    const float s2 = std::sqrt(2.0f);
    float dir[3] = {1.0f, -1.0f, 0.0f};
    if (s2 != 0.0f) {
        dir[0] = 1.0f / s2;
        dir[2] = dir[0] * 0.0f;
        dir[1] = dir[0] * -1.0f;
    }
    l.set(dir, 0, 12);
    // 0x10: (0.4, 0.4, 0.4, 1) — 0x3ecccccd ×3, 0x3f800000.
    const float c10[4] = {0.400000006f, 0.400000006f, 0.400000006f, 1.0f};
    l.set(c10, 0x10, 16);
    // 0x40: 0x3e909091, 0x3edcdcdd, 0x3f34b4b5, 0x3f800000.
    const float c40[4] = {0.282352954f, 0.431372553f, 0.70588237f, 1.0f};
    // 0x30: 0x3f40c0c1, 0x3f48c8c9, 0x3f73f3f4, 0x3f800000.
    const float c30[4] = {0.752941191f, 0.784313738f, 0.952941179f, 1.0f};
    l.set(c40, 0x40, 16);
    l.set(c30, 0x30, 16);
    const float f50 = 2.0f;     // 0x40000000
    const float f80 = 0.0f;
    const float f84 = 10000.0f; // 0x461c4000
    const float f88 = 400.0f;   // 0x43c80000
    const float f8c = 500.0f;   // 0x43fa0000
    const float f90 = 1.0f;     // 0x3f800000
    l.set(&f50, 0x50, 4);
    l.set(&f80, 0x80, 4);
    l.set(&f84, 0x84, 4);
    l.set(&f88, 0x88, 4);
    l.set(&f8c, 0x8c, 4);
    l.set(&f90, 0x90, 4);
    sysBuffers.cbShadowMap.init(3, 0xd0);
    sysBuffers.cbCamera.isSystem = true;
    sysBuffers.cbLighting.isSystem = true;
    sysBuffers.cbPerObject.isSystem = true;
    sysBuffers.cbShadowMap.isSystem = true;
}

void GraphicsManager::initSamplerStates() {
    samplerStates.samplerAniso = kgl::kglCreateSampler(0, 0, static_cast<unsigned>(videoSettings.anisotropic), renderFlags.mipLodBias);
    samplerStates.samplerShadow = kgl::kglCreateSampler(3, 1, 0, 0.0f);
    samplerStates.samplerPoint = kgl::kglCreateSampler(2, 0, 0, 0.0f);
    samplerStates.samplerPointClamp = kgl::kglCreateSampler(2, 1, 0, 0.0f);
    samplerStates.samplerLinearClamp = kgl::kglCreateSampler(1, 1, 0, 0.0f);
    samplerStates.samplerLinearShadow = kgl::kglCreateSampler(1, 0, 0, 0.0f);
    samplerStates.samplerLinearSimple = kgl::kglCreateSampler(1, 0, 0, 0.0f);
    setSamplerState();
}

void GraphicsManager::setSamplerState() {
    kgl::kglSetSamplerPS(samplerStates.samplerAniso, 0);
    kgl::kglSetSamplerPS(samplerStates.samplerShadow, 1);
    kgl::kglSetSamplerPS(samplerStates.samplerPoint, 2);
    kgl::kglSetSamplerPS(samplerStates.samplerPointClamp, 4);
    kgl::kglSetSamplerPS(samplerStates.samplerLinearShadow, 3);
    kgl::kglSetSamplerPS(samplerStates.samplerLinearSimple, 5);
}

void GraphicsManager::overrideSamplerState(SamplerState s) {
    if (s == eDefaultSampler) kgl::kglSetSamplerPS(samplerStates.samplerLinearSimple, 5);
    if (s == eLinearClamped) kgl::kglSetSamplerPS(samplerStates.samplerLinearClamp, 5);
}

void GraphicsManager::beginScene() {
    kgl::kglSetDefaultState();
    state.cullMode = eCullNone;
    state.depthState = eDepthNormal;
    if (state.blendMode != eOpaque) {
        kgl::kglSetBlendState(0);
        state.blendMode = eOpaque;
    }
    if (videoSettings.aaSamples == 1 || !videoSettings.ppHDREnabled) {
        kgl::kglSetRenderTargets(kgl::kglGetScreenRenderTarget(), kgl::kglGetScreenDepthTarget());
    }
    setSamplerState();
    setViewport(0, 0, videoSettings.width, videoSettings.height);
}

void GraphicsManager::setViewport(int x, int y, int width, int height) {
    const float h = static_cast<float>(height);
    kgl::kglSetViewport(static_cast<float>(x), static_cast<float>(y), static_cast<float>(width), h);
    const float invW = 1.0f / static_cast<float>(width);
    const float invH = 1.0f / h;
    CBuffer& l = sysBuffers.cbLighting;
    l.set(&invW, 0x54, 4);
    l.set(&invH, 0x58, 4);
    l.touch();
}

void GraphicsManager::setScreenRenderTargets() {
    kgl::KGLRenderTarget* color = kgl::kglGetScreenRenderTarget();
    kgl::KGLRenderTarget* depth = kgl::kglGetScreenDepthTarget();
    if (videoSettings.aaSamples != 1 && videoSettings.ppHDREnabled) depth = nullptr;
    kgl::kglSetRenderTargets(color, depth);
    setViewport(0, 0, videoSettings.width, videoSettings.height);
}

CBuffer* GraphicsManager::getCBuffer(const std::string& name) {
    if (name == "cbCamera") return &sysBuffers.cbCamera;
    if (name == "cbLighting") return &sysBuffers.cbLighting;
    if (name == "cbShadowMaps") return &sysBuffers.cbShadowMap;
    if (name == "cbPerObject") return &sysBuffers.cbPerObject;
    auto it = cBuffersMap.find(name);
    return it != cBuffersMap.end() ? it->second : nullptr;
}

void GraphicsManager::commitShaderChanges() {
    sysBuffers.cbCamera.commit();
    sysBuffers.cbLighting.commit();
    sysBuffers.cbPerObject.commit();
    sysBuffers.cbShadowMap.commit();
}

void GraphicsManager::setShader(Shader* s) {
    if (s != state.shader) {
        s->apply();
        state.shader = s;
    }
}

void GraphicsManager::setProjectionMatrix(const core::mat44f& m) {
    const core::mat44f t = transposed(m);
    sysBuffers.cbCamera.set(&t, 0x40, 0x40);
    state.projectionMatrix = m;
}

void GraphicsManager::setViewMatrix(const core::mat44f& m) {
    state.viewMatrix = m;
    const core::mat44f t = transposed(m);
    sysBuffers.cbCamera.set(&t, 0, 0x40);
    // XMMatrixMultiply(view, projection) (0x140204ef9: the view in XMM0–3,
    // the projection through RDX), XMMatrixInverse, stored transposed
    // (0x140204f2a..: each row's x, y, z, w to 0x80 + 4·row + 16·column).
    const core::mat44f inv = inverse(core::mul(state.viewMatrix, state.projectionMatrix));
    const core::mat44f it = transposed(inv);
    sysBuffers.cbCamera.set(&it, 0x80, 0x40);
}

void GraphicsManager::setWorldMatrix(const core::mat44f& m) {
    state.worldMatrix = m;
    const core::mat44f t = transposed(m);
    sysBuffers.cbPerObject.set(&t, 0, 0x40);
}

void GraphicsManager::setScreenSpaceMode() {
    // 0x1402048e0: M11 = 2 (0x40000000) / W, M22 = 2 / −H, M33 = −0.5
    // (0xbf000000), M41 = W / −W, M42 = H / H, M43 = 0.5 (0x3f000000),
    // M44 = 1; the rest 0.
    const float W = static_cast<float>(videoSettings.width);
    const float H = static_cast<float>(videoSettings.height);
    core::mat44f p;
    p.M11 = 2.0f / W;
    p.M22 = 2.0f / -H;
    p.M33 = -0.5f;
    p.M41 = W / -W;
    p.M42 = H / H;
    p.M43 = 0.5f;
    p.M44 = 1.0f;
    setProjectionMatrix(p);
    setViewMatrix(core::mat44f{});
    setWorldMatrix(core::mat44f{});
}

void GraphicsManager::setTexture(int slot, kgl::KGLTexture* texture) {
    auto& cur = state.textures[static_cast<std::size_t>(slot)];
    if (texture == nullptr) {
        if (cur != nullptr) kgl::kglSetTexture(static_cast<unsigned>(slot), nullptr);
    } else if (texture != cur) {
        kgl::kglSetTexture(static_cast<unsigned>(slot), texture);
    }
    cur = texture;
}

void GraphicsManager::clearTextureSlot(int slot) {
    auto& cur = state.textures[static_cast<std::size_t>(slot)];
    if (cur != nullptr) kgl::kglSetTexture(static_cast<unsigned>(slot), nullptr);
    cur = nullptr;
}

void GraphicsManager::setBlendMode(BlendMode m) {
    if (state.blendMode != m) {
        kgl::kglSetBlendState(static_cast<unsigned>(m));
        state.blendMode = m;
    }
}

void GraphicsManager::setDepthMode(DepthMode m) {
    if (state.depthState != m) {
        // eDepthNormal → 0, eDepthNoWrite → 1, eDepthOff → 2,
        // eDepthLessEqual → 3; any other value does nothing.
        if (m < eDepthNormal || m > eDepthLessEqual) return;
        kgl::kglSetDepthState(static_cast<unsigned>(m));
        state.depthState = m;
    }
}

void GraphicsManager::setCullMode(CullMode m) {
    if (state.overrideNoMS && m == eCullFront) m = eCullFrontNoMS;
    if (m != state.cullMode) {
        kgl::kglSetCullState(static_cast<unsigned>(m));
        state.cullMode = m;
    }
}

void GraphicsManager::resetRenderStates() {
    state.blendMode = eOpaque;
    kgl::kglSetBlendState(0);
    state.cullMode = eCullFront;
    kgl::kglSetCullState(0);
    state.depthState = eDepthNormal;
    kgl::kglSetDepthState(0);
    state.material = nullptr;
    state.overrideNoMS = false;
    state.shader = nullptr;
    state.textures.fill(nullptr);
}

GLRenderer* GraphicsManager::createGLRenderer(unsigned maxVertices) {
    auto* r = new GLRenderer(this, maxVertices, false);
    glRenderers.push_back(r);
    return r;
}

} // namespace oac::render
