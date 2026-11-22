// yebis_probe — our YEBIS (src/yebis) on the recording device, its log
// against the original's from tools/yebis_oracle: the first line that
// differs names the function to read (docs/functions/yebis.md).
//
//   yebis_probe <ours.log> [<original.log> [<acs.exe>]]
//
// acs.exe (default "Game Files/acs.exe") gives YEBIS's tables, read in
// memory (yebis/acs_image.h).
//
// With the original's log: its device-call lines (CALL/RET/app lines left
// out) from the first state creation of Initialize are compared with ours,
// for as many lines as ours has.

#include "yebis/acs_image.h"
#include "yebis/d3d_recorder.h"
#include "yebis/gpu_device.h"
#include "yebis/post_effect.h"

#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

int main(int argc, char** argv) {
    if (argc < 2) {
        std::fprintf(stderr, "usage: yebis_probe <ours.log> [<original.log>]\n");
        return 2;
    }
    // The case of tools/yebis_oracle/cases/default_1512x982.in: the FXAA
    // input (R8G8B8A8_UNORM, render target + shader resource) is the
    // framebuffer, the full-screen viewport bound.
    using namespace oac::yebis;
    d3d::Recorder rec;
    d3d::Texture2DDesc fxaa{};
    fxaa.width = 1512;
    fxaa.height = 982;
    fxaa.mipLevels = 1;
    fxaa.arraySize = 1;
    fxaa.format = 28;
    fxaa.sampleDesc.count = 1;
    fxaa.bindFlags = d3d::kBindShaderResource | d3d::kBindRenderTarget;
    d3d::Texture2D* fxaaTemp = rec.appTexture2D("fxaaTemp", fxaa);
    // The resolved scene colour (R16G16B16A16_FLOAT) and depth (R32_FLOAT)
    // with their views, as the case makes them.
    d3d::Texture2DDesc scene = fxaa;
    scene.format = 10;
    d3d::ShaderResourceView* sceneColorSRV = rec.appShaderResourceView("sceneColorSRV", rec.appTexture2D("sceneColor", scene), 10);
    scene.format = 41;
    d3d::ShaderResourceView* sceneDepthSRV = rec.appShaderResourceView("sceneDepthSRV", rec.appTexture2D("sceneDepth", scene), 41);
    d3d::RenderTargetView* fxaaRtv = rec.appRenderTargetView("fxaaTempRTV", fxaaTemp);
    rec.appViewport({0, 0, 1512, 982, 0, 1});

    GPUDevice device(rec);
    GPUDeviceParameters params;
    params.framebuffer = fxaaRtv;
    device.initializeDevice(&params);

    AcsImage acs;
    std::string error;
    const std::string acsPath = argc > 3 ? argv[3] : "Game Files/acs.exe";
    if (!acs.load(acsPath, &error)) {
        std::fprintf(stderr, "%s\n", error.c_str());
        return 1;
    }

    // CPostEffect::Initialize as the case calls it: glare and depth-of-field
    // quality 3, flags 0x10060210, the init param PFX_INITPARAM::Initialize
    // makes with the case's pokes.
    PfxInitParam init;
    init.multisamples = 1;
    init.multisampleQuality = 0;
    init.glareAfterimage = false;
    init.glareGhost = true;
    init.depthOfFieldEdgeQuality = -1;
    init.apertureShape = 3;
    init.glareResultBlur = 1.0f;
    init.tonemapResampleFilter = -1;
    init.alphaOutput = 2;
    init.effectBufferCriterionWidth = 907;
    init.maxParticles = 0;
    PostEffect pfx(device, acs);
    if (!pfx.initialize(init, 3, 3, 0x10060210)) {
        if (pfx.notPorted().empty()) std::printf("Initialize failed\n");
        else std::printf("Initialize stops at what is not ported: %s\n", pfx.notPorted().c_str());
    } else {
        // CPostEffect's bytes against the original's (the oracle's `peek
        // 0x14155d670 0 3032`: captures/yebis/pfx_after_init.hex after
        // Initialize, pfx_before_apply.hex after the case's setters),
        // pointers skipped.
        auto compare = [&](const char* file, const char* label) {
            std::ifstream hex(file);
            std::string h;
            if (!(hex >> h)) return;
            std::vector<std::uint8_t> theirs;
            for (std::size_t i = 0; i + 1 < h.size(); i += 2)
                theirs.push_back(static_cast<std::uint8_t>(std::stoul(h.substr(i, 2), nullptr, 16)));
            const auto d = pfx.image().diff(theirs);
            std::printf("CPostEffect %s: %zu words differ\n", label, d.size());
            for (std::size_t i = 0; i < d.size() && i < 400; ++i) std::printf("  %s\n", d[i].c_str());
        };
        compare("captures/yebis/pfx_after_init.hex", "after Initialize");
        // The case's setters in its order (captures/yebis/image.script):
        // initPostProcessing's three, then setPostProcessing's.
        pfx.setDepthFactorRangeFloatOptimizeEnable(true);
        pfx.setVignetteParameters(0.035f, 0.0f);
        pfx.setApertureAiryDiscEnable(false);
        pfx.setRenderSceneParameters(0.1f, 1000.0f, 0.97738438f, 0.016666668f, 1.0f);
        float camera[16] = {};
        camera[0] = camera[5] = camera[10] = camera[15] = 1.0f;
        pfx.setRenderSceneCameraMatrix(camera, false);
        pfx.setRenderSceneViewMatrix(camera, false);
        pfx.setRenderScenePerspective(0.1f, 1000.0f, 0.97738438f);
        pfx.setAutoExposureEnable(-1, true);
        (void)pfx.getAutoExposureAdjusted(-1);
        pfx.setAutoExposureDelay(-1, 0, 0.0f);
        pfx.setAutoExposureRange(-1, 0.2f, 0.5f);
        pfx.setAutoExposureMeteringArea(-1, 1.0f, 1.0f, 0.0f, 0.0f);
        pfx.setAutoExposureMiddleGray(-1, 0.32f, false);
        pfx.setTonemapParameters(0.28f, 1.2f, -1, 32.0f, -3.40282347e+38f);
        pfx.setTonemapViewportScale(1.0f, 1.0f, 0.0f, 0.0f);
        pfx.setHeatShimmerParticleEnable(false);
        pfx.setDepthOfFieldEnable(false);
        pfx.setLightShaftEnable(false);
        pfx.setChromaticAberrationEnable(false, false);
        pfx.setFeedbackEnable(false);
        pfx.setGlareShape(11);
        pfx.setGlareGhostConcentricDistortion(1.0f);
        pfx.setGlareParameters(1.6f, 5.0f, 0, 1.0f);
        pfx.setGlareBloomFilterThreshold(0.002f);
        pfx.setGlareBloomGaussianRadiusScale(0.95f);
        pfx.setGlareBloomLuminanceGamma(2.0f);
        pfx.setGlareBloomNumLevels(0);
        pfx.setGlareGenerationRangeScale(1.0f);
        pfx.setGlareStarFilterThreshold(0.0002f);
        pfx.setGlareStarSoftness(0.5f);
        pfx.setGlareStarLengthFovDependence(0.0f);
        pfx.setGlareResultBlur(1.0f);
        pfx.setGlareAnamorphicLensFlareEnable(false);
        pfx.setLensDistortionEnable(false);
        pfx.initializeMatrix(1);
        pfx.multiplyMatrixColorSaturation(1, 0.95f);
        if (!pfx.setEffectSource(sceneColorSRV, 1512, 982, 10)) std::printf("SetEffectSource failed\n");
        if (!pfx.setDepthFactorSource(0, sceneDepthSRV, 1512, 982, 41, 0, 1.0f, 0.0f))
            std::printf("SetDepthFactorSource failed\n");
        if (!pfx.notPorted().empty()) std::printf("the setters stop at what is not ported: %s\n", pfx.notPorted().c_str());
        compare("captures/yebis/pfx_before_apply.hex", "after the case's setters");
    }
    std::printf("shared pool:");
    for (const RenderTexture* t : pfx.textureUtil().pool->textures())
        std::printf(" %ux%u/%u", t->usedWidth(), t->usedHeight(), t->param().format);
    std::printf("\n");

    std::ofstream out(argv[1]);
    for (const auto& l : rec.lines()) out << l << '\n';
    std::printf("ours: %zu lines\n", rec.lines().size());
    if (argc < 3) return 0;

    // The original's: from `CALL Initialize`, only what the device was asked.
    std::ifstream in(argv[2]);
    std::vector<std::string> orig;
    std::string l;
    bool on = false;
    while (std::getline(in, l)) {
        if (!l.empty() && l.back() == '\r') l.pop_back(); // written in Windows text mode
        if (l == "CALL Initialize") on = true;
        if (!on || l.rfind("CALL ", 0) == 0 || l.rfind("RET ", 0) == 0) continue;
        orig.push_back(l);
    }
    for (std::size_t i = 0; i < rec.lines().size(); ++i) {
        if (i >= orig.size() || orig[i] != rec.lines()[i]) {
            std::printf("first difference at line %zu\n  original: %s\n  ours:     %s\n", i + 1,
                        i < orig.size() ? orig[i].c_str() : "(end)", rec.lines()[i].c_str());
            return 1;
        }
    }
    std::printf("identical: %zu of %zu lines of the original's Initialize\n", rec.lines().size(), orig.size());
    return 0;
}
