#pragma once

// The first section of PPFX::CPostEffect::Initialize (0x1403bbb80): the
// init flags made consistent and the switches they set
// (docs/functions/yebis.md, "CPostEffect::Initialize"). The names are
// acs.pdb's EPFX_INITFLAG / EPFX_GLAREPRECISIONMODE.

#include <cstdint>

namespace oac::yebis {

enum InitFlag : std::uint32_t {
    kInitFixedWidthEffect = 0x200,
    kInitEffectMask = 0x400, // = PFXINIT_DESTINATIONWORK_FLAG
    kInitRenderSceneExternal = 0x800,
    kInitRenderSceneBlending = 0x1000,
    kInitRenderSceneMultisampleMode = 0x2000,
    kInitRenderSceneSrgb = 0x4000,
    kInitGlareModulator = 0x8000,
    kInitDepthTexture = 0x10000,
    kInitDepthFactorSourceTexture = 0x20000,
    kInitAuxEffectBufferAtLeast1 = 0x40000, // also LENSDISTORTION, APERTUREAIRYDISC, MOTIONBLUR,
                                            // GEOMETRYBLUR, CHROMATICABERRATION, GAUSSIANBLUR, HEATSHIMMER
    kInitAuxEffectBufferAtLeast2 = 0x80000,
    kInitBlurUnlimitedRecursion = 0x100000,
    kInitInternalVelocityTexture = 0x200000,
    kInitAuxReduceBuffer = 0x400000,
    kInitFeedback = 0x800000,
    kInitFeedbackBlending = 0x1000000,
    kInitInternalNormalTexture = 0x2000000,
    kInitAmbientOcclusion = 0x4000000,
    kInitAntialias = 0x8000000,
    kInitLightShaft = 0x10000000,
    kInitAnamorphicAspectRatio = 0x20000000,
    kInitAnamorphicAperture = 0x40000000,
    kInitIndirectTonemap = 0x80000000u,
    kGlarePrecisionHigh = 0x10,
    kGlarePrecisionPartial = 0x20,
    kGlarePrecisionLow = 0x40,
    kGlareModeLow = 0x80,
};

// What the first section decides (the CPostEffect offsets named).
struct InitSwitches {
    std::uint32_t flags = 0;         // +0x1dc, the working copy
    bool alphaOutputKept = false;    // +0x3d0: alpha output 1 or 2
    std::int32_t auxRenderSceneBuffers = 0; // +0x310: 0..16
    std::int32_t auxEffectBuffers = 0;      // +0x314
    // The switches 0x40000 sets (+0x129, +0x12a, +0x12b, +0x12d, +0x12e,
    // +0x132, +0x133, +0x138) — which effect each one is: not established.
    bool s129 = false, s12a = false, s12b = false, s12d = false, s12e = false, s132 = false, s133 = false, s138 = false;
    bool s12c = false;          // bit 21 with 0x40000
    bool s12f = true;           // +0x12f = 1
    bool s130 = false, s131 = false; // AMBIENTOCCLUSION
    bool s136 = false, s137 = false; // bit 27 (ANTIALIAS)
    bool s139 = false;          // GLAREMODULATOR
    bool s13a = false, s13c = false; // EFFECTMASK
    bool s13d = false;          // RENDERSCENE_EXTERNAL
    bool valid = true;          // false where the original refuses
};

// The section from the flags (+0x1dc), the init param's alpha output,
// m_nAuxiliaryRenderSceneBuffers and m_nAuxiliaryEffectBuffers.
InitSwitches normaliseInitFlags(std::uint32_t flags, std::int32_t alphaOutput, std::int32_t auxRenderSceneBuffers,
                                std::int32_t auxEffectBuffers);

} // namespace oac::yebis
