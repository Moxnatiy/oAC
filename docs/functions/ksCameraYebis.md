# `ksCameraYebis` — Kunos's camera over YEBIS

Addresses: acs.exe 1.16.4. Two objects (`CameraForwardYebis.obj`,
`YebisPP.obj`) of `ksCameraYebis.lib`: `CameraForwardYebis` (16 functions,
23 KB) is the game's main camera with post-processing, `YebisPP` (8
functions, 19 KB) a smaller wrapper of the same API (who builds it is not
read). YEBIS itself is docs/functions/yebis.md.

Decompilation: `ghidra_projects/decomp/yebis_kunos.c`. **Caution**: Ghidra
did not resolve `CameraForwardYebis`'s base-class fields — many reads show
as `this->_padding_ + 0x..` (the camera's `GraphicsManager`, its near/far
planes, its matrices). Their offsets are to be read from the disassembly
(`DisassembleByName`) before porting; the notes below name a field only
where the decompilation or acs.pdb does.

## The class (acs.pdb)

`CameraForwardYebis` (0xe80) derives from `CameraForward` (0x788):

| offset | size | type | name |
|---|---|---|---|
| 0x788 | 0x18 | `Event<bool>` | `evOnPostYebisParametersUpdate` |
| 0x7a0 | 0x1 | `bool` | `debug_MotionBlurEnabled` |
| 0x7a1 | 0x1 | `bool` | `useAutoExposureLimits` |
| 0x7a4 | 0xc | `vec3f` | `sunPosScreenSpace` |
| 0x7b0 | 0x1 | `bool` | `yebisEnabled` |
| 0x7b4 | 0x4 | `float` | `currentAutoExposure` |
| 0x7b8 | 0x20 | `std::wstring` | `currentPPSet` |
| 0x7d8 | 0x4 | `float` | `baseBrightness` |
| 0x7dc | 0x4 | `float` | `baseSaturation` |
| 0x7e0 | 0xc | `Trigger` | `screenshotTrigger` |
| 0x7f0 | 0x8 | `KGLYebisParticleManager *` | `g_pHeatShimmerParticleManager` |
| 0x7f8 | 0x8 | `std::array<RenderTarget *,1>` | `yebisRT_MS` |
| 0x800 | 0x8 | `std::array<RenderTarget *,1>` | `yebisRT_Resolved_Color` |
| 0x808 | 0x8 | `std::array<RenderTarget *,1>` | `yebisRT_Resolved_Depth` |
| 0x810 | 0x4 | `int` | `currentBufferIndex` |
| 0x818 | 0x8 | `Shader *` | `depthResolveShader` |
| 0x820 | 0x8 | `Shader *` | `fxaaShader` |
| 0x828 | 0x648 | `KGLPostProcessing` | `pp` |
| 0xe70 | 0x4 | `int` | `width` |
| 0xe74 | 0x4 | `int` | `height` |
| 0xe78 | 0x8 | `RenderTarget *` | `fxaaTempRT` |

Functions: `initPostProcessing` 0x140024ca0, `setPostProcessing`
0x140025080, `applyPostProcessing` 0x140025c30, the constructor
0x140025db0, `readPPSetOptions` 0x140026150, `loadPPSet` 0x140029960,
`initRenderTargets` 0x140029a90, `onResize` 0x140029da0,
`updateYebisParameters` 0x140029e30, `render` 0x14002a450,
`getYebisDestinationRenderTarget` 0x14002a630, `resetYebisStates`
0x14002a650, `setSolveBlurRenderTarget` 0x14002a710, `renderApplyEffect`
0x14002a740, the destructor 0x14002a9a0, `getAutoExposureLimits`
0x14002ab20. Users: `PostProcessEffectsUpdater` (ctor 0x1400ab880),
`FormCamera` (0x1402f1bc0), `FormHDR` (0x140329e20). The YEBIS context is
one global, `g_pPfxContext`.

## Construction (0x140025db0)

`CameraForward`'s constructor, then: the event's handler list empty,
`debug_MotionBlurEnabled` = true, `useAutoExposureLimits` = true,
`sunPosScreenSpace` = 0, `yebisEnabled` = false, `currentAutoExposure` =
0, `currentPPSet` empty, `baseBrightness` = `baseSaturation` = 0,
`screenshotTrigger`, no particle manager, `currentBufferIndex` = 0, no
shaders, `pp.dofApertureFrontLevelsNumber` = `…BackLevelsNumber` = −1,
`pp.dofBackgroundMaskThreshold` = 0.1, `pp.dofEdgeQuality` = −1, size 0,
no targets — and then **`memset(&pp, 0, 0x648)`**, which zeroes the four
`pp` defaults just written. Only when `videoSettings.ppHDREnabled`:

1. `depthResolveShader` = `getShader("ksMSDepthResolve")`;
2. from `videoSettings`: `pp.antialiasEnabled` = `ppFXAA`, `pp.dofEnabled`
   = `ppDof ≠ 0`, `pp.dofQuality` = `ppDof`, `pp.glareEnabled` =
   `ppGlare ≠ 0`, `pp.glareQuality` = `ppGlare`, `pp.godraysEnabled` =
   `ppRaysOfGod`, `pp.heatParticleEnabled` = `ppHeatShimmer`;
   `pp.heatParticleSetsNumber` = the constructor's int argument; `width`,
   `height` = the video size;
3. with FXAA: `fxaaTempRT` = `new RenderTarget(gm, eR8G8B8A8, width,
   height, true, false, 1)`, `fxaaShader` = `getShader("ksFXAA")`;
4. a handler on `evWindowPreResize` (a lambda calling `onResize`);
5. unless the constructor's second bool: `loadPPSet(L"default")`; on
   failure `Kunos Simulazioni: CRITICAL ERROR\n%S\n` with "Error, cannot
   initialize Post Processing, system/cfg/ppfilters/default.ini not found"
   and `ksGenerateCrash()`.

## Loading a filter: `loadPPSet` (0x140029960) → `initRenderTargets` → `initPostProcessing`

`loadPPSet(name)`: the same name as `currentPPSet` → prints "Requested set
is the same already in use, no actions", false. Else `readPPSetOptions`
(the ini → `pp`; its table of keys is **not written yet**: 1939 lines of
decompilation, `[YEBIS]`…`[COLOR]` as in `system/cfg/ppfilters/default.ini`);
on success `initRenderTargets`, `currentPPSet` = name, true; else "ERROR:
Couldn't load requested PP set", false.

`initRenderTargets` (0x140029a90) deletes the three targets and makes them
anew. With the multisample count (a `GraphicsManager` field at `+0x10` of
the object behind `_padding_`, not yet named) equal to 1: one
`RenderTarget(eR16G16B16A16, width, height, true, true, 1)` is both
`yebisRT_MS` and `yebisRT_Resolved_Color`. Otherwise `yebisRT_MS` =
`eR16G16B16A16_MS` with depth, `yebisRT_Resolved_Color` =
`eR16G16B16A16` without, `yebisRT_Resolved_Depth` = `eR32F`. Then
`pp.sourceRenderTarget` = the resolved colour's kid; `pp.depthRenderTarget`
= the MS target's depth (1 sample) or the resolved depth's colour;
`pp.destinationRenderTarget` = the virtual call at +0x60
(`getYebisDestinationRenderTarget`: `fxaaTempRT`'s kid, else
`screenRenderTarget`); `pp.optFixedWidth` = `(int)((float)q / 5.0f ·
(float)width)` with q a video setting at `+0x4c` (the post-process
QUALITY, to be confirmed by name), and when that is 0, `min(width, 640)`.
Then `initPostProcessing`.

`initPostProcessing` (0x140024ca0): an old context is uninitialised and
released; prints `RE-INSTANTIATE g_pPfxContext %p`;
`IPfxContext_Dx11::Instantiate`. The flags, bit by bit:

| bit | when |
|---|---|
| 0x20000 | `pp.depthRenderTarget` ≠ null |
| 0x40000 | `pp.chromabEnabled`, or `pp.airydiskEnabled`, or `pp.lensdistortionEnabled`, or `pp.heatParticleEnabled` |
| 0x10000000 | `pp.godraysEnabled` |
| 0x20000000 | `pp.glareEnabled` and `pp.glareAnamorphicEnabled` |
| 0x800000 | `pp.feedbackEnabled` |
| 0x10 / 0x20 / 0x40 | `pp.glareEnabled`, by `pp.glarePrecision` 0 (or any other) / 1 / 2 |
| 0x200 | always |

`PFX_INITPARAM`: the aperture combinations −1 (redundant with what
follows), `PFX_INITPARAM::Initialize`, then `m_nMultisamples` = 1,
`m_iMultisampleQuality` = 0, `m_bGlareAfterimage` = `pp.glareAfterImage ≠
0`, `m_bGlareGhost` = `pp.glareGhost ≠ 0`, `m_eDepthOfFieldEdgeQuality` =
AUTO, `m_eApertureShape` = `pp.dofApertureType`, `m_fGlareResultBlur` =
`pp.glareBlur`, `m_eTonemapResampleFilter` = AUTO, `m_eAlphaOutput` =
EFFECTRESULT_ALPHA (2), `m_uiEffectBufferCriterionWidth` =
`pp.optFixedWidth`; with heat shimmer a new `KGLYebisParticleManager(&pp)`
and `m_uiMaxParticles` = `pp.heatParticleSetsNumber ·
pp.heatParticleMaxNumberPerSet`. `PFX_DEVICEPARAM` = {the immediate
context, `pp.destinationRenderTarget`'s view (+8)}. The qualities:
`(int)((float)min(GetMaxGlareQuality(), 5) · ((float)pp.glareQuality /
5.0f))`, the same for depth of field with `GetMaxDepthOfFieldQuality()`
(the oracle measured 7 and 15: both become 5). `Initialize`; on failure
"g_pPfxContext->Initialize failed". Then
`SetDepthFactorRangeFloatOptimizeEnable(true)`,
`SetVignetteParameters(pp.vignetteStrength, pp.vignetteFovDependence)`,
`SetApertureAiryDiscEnable(pp.airydiskEnabled ≠ 0)` and, when on,
`SetApertureAiryDiscParameters(pp.airydiskWavelength · 1e-9f
(0x3089705f), pp.airydiskDispersion ≠ 0)`; a failed `Initialize` ends in
"ERROR: FAILED initializing  g_pPfxContext" and `exit(1)`.

`onResize` (0x140029da0): `CameraForward::onResize`, the new size, prints
`CameraForwardYebis::onResize`, the context released, and (when YEBIS is
on) `initRenderTargets`.

## A frame: `render` (0x14002a450)

When `graphics->videoSettings.ppHDREnabled` is off (0x14002a477: `this +
0x1c8` is Camera's `graphics`, GraphicsManager +0x48 = `videoSettings`
(+0x10) + `ppHDREnabled` (+0x38); see "Post-processing off" below):
`CameraForward::render`. Otherwise:

1. `currentBufferIndex` = 0; `pp.sourceRenderTarget`,
   `pp.depthRenderTarget` as in `initRenderTargets`;
2. the virtual call at +0x28 (the shadow maps), GPU profiler mark
   `SHADOW_MAP`;
3. the cube map (`CubeMapRenderer::render`) when a node is given;
4. `updateYebisParameters(dt)`;
5. `evOnPostYebisParametersUpdate` fired with `true`;
6. `renderApplyEffect`;
7. the virtual call at +0x58;
8. with `fxaaTempRT`: texture slot 5 = `fxaaTempRT`,
   `GLRenderer::fullScreenQuad(fxaaShader)`.

`renderApplyEffect` (0x14002a740): render targets = `yebisRT_MS`;
`beginMainRenderPass`; the scene (the virtual call at +0x30, or
`CameraForward::renderBlurred` with motion blur on and
`debug_MotionBlurEnabled`); `endMainRenderPass`; with multisampling: the
colour resolved (`ResolveSubresource` into `yebisRT_Resolved_Color`,
format 10 = R16G16B16A16_FLOAT), blend opaque, render target =
`yebisRT_Resolved_Depth`, the MS depth's view bound as pixel resource 1,
viewport, `fullScreenQuad(depthResolveShader)`; then
`applyPostProcessing`; profiler mark `YEBIS`.

`updateYebisParameters` (0x140029e30) fills `pp` from the camera: near
plane, `cameraVerticalFOVRad` = fov · 0.017453 (0x3c8ef998 — Kunos's
degrees-to-radians, **not** π/180 = 0x3c8efa35), far plane
clamped to [1, 1000], `dt`; `dofActive`, `chromabActive`,
`dofFocusDistance`, `glareGhostActive` from the camera; `brightness` =
`baseBrightness`, `saturation` = a factor · `baseSaturation`; with
`godraysUseSunLightColor` a colour interpolated by `pow(1 − clamp(−sunY,
0, 1), k)` and normalised; `cameraMatrix`, `viewMatrix`; the sun's screen
position from a look-at and the projection (`godraysOrigin`,
`godraysInCameraFustrum`); then slot 5 cleared, `yebisRT_MS`'s colour and
depth cleared, depth mode normal. Which camera fields feed it is to be
read from the disassembly.

`applyPostProcessing` (0x140025c30), with a context:
`SetEffectSource(source SRV (+0x10), width, height, its format (+0x20))`
(failure: "ERROR: FAILED g_pPfxContext->SetEffectSource(renderTarget" and
`exit(1)`); with a depth target `SetDepthFactorSource(PFXDFSRC_R, its SRV,
width, height, its format, PFXDFFMT_DEPTHVALUE, 1.0, 0.0)`; then
`setPostProcessing`; `ApplyEffects(0)` (failure: "ERROR: FAILED
ApplyEffects()", `exit(1)`).

`setPostProcessing` (0x140025080) — the setters every frame, in order:

1. `SetRenderSceneParameters(near, far, fovRad, dt, 1.0)`,
   `SetRenderSceneCameraMatrix(cameraMatrix, false)`,
   `SetRenderSceneViewMatrix(viewMatrix, false)`,
   `SetRenderScenePerspective(near, far, fovRad)`;
2. `SetAutoExposureEnable(−1, on)`; `currentAutoExposure` =
   `pp.tonemapExposure`; when on: `currentAutoExposure` =
   `GetAutoExposureAdjusted(−1)`, `SetAutoExposureDelay(−1, PFXAAD_DEFAULT,
   delay)`, `SetAutoExposureRange(−1, min, max)` (0 and 10 without
   `useAutoExposureLimits`), `SetAutoExposureMeteringArea(−1, 1, 1, 0, 0)`,
   `SetAutoExposureMiddleGray(−1, (x / 30) · target · y, influencedByGlare)`
   with x and y camera/manager fields not yet named;
3. `SetTonemapParameters(currentAutoExposure, gamma, func, mappingFactor,
   −FLT_MAX)` — func = `pp.tonemapFunc` when `tonemapUseHDRSpace` = 1,
   else `PFXTM_REMAP_REINHARD_SENSITOMETRIC`;
   `SetTonemapViewportScale(w, h, x, y)`;
4. heat shimmer (when enabled: enable flag, parameters, fractal octave
   (octaves, 2.7, 0.28), falloff (3, 0, true), colour, the particle sets);
5. depth of field (when enabled: enable; when active: parameters,
   `GetDepthFactorScaleOffset`, aperture levels, background mask threshold,
   edge quality);
6. light shafts (enable; when in the frustum: position, parameters with
   `PFXDFFMT_CURRENT`, diffraction ring);
7. chromatic aberration (enable; when active: samples, lateral, uniform);
8. `SetDiaphragmRotate` when its scale or offset ≠ 0;
9. feedback (enable; when on: aspect ratio, weight);
10. glare: `SetGlareShape(PFXGS_DISABLE)` when off; else the shape (the
    enum, or with `glareUseCustomShape` `GetGlareShapeDefinition` scaled
    field by field by `glareShape*` and `SetGlareShape(&def)`), then ghost
    concentric distortion, parameters (luminance, threshold, bright pass,
    1.0), bloom filter threshold, bloom Gaussian radius scale, bloom
    luminance gamma, bloom levels, generation range scale, star filter
    threshold, star softness, star length FOV dependence, result blur,
    anamorphic flare;
11. lens distortion (enable; when on: edge);
12. the colour matrix: `InitializeMatrix(PFXMTX_TONEMAP_COLOR_HDRSPACE)`,
    then hue (when ≠ 0, degrees · π / 180, true), saturation, brightness,
    contrast (each when ≠ 1), sepia (≠ 0), colour temperature and white
    balance (each when ≠ 6500 K (0x45cb2000), with 1.0).

## `KGLPostProcessing` (acs.pdb, 0x648)


| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x8 | `void *` | `sourceRenderTarget` |
| 0x8 | 0x8 | `void *` | `depthRenderTarget` |
| 0x10 | 0x8 | `void *` | `destinationRenderTarget` |
| 0x18 | 0x4 | `float` | `dt` |
| 0x1c | 0x4 | `float` | `hue` |
| 0x20 | 0x4 | `float` | `saturation` |
| 0x24 | 0x4 | `float` | `brightness` |
| 0x28 | 0x4 | `float` | `contrast` |
| 0x2c | 0x4 | `float` | `sepia` |
| 0x30 | 0x4 | `float` | `colorTemperatureK` |
| 0x34 | 0x4 | `float` | `whiteBalanceK` |
| 0x38 | 0x4 | `int` | `optFixedWidth` |
| 0x3c | 0x4 | `int` | `apertureResltBlurModify` |
| 0x40 | 0x4 | `int` | `heatParticleEnabled` |
| 0x44 | 0x4 | `int` | `heatParticleActive` |
| 0x48 | 0x4 | `float` | `heatParticleRadius` |
| 0x4c | 0x4 | `float` | `heatParticleShimmer` |
| 0x50 | 0x4 | `float` | `heatParticleCoord` |
| 0x54 | 0x4 | `float` | `heatParticleFractalOctaves` |
| 0x58 | 0xc | `float[3]` | `heatParticleColor` |
| 0x64 | 0x4 | `int` | `heatParticleMaxNumberPerSet` |
| 0x68 | 0x4 | `int` | `heatParticleSetsNumber` |
| 0x6c | 0x4 | `float` | `heatParticleMinLife` |
| 0x70 | 0x4 | `float` | `heatParticleLifeMult` |
| 0x74 | 0x4 | `float` | `heatParticleIntensityMult` |
| 0x78 | 0x4 | `float` | `heatParticleMinIntensity` |
| 0x7c | 0x4 | `float` | `heatParticleIntensityVelocityMult` |
| 0x80 | 0x4 | `float` | `heatParticleIntensityMinVelocity` |
| 0x84 | 0xc | `float[3]` | `heatParticlePositionVelocity` |
| 0x90 | 0x4 | `float` | `heatParticleRadiusVelocityMult` |
| 0x94 | 0x348 | `KGLPostProcessingParticleSet[30]` | `heatParticleSets` |
| 0x3dc | 0x4 | `float` | `cameraNearPlane` |
| 0x3e0 | 0x4 | `float` | `cameraFarPlane` |
| 0x3e4 | 0x4 | `float` | `cameraVerticalFOVRad` |
| 0x3e8 | 0x40 | `float[16]` | `cameraMatrix` |
| 0x428 | 0x40 | `float[16]` | `viewMatrix` |
| 0x468 | 0x4 | `int` | `tonemapUseHDRSpace` |
| 0x46c | 0x4 | `float` | `tonemapExposure` |
| 0x470 | 0x4 | `float` | `tonemapGamma` |
| 0x474 | 0x4 | `int` | `tonemapFunc` |
| 0x478 | 0x4 | `float` | `tonemapViewPortScaleWidth` |
| 0x47c | 0x4 | `float` | `tonemapViewPortScaleHeight` |
| 0x480 | 0x4 | `float` | `tonemapViewPortOffsetX` |
| 0x484 | 0x4 | `float` | `tonemapViewPortOffsetY` |
| 0x488 | 0x4 | `float` | `tonemapMappingFactor` |
| 0x48c | 0x4 | `int` | `autoExposureEnabled` |
| 0x490 | 0x4 | `float` | `autoExposureDelay` |
| 0x494 | 0x4 | `float` | `autoExposureMin` |
| 0x498 | 0x4 | `float` | `autoExposureMax` |
| 0x49c | 0x4 | `float` | `autoExposureTarget` |
| 0x4a0 | 0x4 | `float` | `autoExposureInfluencedByGlare` |
| 0x4a4 | 0x4 | `float` | `vignetteStrength` |
| 0x4a8 | 0x4 | `float` | `vignetteFovDependence` |
| 0x4ac | 0x4 | `int` | `chromabEnabled` |
| 0x4b0 | 0x4 | `int` | `chromabActive` |
| 0x4b4 | 0x4 | `int` | `chromabSamples` |
| 0x4b8 | 0x8 | `float[2]` | `chromabLateralDisp` |
| 0x4c0 | 0x8 | `float[2]` | `chromabUniformDisp` |
| 0x4c8 | 0x4 | `float` | `diaphragmRotateScale` |
| 0x4cc | 0x4 | `float` | `diaphragmRotateOffsetRad` |
| 0x4d0 | 0x4 | `int` | `diaphragmRotationType` |
| 0x4d4 | 0x4 | `int` | `feedbackEnabled` |
| 0x4d8 | 0x4 | `float` | `feedbackAspectRatio` |
| 0x4dc | 0x4 | `float` | `feedbackWeight` |
| 0x4e0 | 0x4 | `float` | `feedbackCurrentWeight` |
| 0x4e4 | 0x4 | `float` | `feedbackTimeInSeconds` |
| 0x4e8 | 0x4 | `int` | `airydiskEnabled` |
| 0x4ec | 0x4 | `float` | `airydiskWavelength` |
| 0x4f0 | 0x4 | `int` | `airydiskDispersion` |
| 0x4f4 | 0x4 | `int` | `glareEnabled` |
| 0x4f8 | 0x4 | `int` | `glareAnamorphicEnabled` |
| 0x4fc | 0x4 | `int` | `glareShape` |
| 0x500 | 0x4 | `int` | `glarePrecision` |
| 0x504 | 0x4 | `int` | `glareQuality` |
| 0x508 | 0x4 | `int` | `glareBrightPass` |
| 0x50c | 0x4 | `int` | `glareUseCustomShape` |
| 0x510 | 0x4 | `int` | `glareAfterImage` |
| 0x514 | 0x4 | `int` | `glareGhost` |
| 0x518 | 0x4 | `int` | `glareGhostActive` |
| 0x51c | 0x4 | `float` | `glareGhostConcentricDistortion` |
| 0x520 | 0x4 | `float` | `glareLuminance` |
| 0x524 | 0x4 | `float` | `glareBlur` |
| 0x528 | 0x4 | `float` | `glareThreshold` |
| 0x52c | 0x4 | `float` | `glareBloomFilterThreshold` |
| 0x530 | 0x4 | `float` | `glareBloomGaussianRadiusScale` |
| 0x534 | 0x4 | `float` | `glareBloomLuminanceGamma` |
| 0x538 | 0x4 | `int` | `glareBloomNumLevels` |
| 0x53c | 0x4 | `float` | `glareGenerationRangeScale` |
| 0x540 | 0x4 | `float` | `glareStarLengthFovDependence` |
| 0x544 | 0x4 | `float` | `glareStarSoftness` |
| 0x548 | 0x4 | `float` | `glareStarFilterThreshold` |
| 0x54c | 0x4 | `float` | `glareFovDependence` |
| 0x550 | 0x4 | `float` | `glareShapeLuminance` |
| 0x554 | 0x4 | `float` | `glareShapeBloomLuminance` |
| 0x558 | 0x4 | `float` | `glareShapeBloomDispersion` |
| 0x55c | 0x4 | `int` | `glareShapeBloomDispersionBaseLevel` |
| 0x560 | 0x4 | `float` | `glareShapeGhostLuminance` |
| 0x564 | 0x4 | `float` | `glareShapeGhostHaloLuminance` |
| 0x568 | 0x4 | `float` | `glareShapeGhostDistortion` |
| 0x56c | 0x1 | `bool` | `glareShapeGhostSharpeness` |
| 0x570 | 0x4 | `float` | `glareShapeStarLuminance` |
| 0x574 | 0x4 | `int` | `glareShapeStarStreaksNumber` |
| 0x578 | 0x4 | `float` | `glareShapeStarLength` |
| 0x57c | 0x4 | `float` | `glareShapeStarSecondaryLength` |
| 0x580 | 0x4 | `float` | `glareShapeStarRotation` |
| 0x584 | 0x4 | `float` | `glareShapeStarInclinationAngle` |
| 0x588 | 0x4 | `float` | `glareShapeStarDispersion` |
| 0x58c | 0x4 | `int` | `glareShapeStarForceDispersion` |
| 0x590 | 0x4 | `float` | `glareShapeAfterimageLuminance` |
| 0x594 | 0x4 | `float` | `glareShapeAfterimageLength` |
| 0x598 | 0x4 | `int` | `dofEnabled` |
| 0x59c | 0x4 | `int` | `dofActive` |
| 0x5a0 | 0x4 | `int` | `dofQuality` |
| 0x5a4 | 0x4 | `float` | `dofFocusDistance` |
| 0x5a8 | 0x4 | `float` | `dofApertureFNumber` |
| 0x5ac | 0x4 | `float` | `dofImageSensorHeight` |
| 0x5b0 | 0x4 | `float` | `dofVerticalFOVBaseRad` |
| 0x5b4 | 0x4 | `float` | `dofAdaptiveApertureFactor` |
| 0x5b8 | 0x4 | `int` | `dofApertureParameter` |
| 0x5bc | 0x4 | `int` | `dofApertureType` |
| 0x5c0 | 0x4 | `int` | `dofApertureFrontLevelsNumber` |
| 0x5c4 | 0x4 | `int` | `dofApertureBackLevelsNumber` |
| 0x5c8 | 0x4 | `float` | `dofBackgroundMaskThreshold` |
| 0x5cc | 0x4 | `int` | `dofEdgeQuality` |
| 0x5d0 | 0x4 | `int` | `godraysEnabled` |
| 0x5d4 | 0x4 | `int` | `godraysInCameraFustrum` |
| 0x5d8 | 0x8 | `float[2]` | `godraysOrigin` |
| 0x5e0 | 0x4 | `float` | `godraysDiffractionRing` |
| 0x5e4 | 0x4 | `float` | `godraysDiffractionRingAttenuation` |
| 0x5e8 | 0x4 | `float` | `godraysDiffractionRadius` |
| 0x5ec | 0x4 | `float` | `godraysDiffractionRingSpectrumOrder` |
| 0x5f0 | 0x10 | `float[4]` | `godraysDiffractionRingOuterColor` |
| 0x600 | 0x1 | `bool` | `godraysUseSunLightColor` |
| 0x604 | 0x10 | `float[4]` | `godraysColor` |
| 0x614 | 0x4 | `float` | `godraysLength` |
| 0x618 | 0x4 | `float` | `godraysGlareRatio` |
| 0x61c | 0x4 | `float` | `godraysAngleAttenuation` |
| 0x620 | 0x4 | `float` | `godraysNoiseMask` |
| 0x624 | 0x4 | `float` | `godraysNoiseFrequency` |
| 0x628 | 0x4 | `float` | `godraysDepthMaskThreshold` |
| 0x62c | 0x4 | `int` | `lensdistortionEnabled` |
| 0x630 | 0x4 | `float` | `lensdistortionRoundness` |
| 0x634 | 0x4 | `float` | `lensdistortionSmoothness` |
| 0x638 | 0x4 | `int` | `antialiasEnabled` |
| 0x63c | 0x4 | `float` | `antialiasStartDistance` |
| 0x640 | 0x4 | `float` | `antialiasEndDistance` |

## Post-processing off: `video.ini [POST_PROCESS] ENABLED` (read 2026-11-22)

The switch is `VideoSettings::ppHDREnabled` (acs.pdb: VideoSettings +0x38,
GraphicsManager +0x48), written only by `loadVideoSettings` (0x1400c197c,
0x1400c25e2) from Documents' `cfg/video.ini [POST_PROCESS] ENABLED`
(ported: `app/video_settings.cpp`). No other writer (FindOperand over
every `MOV byte ptr [.. + 0x48]`): it is fixed for the session. The
bottle's video.ini has `ENABLED=1`.

**Which camera is built** — `Sim::createCamera(video.ini, motionBlur)`
(0x1401982e0, called from `Sim::Sim` 0x14019261c with `[EFFECTS]
MOTION_BLUR` clamped to [0, 12] (0x41400000)): it reads `[CAMERA] MODE`
and, again itself, `[POST_PROCESS] ENABLED`. For `MODE=DEFAULT`: ENABLED
= 0 → "CREATING CAMERA FORWARD", `CameraForward("MAIN_CAMERA", graphics,
useBlur)` (0x788 bytes); otherwise "CREATING YEBIS CAMERA",
`CameraForwardYebis("MAIN_CAMERA_YEBIS", graphics, useBlur, false, [RACE]
CARS)` and a `PostProcessEffectsUpdater`. Both get `useBlur` =
`motionBlur > 0` and `ppHDREnabled`. TRIPLE, OCULUS and VIVE build their
own cameras (`StereoCameraForward::render` picks `renderNoPP` or
`renderYebis` by the same switch). Since both readings come from the same
key, `CameraForwardYebis::render`'s own test (0x14002a47e) only matters
if they could differ.

**`CameraForward::render`** (0x14021fc40), the path without YEBIS: texture
slot 5 cleared; `hdr` (an `HDR` object — null from the constructor
0x14021f230, re-made in `onResize` only when it exists, so null in 1.16.4
as read) else the screen; the shadow maps (vtable +0x28, profiler mark
`SHADOW_MAP`); the cube map when a node is given; `setScreenRenderTargets`
(the back buffer and the screen depth); `beginMainRenderPass`; the scene
(vtable +0x30) or `renderBlurred` with `useBlur` — which is false here,
since it needs ppHDREnabled; `endMainRenderPass`; slots 5 and 3 cleared.
No tonemap and no FXAA: the scene's shaders write the back buffer
directly. `CameraForward::onResize` (0x14021f990) with the switch off
makes two R8G8B8A8 `postTempTargets` (`preparePostRenderTargets`
0x14021fac0).

**What else the switch changes** (every `CMP byte ptr [.. + 0x48],0`
reached through `game->graphics` (Game +0x138) or `graphics`, checked in
the disassembly):

| reader | address | off | on |
|---|---|---|---|
| `GraphicsManager::loadLightingSettings` | 0x140203250 | the colour curves (`system/cfg/colorCurves.ini`: horizon, sky, sun, ambient …) times `[HEADER] HDR_OFF_MULT` (0.28 in the install); the per-version use not read | × 1 |
| `WeatherManager::applyCustomWeather` | 0x1401d8110 | the weather preset loaded with its `[HEADER] HDR_OFF_MULT` | 1 |
| `GraphicsManager::getLDRColor` | 0x140202a70 | a colour whose largest channel exceeds 1 divided by it (prints "Converting color: … to ldr …") | unchanged |
| `GraphicsManager::getLDRScale` | 0x140202bb0 | the largest channel when ≥ 1, else 1 | 1 |
| `GraphicsManager::setScreenRenderTargets` | 0x140204880 | the screen depth kept | with AA ≠ 1 no depth target (the depth is YEBIS's MS target's) |
| `VirtualMirrorRenderer::renderVirtualMirror` | 0x1401d1ea0 | the mirror quad's colour 1 | 0.3 (0x3e99999a) |
| `ksgui::GUI::render3D` | 0x140254900 | colour 1 | 3 (0x40400000) |
| `Flames::loadFlames` | 0x140101f90 | the flame intensity clamped (bound not read) | as loaded |
| `DigitalInstruments::initInstruments` | 0x1400eb510 | the LEDs walked again (what for: not read) | — |
| `CameraForwardYebis::onResize`, `setSolveBlurRenderTarget` | 0x140029da0, 0x14002a710 | nothing | `initRenderTargets`; the MS target bound |

So the path without YEBIS is a different picture, not the same scene
without post-processing: the lighting is scaled down for LDR
(HDR_OFF_MULT) and written straight to the back buffer. Matching it needs
only the scene renderer, no YEBIS; the measure is the original started with
`ENABLED=0` (F8 shot).

## Not read yet

`readPPSetOptions` (the ini keys → `pp`, whole), `YebisPP` (the second
wrapper), `getAutoExposureLimits`, `resetYebisStates`'s callers,
`KGLYebisParticle*` (heat shimmer particles), and the fields behind
`_padding_` above.
