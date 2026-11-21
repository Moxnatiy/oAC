#include "yebis/post_effect_init.h"

namespace oac::yebis {

namespace {

std::int32_t atLeast(std::int32_t v, std::int32_t m) { return v < m ? m : v; }

} // namespace

// CPostEffect::Initialize 0x1403bbb80, from the copy of the flags to the
// device's creation (decompilation lines 320–560 of the function).
InitSwitches normaliseInitFlags(std::uint32_t flags, std::int32_t alphaOutput, std::int32_t auxRenderSceneBuffers,
                                std::int32_t auxEffectBuffers) {
    InitSwitches s;
    std::uint32_t f = flags;
    s.alphaOutputKept = static_cast<std::uint32_t>(alphaOutput) - 1u < 2u;

    // The multisample mode (low nibble): none → all, then the lowest bit.
    if ((f & 0xf) == 0) f |= 0xf;
    if (f & 1) f = (f & 0xfffffff1u) | 1;
    else if (f & 2) f = (f & 0xfffffff2u) | 2;
    else if (f & 4) f = (f & 0xfffffff4u) | 4;
    else if (f & 8) f = (f & 0xfffffff8u) | 8;

    // The glare precision (0x70): none → all; mode 1 keeps the highest
    // precision present, any other mode the lowest.
    const bool defaulted = (f & 0x70) == 0;
    if (defaulted) f |= 0x70;
    auto keep = [&f](std::uint32_t bit) { f = (f & ~0x70u) | bit; };
    if ((f & 0xf) == 1) {
        if (f & 0x10) keep(0x10);
        else if (f & 0x20) keep(0x20);
        else if (f & 0x40) keep(0x40);
    } else if ((f & 0xf) == 8 || (f & 0xe) != 0) {
        if (f & 0x40) keep(0x40);
        else if (f & 0x20) keep(0x20);
        else if (f & 0x10) keep(0x10);
    }
    if (defaulted && (f & 0x40)) f |= 0x80;
    if (!(f & 0x40)) f &= ~0x80u;
    if (alphaOutput == 2) f |= kInitEffectMask;

    // The auxiliary buffers.
    s.auxRenderSceneBuffers = auxRenderSceneBuffers < 0 ? 0 : auxRenderSceneBuffers > 16 ? 16 : auxRenderSceneBuffers;
    s.auxEffectBuffers = auxEffectBuffers;
    const bool aux1 = (f & kInitAuxEffectBufferAtLeast1) != 0;
    if (aux1) s.auxEffectBuffers = atLeast(s.auxEffectBuffers, 1);
    if (f & kInitAuxEffectBufferAtLeast2) s.auxEffectBuffers = atLeast(s.auxEffectBuffers, 2);
    const std::int32_t more = (f & kInitBlurUnlimitedRecursion) ? 2 : 1;
    if (aux1) {
        s.s12d = true;
        s.auxEffectBuffers = atLeast(s.auxEffectBuffers, more);
        s.s12b = true;
        if (f & kInitInternalVelocityTexture) s.s12c = true;
        s.auxEffectBuffers = atLeast(s.auxEffectBuffers, more);
    }
    s.s12f = true;
    if (f & kInitAmbientOcclusion) s.s130 = s.s131 = true;
    s.s132 = aux1;
    s.s133 = aux1;
    s.s129 = aux1;
    if (f & kInitAntialias) s.s136 = s.s137 = true;
    s.s12a = aux1;
    s.s12e = aux1;
    s.s138 = aux1;
    if (f & kInitGlareModulator) s.s139 = true;
    s.s13a = (f & kInitEffectMask) != 0;
    s.s13c = (f & kInitEffectMask) != 0;
    if (f & kInitRenderSceneExternal) {
        s.s13d = true;
        if (f & kInitDepthTexture) s.valid = false; // "PFXINIT_DEPTHTEXTURE cannot be set with PFXINIT_RENDERSCENE_EXTERNAL"
    }
    s.flags = f;
    return s;
}

} // namespace oac::yebis
