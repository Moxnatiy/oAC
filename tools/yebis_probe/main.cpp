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
#include "yebis/render_texture.h"
#include "yebis/texture_util.h"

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
    d3d::RenderTargetView* fxaaRtv = rec.appRenderTargetView("fxaaTempRTV", fxaaTemp);
    rec.appViewport({0, 0, 1512, 982, 0, 1});

    GPUDevice device(rec);
    GPUDeviceParameters params;
    params.framebuffer = fxaaRtv;
    device.initializeDevice(&params);

    // CTextureUtil::InitializeDevice: first its 16×16 render texture (+0x21648;
    // its RENDERTEXPARAM as the oracle's `watch` shows it: flags 0, 16×16,
    // R8G8B8A8_UNORM, 1 level), then the 4×4 dither texture.
    RenderTexture small;
    small.initialize({0, 16, 16, 28, 1, 0, 0, 0});
    small.initializeDevice(device);
    createDitherTexture(device);
    AcsImage acs;
    std::string error;
    const std::string acsPath = argc > 3 ? argv[3] : "Game Files/acs.exe";
    if (!acs.load(acsPath, &error)) {
        std::fprintf(stderr, "%s\n", error.c_str());
        return 1;
    }
    createGaussianNoiseTexture(device, acs.at(kGaussianNoiseVA, kGaussianNoiseBytes));
    SpectrumTables spectrum;
    if (!spectrum.load(acs)) {
        std::fprintf(stderr, "no CIE tables in %s\n", acsPath.c_str());
        return 1;
    }
    createSpectrumTexture(device, spectrum);
    createFalloffTexture(device);
    createSolidTexture(device, 0x00);
    createSolidTexture(device, 0x7f);
    createSolidTexture(device, 0xff);
    const GPUViewport& v0 = small.levelViewports()[0];
    device.createDepthStencilSurface(v0.width, v0.height, 45, 0, 0, 0);
    createRampTexture(device);
    createDrawBuffers(device, acs.at(kStripIndicesVA, 8));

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
