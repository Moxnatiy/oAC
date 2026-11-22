// src/yebis on the recording device (docs/functions/yebis.md): the device
// states of PPFX::IGPUDevice. The line-by-line check against the original
// is yebis_probe with an oracle log (captures/, not in git); this test
// holds the decoded rules.

#include "check.h"

#include <cmath>
#include "yebis/d3d_recorder.h"
#include "yebis/d3d_log.h"
#include "yebis/depth_of_field.h"
#include "yebis/gpu_device.h"
#include "yebis/gpu_format.h"
#include "yebis/gpu_math.h"
#include "yebis/post_effect_init.h"
#include "yebis/render_glare.h"
#include "yebis/render_texture_array.h"
#include "yebis/texture_luminance.h"
#include "yebis/texture_util.h"

#include <string>

using namespace oac::yebis;

namespace {

int count(const d3d::Recorder& r, const std::string& prefix) {
    int n = 0;
    for (const auto& l : r.lines()) n += l.rfind(prefix, 0) == 0;
    return n;
}

bool has(const d3d::Recorder& r, const d3d::Object* o, const std::string& text) {
    const std::string name = r.nameOf(o);
    for (const auto& l : r.lines())
        if (l.find(" " + name + " ") != std::string::npos) return l.find(text) != std::string::npos;
    return false;
}

} // namespace

int main() {
    d3d::Recorder rec;
    GPUDevice dev(rec);
    CHECK(dev.createDeviceStates());

    // 1 default + 30 valid render-state modes; 16 samplers; one depth state.
    CHECK(count(rec, "CreateBlendState ") == 31 && count(rec, "CreateRasterizerState ") == 31);
    CHECK(count(rec, "CreateSamplerState ") == 16 && count(rec, "CreateDepthStencilState ") == 1);
    CHECK(rec.lines()[0].rfind("CreateRasterizerState RS#0 ", 0) == 0);
    CHECK(rec.lines()[1].rfind("CreateDepthStencilState DSS#0 depth=0 write=0 func=8", 0) == 0);

    // Invalid modes make nothing: blend 5..7, mask 3.
    CHECK(dev.renderStateBlend(5) == nullptr && dev.renderStateBlend(3 << 3) == nullptr);
    // Mode 1: SRC_ALPHA / INV_SRC_ALPHA, all channels; mode 2 | mask 2: ONE/ONE, alpha only.
    CHECK(has(rec, dev.renderStateBlend(1), "[0:1 5,6,1 5,6,1 m=0xf]"));
    CHECK(has(rec, dev.renderStateBlend(2 | (2 << 3)), "[0:1 2,2,1 2,2,1 m=0x8]"));
    CHECK(has(rec, dev.renderStateBlend(4 | (1 << 3)), "[0:1 2,14,1 2,14,1 m=0x7]"));
    // Bit 5: the scissor test.
    CHECK(has(rec, dev.renderStateRasterizer(0x20), "scissor=1") && has(rec, dev.renderStateRasterizer(0), "scissor=0"));
    // Samplers: filter in bits 0..1, address in bits 2..3, W always clamp.
    CHECK(has(rec, dev.samplerState(0), "filter=0x14 addr=4,4,3"));
    CHECK(has(rec, dev.samplerState(1 | (3 << 2)), "filter=0x0 addr=1,1,3"));
    CHECK(has(rec, dev.samplerState(3 | (1 << 2)), "filter=0x15 addr=3,3,3"));
    CHECK(has(rec, dev.samplerState(2), "lod=00000000(0)..7f7fffff(3.40282e+38)"));

    // InitializeDevice on a 640x480 back buffer given as the framebuffer:
    // its surface (two format queries), bound with a viewport of its size.
    {
        d3d::Recorder r;
        d3d::Texture2DDesc t{};
        t.width = 640;
        t.height = 480;
        t.mipLevels = 1;
        t.arraySize = 1;
        t.format = 28;
        t.sampleDesc.count = 1;
        t.bindFlags = d3d::kBindRenderTarget;
        d3d::RenderTargetView* rtv = r.appRenderTargetView("bb", r.appTexture2D("bbTex", t));
        GPUDevice d(r);
        GPUDeviceParameters p;
        p.framebuffer = rtv;
        CHECK(d.initializeDevice(&p));
        const auto& l = r.lines();
        CHECK(l.size() == 83);
        CHECK(l[79] == "CheckFormatSupport fmt=28 -> 0xffffffff" && l[80] == l[79]);
        CHECK(l[81] == "OMSetRenderTargets [bb] null");
        CHECK(l[82] == "RSSetViewports 1 00000000(0),00000000(0),44200000(640),43f00000(480),00000000(0),3f800000(1)");
        CHECK(d.backBuffer() && d.depthStencil() == nullptr);
        CHECK(d.backBuffer()->pixelDesc().width == 640 && d.backBuffer()->omCount() == 1);
        // No viewport bound: the parameters' size stays 0 (the original reads its uninitialised stack).
        CHECK(d.parameters().width == 0);
        // Every D3D11 bit set (the recorder's answer): RT 1, DS 2, 2D 0x10000000, cube 0x20000000,
        // 3D 0x40000000, 2D 0x20000, blendable 0x80000; sRGB adds 0x50000 and 0x40000.
        CHECK(d.getDeviceFormatSupport(6, 28) == 0x700a0003u);
        CHECK(d.getDeviceFormatSupport(6, 29) == 0x700f0003u && d.getDeviceFormatSupport(1, 28) == 0);
    }
    // Textures: a render target is stored TYPELESS with a view of the
    // requested format and a render-target view per level; a plain texture
    // has shader-resource binding only, a full chain when levels is 0.
    {
        d3d::Recorder r;
        GPUDevice d(r);
        GPUTexture* rt = d.createTexture(16, 16, 1, kTextureRenderTarget, 28, 0, 0, 0);
        CHECK(rt && rt->levelCount() == 1 && rt->pixelDesc().format == 28);
        CHECK(r.lines()[0] == "CreateTexture2D T2D#0 16x16 mips=1 arr=1 fmt=27 ms=1/0 usage=0 bind=0x28 cpu=0x0 misc=0x0 init=none");
        CHECK(r.lines()[1] == "CreateShaderResourceView SRV#0 of T2D#0 fmt=28 dim=4 mip=0 mips=1");
        CHECK(r.lines()[4] == "CreateRenderTargetView RTV#0 of T2D#0 fmt=28 dim=4 mip=0");
        CHECK(r.lines().size() == 7);
        GPUTexture* full = d.createTexture(256, 256, 0, 0, 28, 0, 0, 0);
        CHECK(full && full->levelCount() == 9 && full->level(8)->pixelDesc().width == 1);
        CHECK(r.lines().size() == 7 + 2 + 2 + 9 * 2);
        CHECK(d.createTexture(0, 4, 1, 0, 28, 0, 0, 0) == nullptr);
        CHECK(d.createTexture(4, 4, 1, 0, 28, 4, 0, 0) == nullptr); // multisampled: refused
    }

    // The dither texture's bytes (the original's blob, FNV-1a 64).
    {
        const auto t = ditherTexels();
        CHECK(d3d::fnv1a(t.data(), t.size()) == 0x67613f37d49cc925ull);
        CHECK(t[0] == 0x07 && t[4] == 0x87 && t[5] == 0x07 && t[63] == 0x57);
        d3d::Recorder r;
        GPUDevice d(r);
        GPUTexture* tex = createDitherTexture(d);
        CHECK(tex && tex->samplerStateMode() == 0xd);
        CHECK(r.lines().back() == "UpdateSubresource T2D#0 sub=0 box=null row=16 depth=0 blob#0:64:67613f37d49cc925");
    }
    // Build2DMipmaps on a synthetic 8×4 image: a 2×2 box per level with the
    // bias 2.0 below a larger side of 4 and the dither matrix from 4 up.
    {
        d3d::Recorder r;
        GPUDevice d(r);
        GPUTexture* t = d.createTexture(8, 4, 0, 0, 28, 0, 0, 0);
        CHECK(t && t->levelCount() == 4);
        std::vector<std::uint8_t> img(8 * 4 * 4);
        for (std::size_t i = 0; i < img.size(); ++i) img[i] = static_cast<std::uint8_t>(i * 7);
        const auto levels = build2DMipmaps(*t, img.data(), 2.2f, true, false);
        CHECK(levels.size() == 4 && levels[1].size() == 4 * 2 * 4 && levels[3].size() == 4);
        // Level 1 (4×2, larger side 4): texel (1, 0) red = (dither[1][0] = 3.0 + sum) · 0.25.
        const int sum = img[4 * 2] + img[4 * 3] + img[32 + 4 * 2] + img[32 + 4 * 3];
        CHECK(levels[1][4] == static_cast<std::uint8_t>(static_cast<std::int64_t>((3.0f + static_cast<float>(sum)) * 0.25f)));
        // Its alpha is not dithered: bias 2.0.
        const int suma = img[4 * 2 + 3] + img[4 * 3 + 3] + img[32 + 4 * 2 + 3] + img[32 + 4 * 3 + 3];
        CHECK(levels[1][7] == static_cast<std::uint8_t>(static_cast<std::int64_t>((2.0f + static_cast<float>(suma)) * 0.25f)));
        // Level 3 is 1×1 from a 2×1 level: the same row twice.
        CHECK(r.lines().back().rfind("UpdateSubresource T2D#0 sub=3 box=null row=4 depth=0 ", 0) == 0);
    }
    // Colour maths without the CIE tables (they are acs.exe's: checked by
    // yebis_probe against the original's blob).
    {
        const Colour w = xyzToRGB(0.95047f, 1.0f, 1.08883f, true); // D65 white → about (1, 1, 1)
        CHECK(w.r > 0.99f && w.r < 1.01f && w.g > 0.99f && w.g < 1.01f && w.b > 0.99f && w.b < 1.01f);
        // The grouping: r = ((Y·m4 + X·m0) + Z·m8) + 0 exactly.
        const float x = 0.3f, y = 0.7f, z = 0.11f;
        CHECK(xyzToRGB(x, y, z, false).r == ((y * -0.158644795f + x * 0.418434381f) + z * -0.0828454643f) + 0.0f);
        CHECK(abgr8({1.0f, 0.5f, 0.0f, 2.0f}) == 0xff007fffu); // R 255, G (int)(0.5·255.9999) = 127, B 0, A 255
        CHECK(abgr8({-1.0f, 0.999f, 0.0f, 0.0f}) == 0x0000ff00u);
    }
    // CPostEffect::Initialize's flags: Kunos's 0x10060210 with alpha output
    // 2 (EFFECTRESULT_ALPHA) — the multisample nibble defaults to 1, the
    // high glare precision is kept, EFFECTMASK added, one auxiliary
    // effect buffer for the 0x40000 effects.
    {
        const InitSwitches s = normaliseInitFlags(0x10060210u, 2, 0, 0);
        CHECK(s.valid && s.flags == 0x10060611u && s.alphaOutputKept);
        CHECK(s.auxEffectBuffers == 1 && s.auxRenderSceneBuffers == 0);
        CHECK(s.s12d && s.s12b && !s.s12c && s.s13a && s.s13c && !s.s139 && !s.s136);
        // No precision given, mode 2: all three, the lowest (0x40) kept, MODE_LOW added.
        CHECK(normaliseInitFlags(2, 0, 0, 0).flags == (2u | 0x40u | 0x80u));
        // Mode 1 with LOW and PARTIAL given: PARTIAL kept (the higher).
        CHECK(normaliseInitFlags(1 | 0x60, 0, 0, 0).flags == (1u | 0x20u));
        CHECK(normaliseInitFlags(0x40000 | 0x100000, 0, 40, 0).auxEffectBuffers == 2);
        CHECK(normaliseInitFlags(0, 0, 40, 0).auxRenderSceneBuffers == 16);
        CHECK(!normaliseInitFlags(kInitRenderSceneExternal | kInitDepthTexture, 0, 0, 0).valid);
    }
    // Format classes used by Initialize's selection.
    {
        CHECK(isFloatingPointFormat(10) && isFloatingPointFormat(26) && isFloatingPointFormat(2) &&
              isFloatingPointFormat(41) && !isFloatingPointFormat(28) && !isFloatingPointFormat(0));
        CHECK(isFX16Format(11) && isFX16Format(35) && !isFX16Format(10) && !isFX16Format(28) && !isFX16Format(0));
        CHECK(isFX8Format(28) && isFX8Format(29) && !isFX8Format(10));
    }
    // CPostEffect's render buffer as Kunos's case makes it: a render-scene
    // copy {0x100} and two effect buffers {0x40000}, 64×32
    // R16G16B16A16_FLOAT, the device's depth format (none bound: D24S8).
    // One depth surface of the drawn (0x100) texture's size, attached to
    // every texture of that size. The app's back buffer is not logged.
    {
        d3d::Recorder r;
        d3d::Texture2DDesc t{};
        t.width = 64;
        t.height = 32;
        t.mipLevels = 1;
        t.arraySize = 1;
        t.format = 28;
        t.sampleDesc.count = 1;
        t.bindFlags = d3d::kBindRenderTarget;
        GPUDevice d(r);
        GPUDeviceParameters p;
        p.framebuffer = r.appRenderTargetView("bb", r.appTexture2D("bbTex", t));
        CHECK(d.initializeDevice(&p));
        const std::size_t before = r.lines().size();
        RenderTexParam e[3] = {{0x100, 64, 32, 10, 1, 0, 0, 10}, {0x40000, 64, 32, 10, 1, 0, 0, 0},
                               {0x40000, 64, 32, 10, 1, 0, 0, 0}};
        RenderTextureArray a;
        a.initialize(3, e, RenderTextureArray::kDeviceDepthFormat, false, 0);
        CHECK(a.count() == 3);
        CHECK(a.initializeDevice(d));
        CHECK(count(r, "CreateTexture2D ") == 3 + 1);
        CHECK(a.depthSurface() && a.depthSurface()->pixelDesc().width == 64 && a.depthSurface()->pixelDesc().format == 0x2d);
        // The textures are stored TYPELESS (9), viewed as the format.
        bool typeless = false;
        for (std::size_t i = before; i < r.lines().size(); ++i)
            typeless |= r.lines()[i].rfind("CreateTexture2D ", 0) == 0 && r.lines()[i].find(" 64x32 ") != std::string::npos &&
                        r.lines()[i].find(" fmt=9 ") != std::string::npos;
        CHECK(typeless);
        CHECK(a.initializeDevice(d)); // a second call makes nothing
        CHECK(count(r, "CreateTexture2D ") == 4);
    }
    // The glare's radial fade and GLAREPARAM defaults.
    {
        CHECK(radiusFade(0.5f, 0.5f, 0.015625f, 0.015625f, 0.5f) == 1.0f);           // the centre
        CHECK(radiusFade(0.0078125f, 0.0078125f, 0.015625f, 0.015625f, 0.5f) == 0.0f); // a corner: d = √2
        CHECK(radiusFade(0.5f, 0.5f, 1.0f, 0.5f, 0.5f) == 0.0f);                     // a texel of the whole size
        GlareParam p;
        p.effectWidth = 1512;
        p.width = 227;
        p.height = 147;
        p.format = 26;
        p.bloomLevels = 9;
        p.starMaxStreaks = 40;
        p.resultBlur = 3.0f;
        p.fillDefaults();
        // Bloom levels at most fullSizeLevels − 2 + (int)log2(227) = 7.
        CHECK(p.fullSizeLevels == 2 && p.bloomLevels == 7 && p.starMaxStreaks == 16);
        CHECK(p.resultBlur == 1.0f && p.resultBlurMaxWidth == 756 && p.partialFormat == 26 && p.effectFormat == 26);
        CHECK(p.effectViews == 1 && p.eclipseAspect == 1.0f && p.imageAspect == 227.0f / 147.0f);
        GlareParam q = p;
        q.resultBlurMaxWidth = 200; // not wider than the glare: no result blur
        q.fillDefaults();
        CHECK(q.resultBlur == 0.0f);
    }
    // A small glare on the recording device: 64×32 in R11G11B10, effect
    // 256×128 R16G16B16A16_FLOAT, three bloom levels, two streaks, ghost and
    // light shaft. The textures: +0x248 two (its second entry unused), the
    // partial one, levels 2 + 2 + 4 (the last level reduced to 32×16 with
    // a doubled one), the composite, star 4 + 2, ghost 2, shaft 2, the A8 fade.
    {
        d3d::Recorder r;
        GPUDevice d(r);
        d3d::Texture2DDesc t{};
        t.width = 256;
        t.height = 128;
        t.mipLevels = 1;
        t.arraySize = 1;
        t.format = 28;
        t.sampleDesc.count = 1;
        t.bindFlags = d3d::kBindRenderTarget;
        GPUDeviceParameters dp;
        dp.framebuffer = r.appRenderTargetView("bb", r.appTexture2D("bbTex", t));
        CHECK(d.initializeDevice(&dp));
        GlareParam p;
        p.effectWidth = 256;
        p.effectHeight = 128;
        p.width = 64;
        p.height = 32;
        p.format = 26;
        p.effectFormat = 10;
        p.bloomLevels = 3;
        p.starMaxStreaks = 2;
        p.ghost = true;
        p.lightShaft = true;
        p.reduce = true;
        p.reduceRatio = 2;
        p.effectViews = 1;
        RenderGlare g;
        TexturePool pool;
        CHECK(g.initialize(p, d, pool));
        CHECK(g.reduceLevels() == 1 && g.reduceTextures().size() == 1 && pool.size() == 1);
        const RenderTexture& rt = *g.reduceTextures()[0];
        CHECK(rt.usedWidth() == 128 && rt.usedHeight() == 64 && rt.param().format == 10 && rt.shareable());
        // The pool hands the same texture to a second shareable request,
        // a new one to a request that is not shareable.
        CHECK(pool.allocateOne(128, 64, 10, true, 0, 0) == g.reduceTextures()[0] && rt.references() == 2);
        CHECK(pool.allocateOne(128, 64, 10, false, 0, 0) != g.reduceTextures()[0] && pool.size() == 2);
        CHECK(pool.allocateOne(128, 64, 10, true, 0x100, 0x100) != g.reduceTextures()[0] && pool.size() == 3);
        CHECK(g.bloomLevels().size() == 3 && g.bloomLevels()[2].reduction == 1 && g.bloomLevels()[2].scale == 0.5f);
        CHECK(g.bloomLevels()[2].doubled && g.bloomLevels()[2].doubled->param().width == 64);
        CHECK(g.initializeDevice(d));
        CHECK(count(r, "CreateTexture2D ") == 2 + 1 + 8 + 1 + 6 + 2 + 2 + 1);
        CHECK(count(r, "CreateTexture2D T2D#") == count(r, "CreateTexture2D "));
        CHECK(g.radiusFadeTexture() && r.lines().back().rfind("UpdateSubresource ", 0) == 0);
    }
    // The depth of field on a synthetic effect buffer (256×128
    // R16G16B16A16_FLOAT): 64×40, three levels of combination 1 ({0,0},
    // {1,1}, {1,2}), shape type 3, edge type 2. Level 0 is "small" (≤ 160
    // wide): widening 0.5, its filter twice the size; level 1 halves to
    // 32×20 (small again: 0.75); level 2 keeps the size and shares the own
    // pool's texture.
    {
        d3d::Recorder r;
        GPUDevice d(r);
        d3d::Texture2DDesc t{};
        t.width = 256;
        t.height = 128;
        t.mipLevels = 1;
        t.arraySize = 1;
        t.format = 28;
        t.sampleDesc.count = 1;
        t.bindFlags = d3d::kBindRenderTarget;
        GPUDeviceParameters dp;
        dp.framebuffer = r.appRenderTargetView("bb", r.appTexture2D("bbTex", t));
        CHECK(d.initializeDevice(&dp));
        std::int32_t c[7][2];
        dofLevelCombination(3, true, c);
        CHECK(c[0][1] == 1 && c[1][0] == 0 && c[1][1] == 2 && c[4][0] == -1);
        dofLevelCombination(3, false, c);
        CHECK(c[0][1] == 0);

        RenderTexture effect;
        effect.initialize({0x40000, 256, 128, 10, 1, 0, 0, 0});
        DofParam p;
        p.width = 64;
        p.height = 40;
        p.edgeType = 2;
        p.levels = 3;
        p.filterFormat = 10;
        p.shapeType = 3;
        p.levelCombination = 1;
        p.reduce = true;
        p.reduceRatio = 2;
        TexturePool shared;
        DepthOfField dof;
        CHECK(dof.initialize(effect, p, d, shared));
        const auto& L = dof.levels();
        CHECK(L.size() == 3 && L[0].width == 64 && L[0].filterWidth == 128 && L[0].filterHeight == 80);
        CHECK(L[1].width == 32 && L[1].height == 20 && L[1].widenFactor == 0.75f && L[2].width == 32);
        CHECK(L[0].diameter == 1 && L[1].diameter == 2 && L[2].diameter == 3);
        CHECK(L[0].radius == 3.0f && L[2].radius == 15.0f && L[0].radiusTotal == 3.5f);
        // Shared counts: min(d − 1, 2), +1 for a wider filter (shape type 3),
        // +1 for edge type bit 1 without bit 2.
        CHECK(L[0].sharedCount == 2 && L[1].sharedCount == 3 && L[2].sharedCount == 4 && L[0].filterSharedCount == 1);
        CHECK(L[1].own == L[2].own && dof.pool().size() == 2);
        CHECK(dof.reduceLevels() == 1);
        const std::size_t before = static_cast<std::size_t>(count(r, "CreateTexture2D "));
        CHECK(dof.initializeDevice(d));
        // The own pool's two, then the three results at the filter sizes.
        CHECK(static_cast<std::size_t>(count(r, "CreateTexture2D ")) == before + 5);
        CHECK(L[0].result->param().width == 128 && L[2].result->param().width == 64);
        // ClearAllGPUResources: each texture bound, cleared to 0, the back
        // buffer put back after each (ColorFill keeps and restores it).
        const std::size_t clears = static_cast<std::size_t>(count(r, "ClearRenderTargetView "));
        CHECK(dof.clearAllGPUResources(nullptr));
        // Own pool 2 + results 3.
        CHECK(static_cast<std::size_t>(count(r, "ClearRenderTargetView ")) == clears + 5);
        CHECK(r.lines()[r.lines().size() - 2] == "OMSetRenderTargets [bb] null");
    }
    // The luminance queries: GPUMath_AdjustTextureSizeRoundDown, the scene
    // luminance's 128×64 target, its 1×1 one, the reduce chain 64×32 … 4×2
    // in the shared pool, the staging 1×1 (mode 2 with the device byte
    // +0x8c6).
    {
        CHECK(adjustTextureSizeRoundDown(189) == 128 && adjustTextureSizeRoundDown(122) == 64 &&
              adjustTextureSizeRoundDown(128) == 128 && adjustTextureSizeRoundDown(1) == 1);
        d3d::Recorder r;
        GPUDevice d(r);
        d3d::Texture2DDesc t{};
        t.width = 64;
        t.height = 32;
        t.mipLevels = 1;
        t.arraySize = 1;
        t.format = 28;
        t.sampleDesc.count = 1;
        t.bindFlags = d3d::kBindRenderTarget;
        GPUDeviceParameters dp;
        dp.framebuffer = r.appRenderTargetView("bb", r.appTexture2D("bbTex", t));
        CHECK(d.initializeDevice(&dp));
        TexturePool pool;
        TextureLuminanceManage m;
        CHECK(m.initialize({5, 128, 64, 0}, pool));
        CHECK(m.luminance().reduceLevels() == 5 && pool.size() == 5);
        CHECK(pool.textures()[0]->usedWidth() == 64 && pool.textures()[4]->usedWidth() == 4);
        const int before = count(r, "CreateTexture2D ");
        CHECK(m.initializeDevice(d));
        CHECK(count(r, "CreateTexture2D ") == before + 3 && m.luminance().mode() == 2);
        bool staging = false;
        for (const auto& l : r.lines()) staging |= l.find(" 1x1 ") != std::string::npos && l.find("usage=3") != std::string::npos;
        CHECK(staging);
    }
    // The depth of field's optics: an f-number without a stop unit or a
    // limit stays as given, the diameter is the focal length over it; no
    // focus distance is not usable and leaves the factor transform {1, 0,
    // 1, 0}; the bokeh aberration is clamped to ±2^−23.
    {
        DepthOfField dof;
        dof.setMaximumApertureAdaptive(0.0f, 0.75f, 0.785398185f);
        dof.setApertureStopUnit(0.0f);
        CHECK(dof.setDepthOfFieldParameters(1.0f, 1000.0f, 0.5f, 0.0f, 0.0f, 10.0f, 0.036f, 2.8f, 0, 0.0f, 0.0f,
                                            0.0f, 0.0f, 0.0f) == 0);
        const Bytes<0x478>& o = dof.params();
        CHECK(o.u8(0x164) == 1 && o.f32(0x18c) == 2.8f && o.f32(0x184) == o.f32(0x180) / 2.8f);
        CHECK(o.f32(0x3b0) == 0.0f && o.f32(0x198) == 2.8f);
        CHECK(dof.setDepthOfFieldParameters(1.0f, 1000.0f, 0.5f, 0.0f, 0.0f, 0.0f, 0.036f, 2.8f, 0, 0.0f, 0.0f,
                                            0.0f, 0.0f, 0.0f) == 1);
        CHECK(o.u8(0x164) == 0 && o.f32(0x1b4) == 1.0f && o.f32(0x1b8) == 0.0f && o.f32(0x1bc) == 1.0f &&
              o.f32(0x1c0) == 0.0f);
        dof.setScatterIndirectBokehAberrationType(4, -1e-9f, 0.5f, 1.0f, 1.0f);
        CHECK(o.i32(0x284) == 4 && o.f32(0x288) == -1.1920929e-07f && o.f32(0x28c) == 0.5f);
    }
    // The matrices: an inverse times its matrix is the identity for a
    // matrix that needs a column pivot; a zero pivot leaves `out`; the
    // handedness change negates six elements (−0 from 0); saturation 1 is
    // the identity.
    {
        const Matrix44 a = {0, 2, 0, 0, 1, 0, 0, 0, 0, 0, 4, 0, 0, 0, 0, 1};
        Matrix44 inv{};
        CHECK(matrixInverse(inv, a));
        const Matrix44 p = matrixMultiply(a, inv);
        bool identity = true;
        for (std::size_t i = 0; i < 16; ++i) identity &= p[i] == ((i % 5) == 0 ? 1.0f : 0.0f);
        CHECK(identity);
        Matrix44 untouched{};
        untouched[3] = 7.0f;
        CHECK(!matrixInverse(untouched, Matrix44{}) && untouched[3] == 7.0f);
        Matrix44 id{};
        id[0] = id[5] = id[10] = id[15] = 1.0f;
        matrixChangeHandedness(id);
        CHECK(std::signbit(id[2]) && std::signbit(id[14]) && !std::signbit(id[1]) && id[10] == 1.0f);
        const Matrix44 s = colorMatrixSaturation(1.0f, 1.0f, 1.0f, false);
        CHECK(s[0] == 1.0f && s[1] == 0.0f && s[5] == 1.0f && s[10] == 1.0f && s[15] == 1.0f);
    }
    return CHECK_RESULT();
}
