#pragma once

// RenderTarget (KunosSim, acs.pdb 0x28): a colour target and/or a depth
// buffer of one size (docs/functions/KunosSim.md "Camera::Camera,
// CameraMirror, RenderTarget").

#include "kgl/kgl.h"

namespace oac::render {

class GraphicsManager;

// eRenderTargetFormat (acs.pdb).
enum eRenderTargetFormat {
    eOriginalTarget = 0,
    eR8G8B8A8 = 1,
    eR16G16B16A16 = 2,
    eR32F = 3,
    eR32Typeless = 4,
    eR32Typeless_MS = 5,
    eR16F = 6,
    eR16G16B16A16_MS = 7,
    eR8G8B8A8_MS = 8,
};

class RenderTarget {
public:
    // RenderTarget(graphics, format, w, h, colour, depth, mips)
    // (0x14021c030): with `colour`, kglCreateRenderTarget(w, h, kf, samples,
    // mips), kf and samples by the format's jump table (0x14021c124):
    // eR8G8B8A8 (and anything not listed) 0, 1; eR16G16B16A16 1, 1; eR32F
    // 2, 1; eR32Typeless 4, 1; eR16F 3, 1; eR16G16B16A16_MS 1, aaSamples;
    // eR8G8B8A8_MS 0, aaSamples. With `depth`, kglCreateRenderTargetDepth(
    // w, h, s, mips), s = aaSamples for formats 5…8 but eR16F, else 1.
    RenderTarget(GraphicsManager& graphics, eRenderTargetFormat format, int width, int height, bool colour, bool depth,
                 int mips);
    // ~RenderTarget (0x14021c150): not read; ours destroys both targets.
    ~RenderTarget();
    RenderTarget(const RenderTarget&) = delete;
    RenderTarget& operator=(const RenderTarget&) = delete;

    // clear() (0x14021c1f0): kglRenderTargetClear((0, 0, 0, 1) — 0x1404af0a0
    // —, depth 1.0) on the colour target, then on the depth one, each when
    // it exists.
    void clear();

    eRenderTargetFormat format = eOriginalTarget; // 0x8
    int width = 0;                                // 0xc
    int height = 0;                               // 0x10
    bool hasNullDepth = false;                    // 0x14: the ctor's false; purpose not established, not used yet
    kgl::KGLRenderTarget* kidColor = nullptr;     // 0x18
    kgl::KGLRenderTarget* kidDepth = nullptr;     // 0x20
};

} // namespace oac::render
