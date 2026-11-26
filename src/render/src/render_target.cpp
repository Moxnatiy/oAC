#include "render/render_target.h"

#include "render/graphics_manager.h"

namespace oac::render {

RenderTarget::RenderTarget(GraphicsManager& graphics, eRenderTargetFormat f, int w, int h, bool colour, bool depth,
                           int mips)
    : format(f), width(w), height(h) {
    if (colour) {
        // The jump table at 0x14021c124, indexed by format − 1 (above 7:
        // the eR8G8B8A8 case, kf 0, samples 1).
        unsigned kf = 0;
        int samples = 1;
        switch (f) {
        case eR16G16B16A16: kf = 1; break;
        case eR32F: kf = 2; break;
        case eR32Typeless: kf = 4; break;
        case eR16F: kf = 3; break;
        case eR16G16B16A16_MS:
            kf = 1;
            samples = graphics.videoSettings.aaSamples;
            break;
        case eR8G8B8A8_MS: samples = graphics.videoSettings.aaSamples; break;
        default: break;
        }
        kidColor = kgl::kglCreateRenderTarget(w, h, kf, samples, mips);
    }
    if (depth) {
        // (format − 5) & ~3 == 0 and format ≠ eR16F (0x14021c0e5).
        int samples = 1;
        if (((static_cast<unsigned>(format) - 5u) & ~3u) == 0 && format != eR16F)
            samples = graphics.videoSettings.aaSamples;
        kidDepth = kgl::kglCreateRenderTargetDepth(width, height, samples, mips);
    }
}

RenderTarget::~RenderTarget() {
    if (kidColor) kgl::kglDestroyRenderTarget(kidColor);
    if (kidDepth) kgl::kglDestroyRenderTarget(kidDepth);
}

void RenderTarget::clear() {
    const float black[4] = {0.0f, 0.0f, 0.0f, 1.0f}; // 0x1404af0a0
    if (kidColor) kgl::kglRenderTargetClear(kidColor, black, 1.0f);
    if (kidDepth) kgl::kglRenderTargetClear(kidDepth, black, 1.0f);
}

} // namespace oac::render
