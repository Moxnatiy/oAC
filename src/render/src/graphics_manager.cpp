#include "render/graphics_manager.h"

#include "render/gl_renderer.h"
#include "render/pvs_processor.h"

#include "config/ini.h"
#include "core/crt.h"
#include "core/transform.h"

#include <cstdio>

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
    // loadLightingSettings() (CALL at 0x140201a42, earlier in the ctor than
    // the resource store; here after it, which holds the install root the
    // file is read from — nothing between reads the lighting).
    loadLightingSettings();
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
    updateLightingSetttings();
}

void GraphicsManager::loadLightingSettings() { loadLightingSettings("system/cfg/colorCurves.ini"); }

void GraphicsManager::loadLightingSettings(const std::string& path) {
    const auto ini = config::Ini::load((resourceStore->root() / path).string());
    if (!ini) return;
    const int version = ini->getInt("HEADER", "VERSION").value_or(0);
    float mult = 1.0f;
    if (!videoSettings.ppHDREnabled) mult = ini->getFloat("HEADER", "HDR_OFF_MULT").value_or(0.0f);
    constexpr float k255 = 0.00392156886f; // 0x3b808081 (0x1404abae4)
    LightingSettings& l = lightingSettings;
    struct Entry {
        const char* section;
        const char* key;
        core::vec3f* out;
    };
    // The order the binary reads them in.
    const Entry entries[] = {{"HORIZON", "HIGH", &l.horizonHigh}, {"HORIZON", "LOW", &l.horizonLow},
                             {"SKY", "LOW", &l.skyLow},           {"SKY", "HIGH", &l.skyHigh},
                             {"SUN", "LOW", &l.sunLow},           {"SUN", "HIGH", &l.sunHigh},
                             {"AMBIENT", "LOW", &l.ambientLow},   {"AMBIENT", "HIGH", &l.ambientHigh}};
    for (const Entry& e : entries) {
        if (version >= 2) {
            const std::array<float, 4> v = ini->getFloat4(e.section, e.key).value_or(std::array<float, 4>{});
            const float w = v[3];
            *e.out = {w * v[0] * k255 * mult, w * v[1] * k255 * mult, w * v[2] * k255 * mult};
        } else {
            const core::vec3f v = ini->getVector3(e.section, e.key).value_or(core::vec3f{});
            const bool raw = e.out == &l.ambientHigh; // 0x1402041ef: copied unscaled
            *e.out = raw ? v : core::vec3f{v.x * k255, v.y * k255, v.z * k255};
        }
    }
    l.sunAngleGamma = ini->getFloat("HEADER", "ANGLE_GAMMA").value_or(0.0f);
    updateLightingSetttings();
}

void GraphicsManager::updateLightingSetttings() {
    LightingSettings& l = lightingSettings;
    // UCOMISS + JZ: equal, or a NaN.
    auto ucomZero = [](float v) { return !(v < 0.0f) && !(v > 0.0f); };
    if (useCustomSunDirection) {
        l.lightDirection = customSunDirection;
    } else {
        constexpr float k = 0.0174529999f; // 0x3c8ef998 (0x1414196dc)
        const core::mat44f m1 = core::createFromAxisAngle({1.0f, 0.0f, 0.0f}, l.pitchAngle * k);
        // The Z and Y axes go through a normalisation by √1 that leaves
        // them as they are (0x140205261..0x14020528b).
        const core::mat44f m2 = core::createFromAxisAngle({0.0f, 0.0f, 1.0f}, l.angle * k);
        const core::mat44f m3 = core::createFromAxisAngle({0.0f, 1.0f, 0.0f}, l.headingAngle * k);
        const core::mat44f r = core::mulXM(core::mulXM(m1, m2), m3);
        // (0, −1, 0) through r (−1.0f at 0x1404abb9c; the zeros multiplied
        // as the binary does, 0x14020539a..0x14020544b).
        const float zero = 0.0f;
        core::vec3f d{r.M21 * -1.0f + r.M11 * zero + r.M31 * zero + r.M41,
                      r.M22 * -1.0f + r.M12 * zero + r.M32 * zero + r.M42,
                      r.M23 * -1.0f + r.M13 * zero + r.M33 * zero + r.M43};
        const float len = std::sqrt(d.y * d.y + d.x * d.x + d.z * d.z);
        if (!ucomZero(len)) {
            const float inv = 1.0f / len;
            d = {d.x * inv, d.y * inv, d.z * inv};
        }
        l.lightDirection = d;
    }
    CBuffer& cb = sysBuffers.cbLighting;
    const float dir4[4] = {l.lightDirection.x, l.lightDirection.y, l.lightDirection.z, 0.0f};
    cb.set(dir4, 0x0, 0x10);
    // t = −dir.y clamped: above 1 → 1; below 0 or a NaN → 0 (COMISS/JC).
    const float ny = -l.lightDirection.y;
    float t = 0.0f;
    if (ny > 1.0f) t = 1.0f;
    else if (ny >= 0.0f) t = ny;
    const float g = crt::powf(1.0f - t, l.sunAngleGamma); // powf: MSVCR120's (CALL at 0x140205542)
    auto lerp = [g](const core::vec3f& lo, const core::vec3f& hi) {
        return core::vec3f{(lo.x - hi.x) * g + hi.x, (lo.y - hi.y) * g + hi.y, (lo.z - hi.z) * g + hi.z};
    };
    const core::vec3f ambient = lerp(l.ambientLow, l.ambientHigh);
    const core::vec3f sun = lerp(l.sunLow, l.sunHigh);
    const core::vec3f horizon = lerp(l.horizonLow, l.horizonHigh);
    const core::vec3f sky = lerp(l.skyLow, l.skyHigh);
    cb.set(&ambient, 0x10, 0xc);
    const float sun4[4] = {sun.x, sun.y, sun.z, 0.0f};
    cb.set(sun4, 0x20, 0x10);
    cb.set(&horizon, 0x30, 0xc);
    cb.set(&sky, 0x40, 0xc);
    cb.set(&l.fogLinear, 0x5c, 4);
    cb.set(&l.fogBlend, 0x60, 4);
    cb.set(&l.fogColor, 0x64, 0xc);
    cb.set(&l.cloudCover, 0x70, 4);
    cb.set(&l.cloudCutoff, 0x74, 4);
    cb.set(&l.cloudColor, 0x78, 4);
    cb.set(&l.cloudOffset, 0x7c, 4);
    cb.set(&l.saturation, 0x90, 4);
    cb.set(&l.gameTime, 0x94, 4);
}

void GraphicsManager::setShadowMapBias(float a, float b, float c) {
    float v[3] = {a, b, c};
    if (videoSettings.shadowMapSize < 0x7f8) {
        for (float& x : v) x = x * 2.0f;
    }
    if (videoSettings.shadowMapSize < 0x3fc) {
        for (float& x : v) x = x * 2.0f;
    }
    sysBuffers.cbShadowMap.set(v, 0xc0, 0xc);
}

void GraphicsManager::setShadowMapMatrix(int i, const core::mat44f& m) {
    const float t[16] = {m.M11, m.M21, m.M31, m.M41, m.M12, m.M22, m.M32, m.M42,
                         m.M13, m.M23, m.M33, m.M43, m.M14, m.M24, m.M34, m.M44};
    const int offset = i == 0 ? 0 : (i == 1 ? 0x40 : 0x80);
    sysBuffers.cbShadowMap.set(t, offset, 0x40);
}

void GraphicsManager::setShadowMapTexture(int i, kgl::KGLRenderTarget* depth) {
    const unsigned slot = static_cast<unsigned>(i + 6);
    if (depth == nullptr) {
        kgl::kglSetTexture(slot, nullptr);
        return;
    }
    kgl::kglSetTextureRT(slot, depth);
    const float inv = 1.0f / static_cast<float>(kgl::kglRenderTargetGetWidth(depth));
    sysBuffers.cbShadowMap.set(&inv, 0xcc, 4);
}

core::vec3f GraphicsManager::getLDRColor(const core::vec3f& c) const {
    if (videoSettings.ppHDREnabled) return c;
    const float yz = c.z < c.y ? c.y : c.z;
    const float m = c.x <= yz ? yz : c.x;
    if (m <= 1.0f) return c;
    const float inv = 1.0f / m;
    const core::vec3f r{inv * c.x, inv * c.y, inv * c.z};
    std::printf("Converting color: %f %f %f to ldr %f %f %f\n", static_cast<double>(c.x), static_cast<double>(c.y),
                static_cast<double>(c.z), static_cast<double>(r.x), static_cast<double>(r.y), static_cast<double>(r.z));
    return r;
}

float GraphicsManager::getLDRScale(const core::vec3f& c) const {
    if (videoSettings.ppHDREnabled) return 1.0f;
    const float yz = c.z < c.y ? c.y : c.z;
    const float m = c.x <= yz ? yz : c.x;
    if (!(1.0f <= m)) return 1.0f;
    if (yz < c.x) return c.x;
    return yz;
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
