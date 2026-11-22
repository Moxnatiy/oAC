// CPostEffect's state as bytes: what Initialize leaves in the object, its
// parameter defaults and the parameter setters (docs/functions/yebis.md,
// "CPostEffect's parameters").

#include "yebis/post_effect.h"

#include <cstring>

namespace oac::yebis {

namespace {

// PFX_INITPARAM at `base`, field by field (the struct's own offsets).
void writeInitParam(PostEffectImage& m, std::size_t base, const PfxInitParam& p) {
    m.i32(base + 0x00, p.effectViews);
    m.u32(base + 0x04, p.effectBufferFormat);
    m.u32(base + 0x08, p.renderSceneFormat);
    m.u32(base + 0x0c, p.depthStencilFormat);
    m.u32(base + 0x10, p.effectBufferWidth);
    m.u32(base + 0x14, p.effectBufferHeight);
    m.u32(base + 0x18, p.renderSceneWidth);
    m.u32(base + 0x1c, p.renderSceneHeight);
    m.f32(base + 0x20, p.aspectRatio);
    m.f32(base + 0x24, p.imageSensorAspectRatioScale);
    m.i32(base + 0x28, p.tonemapResampleFilter);
    m.i32(base + 0x2c, p.multisamples);
    m.i32(base + 0x30, p.multisampleQuality);
    m.i32(base + 0x34, p.auxiliaryRenderSceneBuffers);
    m.i32(base + 0x38, p.auxiliaryEffectBuffers);
    m.u32(base + 0x3c, p.effectBufferCriterionWidth);
    m.f32(base + 0x40, p.glareWidthScale);
    m.u32(base + 0x44, p.glareWidth);
    m.f32(base + 0x48, p.glareAspectRatioScale);
    m.u32(base + 0x4c, p.glareBloomLevels);
    m.u32(base + 0x50, p.glareFormat);
    m.u32(base + 0x54, p.glarePartialFormat);
    m.f32(base + 0x58, p.glareResultBlur);
    m.u32(base + 0x5c, p.glareResultBlurMaxWidth);
    m.u8(base + 0x60, p.glareGhost);
    m.u8(base + 0x61, p.glareAfterimage);
    m.u32(base + 0x64, p.glareStarMaxStreaks);
    m.f32(base + 0x68, p.glareStarSoftness);
    m.u32(base + 0x6c, p.glareModulatorFormat);
    m.f32(base + 0x70, p.depthOfFieldWidthScale);
    m.u32(base + 0x74, p.depthOfFieldWidth);
    m.u32(base + 0x78, p.depthOfFieldApertureLevels);
    m.f32(base + 0x7c, p.depthOfFieldEclipseAspectRatioScale);
    m.i32(base + 0x80, p.depthOfFieldEdgeQuality);
    m.i32(base + 0x84, p.apertureLevelCombination);
    for (int i = 0; i < 7; ++i) {
        m.i32(base + 0x88 + static_cast<std::size_t>(i) * 8, p.apertureLevelBuffers[i][0]);
        m.i32(base + 0x8c + static_cast<std::size_t>(i) * 8, p.apertureLevelBuffers[i][1]);
    }
    m.u32(base + 0xc0, p.apertureFilterFormat);
    m.i32(base + 0xc4, p.apertureShape);
    m.f32(base + 0xc8, p.apertureCorrugation);
    m.f32(base + 0xcc, p.apertureCorrugationShift);
    m.u32(base + 0xd0, p.apertureResultBlurWidth);
    m.f32(base + 0xd4, p.apertureResultBlurScale);
    m.u8(base + 0xd8, p.apertureResultBlurModify);
    m.f32(base + 0xdc, p.motionBlurVelocityWidthScale);
    m.u32(base + 0xe0, p.motionBlurVelocityWidth);
    m.u32(base + 0xe4, p.motionBlurVelocityFormat);
    m.f32(base + 0xe8, p.ambientOcclusionWidthScale);
    m.u32(base + 0xec, p.ambientOcclusionWidth);
    m.u32(base + 0xf0, p.maxParticles);
    m.u8(base + 0xf4, p.renderSceneAdditionalBuffer);
    m.i32(base + 0xf8, p.alphaOutput);
}

} // namespace

// What Initialize's sections ported so far leave in the object: the flags
// (+0x1d8 as given, +0x1dc the working copy), the two init-param copies
// (+0x1e0 as given, +0x2dc as modified), the switches, the derived fields.
void PostEffect::writeInitializeImage() {
    PostEffectImage& m = img_;
    m.u32(0x1d8, flagsArg_);
    m.u32(0x1dc, sw_.flags);
    writeInitParam(m, 0x1e0, givenInit_);
    writeInitParam(m, 0x2dc, init_);
    m.u8(0x128, d_.dof128);
    m.u8(0x129, sw_.s129);
    m.u8(0x12a, sw_.s12a);
    m.u8(0x12b, sw_.s12b);
    m.u8(0x12c, sw_.s12c);
    m.u8(0x12d, sw_.s12d);
    m.u8(0x12e, sw_.s12e);
    m.u8(0x12f, sw_.s12f);
    m.u8(0x130, sw_.s130);
    m.u8(0x131, sw_.s131);
    m.u8(0x132, sw_.s132);
    m.u8(0x133, sw_.s133);
    m.u8(0x136, sw_.s136);
    m.u8(0x137, sw_.s137);
    m.u8(0x138, sw_.s138);
    m.u8(0x139, sw_.s139);
    m.u8(0x13a, sw_.s13a);
    m.u8(0x13c, sw_.s13c);
    m.u8(0x13d, sw_.s13d);
    m.i32(0x310, sw_.auxRenderSceneBuffers);
    m.i32(0x314, sw_.auxEffectBuffers);
    m.u8(0x3d0, sw_.alphaOutputKept);
    m.u8(0x3d8, d_.depth3d8);
    m.i32(0x3e8, d_.reduceLevels3e8);
    m.i32(0x3f8, d_.auxReduce3f8);
    m.u8(0x3fc, d_.depthFactor3fc);
    m.u8(0x3fd, d_.depthUse3fd);
    m.u8(0x420, d_.copy420);
    m.u8(0x421, d_.a421);
    m.u8(0x422, d_.a422);
    m.u8(0x423, d_.a423);
    m.u8(0x424, d_.srgb424);
    m.u8(0x425, d_.ldr425);
    m.u8(0x426, d_.any426);
    m.u8(0x427, d_.ldr427);
    m.u8(0x428, d_.b428);
    m.u8(0x429, d_.mode8_429);
    m.u8(0x42a, d_.shared42a);
    m.u8(0x42b, d_.b42b);
    m.u32(0x460, d_.copyIndex460);
    m.u32(0x464, d_.auxCopies464);
    m.u32(0x468, d_.effectIndex468);
    m.u32(0x46c, d_.auxEffect46c);
    m.u32(0x510, d_.renderSceneFormat510);
    m.u32(0x514, d_.renderSceneViewFormat514);
}

} // namespace oac::yebis
