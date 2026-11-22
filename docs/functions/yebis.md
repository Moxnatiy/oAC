# YEBIS 2 (`PPFX`) — the post-processing inside acs.exe

Addresses: acs.exe 1.16.4 (docs/research/00-install.md). YEBIS 2 is Silicon
Studio's post-processing middleware, linked into acs.exe as
`ext\yebis2\lib\2013\ppfx_dx11_x64.lib` (acs.pdb's module list): **2173
public functions, 643 KB of code**, namespace `PPFX` — more than the whole
car physics (ksPhysicsAC, 390 KB). Kunos drives it from `ksCameraYebis`
(docs/functions/ksCameraYebis.md).

**The decision** (the maintainer, 2026-11-21, after the SDK analysis of the
same day): the **CPU side of YEBIS is ported** — which resources it makes,
which passes it draws in which order, what it writes into their constant
buffers; its **shaders are not rewritten**: they are acs.exe's own embedded
DXBC, run through our translator (docs/functions/kgl.md, "The shaders").
This replaces CLAUDE.md's earlier "measured, not reversed" for YEBIS; the
shaders and the look remain the original's bytes.

Decompilation: `ghidra_projects/decomp/ppfx_all.c` (every `PPFX::` and
`GPUUTIL::` function, 2272 of them, 4 MB — never pasted, grep it).

## The library's parts

Object files (acs.pdb, DBI section contributions) and the classes by code
size (`tools/coverage.py --classes ppfx_dx11_x64`):

| object / class | size | what it is |
|---|---|---|
| `ppfx.obj`, `ppfxInterface.obj` — `PPFX::IPfxBaseContext` (349 functions), `IPfxContext_Dx11`, `IPfxInterface` | 14 KB | the public API: `Instantiate`, `Initialize`, ~300 `Set*`/`Get*`, `ApplyEffects` — thin forwards into `CPostEffect` |
| `GPUPostEffect.obj` — `PPFX::CPostEffect` (473) | 114 KB | the effect graph: `Initialize` (0x1403bbb80, the largest function), `ApplyEffects_*`, `EndPostEffectScene_PreProcess` / `_InternalProcess`, the `UpdateParameters_*` |
| `GPUTextureUtil.obj` — `PPFX::CTextureUtil` (176) | 163 KB | the passes themselves: Gaussian / convolution filters (`GaussianFilterMax*_2Pass`, `HexagonFilter_*`), tonemapping (`DrawRectGPU_TonemapHDR`), motion blur, heat shimmer particles, lens ray textures |
| `GPUDepthOfField.obj` — `PPFX::CDepthOfField` (100) | 75 KB | depth of field: `CreateSystemObjects`, the bokeh textures (`CreateScatterBokeh*Texture`), `ApplyDepthOfField_*` |
| `GPURenderGlare.obj` — `PPFX::CRenderGlare` (91), `GPUGlareDef.obj` (`CGlareDef`, `CStarDef`) | 44 KB | glare: bloom, star streaks, ghosts, afterimage |
| `PPFX` free functions (161), `GPUMath.obj` | 73 KB | maths: `GPUMath_LensRayConvergenceArray` (0x1403a3b00), optics |
| `TinyEffect.obj` — `PPFX::CTinyEffect`, `TEXSHADERSET` | 38 KB | YEBIS's own effect container (techniques, passes, states) over the embedded DXBC |
| `TexUtil_tfxo_D3D11*.obj` | data | the compiled effects (`GetData_ppfxTexUtil_tfxo` 0x140439ce0) |
| `LensDisc__*__geometricOptics.obj`, `GaussianNoise.obj` | data | lens tables, noise |
| `GPUInterface*.obj` — `IGPUDevice`, `IGPUEffect`, `IGPUTexture`, `IGPUSurface`, `IGPUBuffer`, `IGPUQuery`… | ~25 KB | YEBIS's own GPU abstraction over D3D11 |
| `GPURenderTexture*.obj`, `GPUResourceManage.obj`, `GPUTextureLuminance.obj` | ~30 KB | render-texture pools, resource bookkeeping, luminance (auto exposure) |
| `TFXString.obj` (`PPFX::String`) | 16 KB | strings |

YEBIS calls exactly one D3D function by import: `D3DReflect`
(D3DCOMPILER_43), from `PPFX::CManualProgramParameterTable::CreateTable`
(0x14043a5a0) — it reflects its own shaders to find its parameters. All
else goes through the `ID3D11DeviceContext` Kunos hands it
(`PFX_DEVICEPARAM`).

## The API Kunos uses

`PPFX::PFX_DEVICEPARAM` (0x10): `m_gpuContext` (`ID3D11DeviceContext*`,
0x0), `m_gpuDeviceFramebuffer` (`ID3D11View*`, 0x8).

`PPFX::PFX_INITPARAM` (0xfc), filled by `PFX_INITPARAM::Initialize`
(0x1400244e0, inline from YEBIS's header, compiled into Kunos's object):

| offset | field | Initialize's value |
|---|---|---|
| 0x0 | `m_nEffectViews` | 1 |
| 0x4, 0x8, 0xc | `m_eEffectBufferFormat`, `m_eRenderSceneFormat`, `m_eDepthStencilFormat` | 0 (UNKNOWN) |
| 0x10–0x1c | `m_uiEffectBufferWidth/Height`, `m_uiRenderSceneWidth/Height` | 0 |
| 0x20, 0x24 | `m_fAspectRatio`, `m_fImageSensorAspectRatioScale` | 0 |
| 0x28 | `m_eTonemapResampleFilter` | −1 (PFXRSF_AUTO) |
| 0x2c, 0x30 | `m_nMultisamples`, `m_iMultisampleQuality` | 1, 0 |
| 0x34, 0x38 | `m_nAuxiliaryRenderSceneBuffers`, `m_nAuxiliaryEffectBuffers` | 0 |
| 0x3c | `m_uiEffectBufferCriterionWidth` | 0 |
| 0x40–0x54 | `m_fGlareWidthScale`, `m_uiGlareWidth`, `m_fGlareAspectRatioScale`, `m_uiGlareBloomLevels`, `m_eGlareFormat`, `m_eGlarePartialFormat` | 0 |
| 0x58 | `m_fGlareResultBlur` | 0.25 |
| 0x5c | `m_uiGlareResultBlurMaxWidth` | 0 |
| 0x60, 0x61 | `m_bGlareGhost`, `m_bGlareAfterimage` | true, true |
| 0x64, 0x68 | `m_uiGlareStarMaxStreaks`, `m_fGlareStarSoftness` | 8, 0.25 |
| 0x6c | `m_eGlareModulatorFormat` | 0 |
| 0x70–0x7c | `m_fDepthOfFieldWidthScale`, `m_uiDepthOfFieldWidth`, `m_uiDepthOfFieldApertureLevels`, `m_fDepthOfFieldEclipseAspectRatioScale` | 0 |
| 0x80 | `m_eDepthOfFieldEdgeQuality` | −1 (AUTO) |
| 0x84 | `m_iApertureLevelCombination` | −1 |
| 0x88 | `m_aApertureLevelCombination[7]` {`m_iBufferSizeShift`, `m_iFilterRadiusLevel`} | all −1 |
| 0xc0 | `m_eApertureFilterFormat` | 0 |
| 0xc4 | `m_eApertureShape` | −1 (AUTO) |
| 0xc8, 0xcc | `m_fApertureCorrugation`, `m_fApertureCorrugationShift` | 0.85, 0.75 |
| 0xd0, 0xd4, 0xd8 | `m_uiApertureResultBlurWidth`, `m_fApertureResultBlurScale`, `m_bApertureResultBlurModify` | 0, 0, false |
| 0xdc–0xe4 | `m_fMotionBlurVelocityWidthScale`, `m_uiMotionBlurVelocityWidth`, `m_eMotionBlurVelocityFormat` | 0 |
| 0xe8, 0xec | `m_fAmbientOcclusionWidthScale`, `m_uiAmbientOcclusionWidth` | 0 |
| 0xf0 | `m_uiMaxParticles` | 0x100 |
| 0xf4 | `m_bRenderSceneAdditionalBuffer` | false |
| 0xf8 | `m_eAlphaOutput` | 0 (DONOTCARE) |

The calls (`IPfxBaseContext`, every one a forward into `CPostEffect`):
`IPfxContext_Dx11::Instantiate` (0x14039e5d0), `Initialize` (0x14039a700:
device param, glare quality, DoF quality, flags, init param),
`GetMaxGlareQuality` (0x14039a6c0, **returns 7**), `GetMaxDepthOfFieldQuality`
(0x14039a6d0, **returns 15**) — both measured by the oracle —,
`Uninitialize`, `UninitializeDeviceResources`, `ApplyEffects` (0x14039b230),
`SetEffectSource` (two overloads: an SRV with size and format 0x14039cdd0,
or an `IPfxBaseRenderToTexture` 0x14039cd90), `SetDepthFactorSource` (SRV
0x14039cea0, render-to-texture 0x14039ce30), `SetDestination`, and the
parameter setters listed with their Kunos call sites in
ksCameraYebis.md. The enums are acs.pdb's (`EPFX_TONEMAP`,
`EPFX_GLARESHAPE`, `EPFX_APERTURESHAPE`, `EPFX_DOFEDGEQUALITY`,
`EPFX_RESAMPLEFILTER`, `EPFXALPHAOUTPUT`, `EPFX_DEPTHFACTORSOURCE`,
`EPFX_DEPTHFACTORFORMAT`, `EPFX_MATRIXTYPE`, `EPFX_AUTOADJUSTDELAYMODE`;
`tools/pdb_type.py`).

## The measure: `tools/yebis_oracle`

YEBIS's CPU side is everything it asks of the GPU, so the oracle runs
acs.exe's own YEBIS on a **D3D11 device that draws nothing and logs every
call** (`fake_d3d11.cpp`; stub classes generated from mingw-w64's
`d3d11.h` by `gen_d3d_stubs.py`, so a method nobody implemented shows up by
name). acs.exe is mapped as ode_oracle maps it (no entry point, `.bind`
never runs; MSVCR120, KERNEL32 and D3DCOMPILER_43 imports filled). A
script calls the API as Kunos does (`cases/*.in`, names resolved to VAs by
`resolve.py`; any argument mix through `call.S`, which loads each of the
first four arguments into both its integer and its xmm register).

```bash
tools/yebis_oracle/build.sh
python3 tools/yebis_oracle/resolve.py "Game Files/acs.pdb" tools/yebis_oracle/cases/default_1512x982.in captures/yebis/default.script
C=~/Applications/CrossOver.app/Contents/SharedSupport/CrossOver/bin
(cd captures/yebis && $C/wine --bottle assettocorsa ../../build/windows/yebis_oracle.exe "$PWD/../../Game Files/acs.exe" default.script default.log)
```

The log: every resource with its description and the FNV-1a 64 of its
initial data (the bytes in `<log>.blobs`), every shader by the hash of its
bytecode, every state object, every `Map`/`Unmap` with the bytes written,
and every draw with the whole state it draws with. Our port is to write the
same log; the first differing line names the function to read.

**What the fake answers instead of a GPU** (so the log is the original's
for *these* answers, and ours must give the same): `CheckFormatSupport` →
every bit for every format; `CheckMultisampleQualityLevels` → 1 for 1..8
samples; `GetFeatureLevel` → 11_0; `GetData` → zeros (no readback of
luminance); `Map` of a texture → zeros. A view's `GetDesc` is normalised
as the D3D11 runtime does (a null description derived from the resource,
`MipLevels`/`ArraySize` of −1 resolved): without that YEBIS loops forever
creating one render-target view per "mip" (found on the first run).
Whether the bottle's real device answers `CheckFormatSupport` the same way
is **not measured**.

### First run (2026-11-21): `cases/default_1512x982.in`

One frame as `CameraForwardYebis` drives it at 1512×982 with the bottle's
video.ini and `ppfilters/default.ini`, values typed in by hand (an exercise
case until the Kunos side is ported, ksCameraYebis.md):

* `Initialize` and `ApplyEffects` run to their end (rax 0), no D3D11
  method left unimplemented.
* `Initialize` creates 31 blend states, 31 rasterizer states, 16 samplers,
  1 depth-stencil state, **1538 buffers** (768 dynamic vertex buffers of
  192 bytes, 768 dynamic index buffers of 32, one dynamic constant
  buffer of 4096 bytes, one immutable index buffer of 8 bytes) and 77
  textures (1512×982 and its quarter, eighth… down to 29×19; 64×64 fmt 65
  = A8_UNORM with 5 mips; small lookup textures).
* `ApplyEffects` draws **63 passes**, all triangle strips (topology 5) from
  the 8-byte index buffer (`BUF#768`): 61 `DrawIndexed 3`, 2
  `DrawIndexed 4`, vertex buffer `BUF#0` at three strides/offsets; each
  pass maps the one 4096-byte constant buffer anew (63 `Unmap`s of it) and
  uses one of **25 shaders** (9 vertex, 16 pixel), created on first use.
* **All 25 shaders are byte-identical to DXBC containers embedded in
  acs.exe** (2480 distinct containers of the 2649 found by kgl.md's scan;
  FNV-1a over the container's `total size` bytes) — the GPU side of YEBIS
  is already what `tools/dxbc_msl` translates.
* The log is the same from run to run **except one word**: offset 0x974 of
  the shared 4096-byte constant buffer, in 8 of its 63 updates
  (`0x00004945` in one run, `0x000074b4` in the next). YEBIS calls no
  timer and no `rand`: the word comes from memory it never initialised.
  Which parameter sits there is **not established** (the parameter table
  from `CManualProgramParameterTable::CreateTable` names it).

### What the case reaches: `trace`

`trace <functions>` in a script puts an `int3` on the first byte of every
listed function of the mapped image (our private mapping; the file and
`.bind` untouched); a vectored handler records the first entry, restores
the byte and resumes. `tracedump <file>` writes the functions reached in
first-reached order with the script line that reached them.
`functions.py <pdb> <out>` lists YEBIS's functions (2272, 675 KB),
`functions.py <pdb> --name <hits>` names a hit list. With tracing on, the
device log is unchanged.

The default case reaches **642 functions, 316 KB** — what must be
reversed for it, by class: `CPostEffect` 72 KB (105), `CTextureUtil` 53 KB
(42), `CRenderGlare` 41 KB (45), `CDepthOfField` 28 KB (22),
`TEXSHADERSET` 19 KB, `CTinyEffect` 16 KB, `PPFX` maths 13 KB,
`CRenderTexture` 11 KB, `IGPUDevice` 10 KB (49), `CRenderTextureArray`,
`String`, `IGPUSurface`, `GPUUTIL`, the luminance classes, the rest small.
Other settings (depth of field active, light shafts in view, chromatic
aberration, heat shimmer particles, feedback, lens distortion, other glare
shapes and qualities) reach more; the union of those cases is the port's
scope.

## The port: `src/yebis`

Reversed from the binary function by function (the maintainer,
2026-11-21), our own layouts (acs.pdb has none of YEBIS's classes), the
behaviour and the order of every device call the binary's. Under it a
D3D11-shaped seam (`yebis/d3d.h`: D3D11's descriptions with D3D11's
layout, static_asserted, and a `Device` interface); the `Recorder`
backend writes the oracle's log through the **same formatter**
(`yebis/d3d_log.h`, compiled into yebis_oracle.exe too), so
`yebis_probe <ours.log> <original.log>` compares the two line by line
from `CALL Initialize` and names the first difference. An SDL_GPU
backend is not written yet.

### `IGPUDevice` (GPUInterfaceDevice.cpp)

`IGPUDevice::CreateDevice` (0x1403d7da0) allocates 0xa50 bytes,
constructs (0x1403d5210: zeroes, viewport depth range {0, 1}) and calls
`InitializeDevice` (0x1403d4610): the context and its device kept (AddRef),
the `GPUDEVICE_PARAMETERS` (0x18 bytes) copied to the static
`ms_GPUDeviceParameters`, then `InitializeDevice_CreateDeviceStates`,
`InitializeDeviceBuffers`, `ms_pGPUDevice` = this, occlusion-query
support, and five virtual calls (+0x130, +0x138 with −1, +0x148 with 0,
+0x188 with a zero pair — not read yet).

`InitializeDevice_CreateDeviceStates` (0x1403d4fa0) — **ported, the
original's first 79 device calls identical** (`gpu_device.cpp`):

1. `_DrawRectDefaultStates` (0x1403d48c0): a rasterizer {SOLID, cull
   NONE, front CCW, bias 0, no depth clip, no scissor, multisample on}
   (+0x28), a depth-stencil state {depth off, writes off, ALWAYS, stencil
   off, masks 0xff, KEEP/KEEP/KEEP/ALWAYS} (+0x30), a blend state {off,
   ONE/ONE/ADD on colour and alpha, mask 0xf} (+0x38).
2. `_RenderStateMode(mode)` (0x1403d4b00) for mode 0..63
   (`EGPURENDERSTATEFLAG`): blend = bits 0..2, mask = bits 3..4, scissor =
   bit 5; blend > 4 or mask > 2 returns 1 and makes nothing (30 valid). A
   blend state (+0x40 + 0x10·mode) — 0 off ONE/ONE; 1 SRC_ALPHA /
   INV_SRC_ALPHA; 2 ONE/ONE; 3 ONE / INV_SRC_COLOR with alpha ONE /
   INV_SRC_ALPHA; 4 ONE / INV_BLEND_FACTOR on both; write mask 0xf, 0x7,
   0x8 — then the rasterizer above with the scissor bit (+0x48 + 0x10·mode).
3. `_SamplerStateMode(mode)` (0x1403d4dd0) for 0..15
   (`EGPUSAMPLERSTATEFLAG`, +0x440 + 8·mode): filter = bits 0..1 (0
   MIN_MAG_LINEAR_MIP_POINT with MaxLOD 0; 1 point, MaxLOD 0; 2
   MIN_MAG_LINEAR_MIP_POINT, MaxLOD FLT_MAX; 3 trilinear, FLT_MAX); U and V
   address = bits 2..3 (0 BORDER, 1 CLAMP, 2 MIRROR, 3 WRAP), W always
   CLAMP; anisotropy 1, bias 0, no comparison, border 0, MinLOD 0.

`InitializeDeviceBuffers` (0x1403d4330) — **ported, the original's first
83 device calls identical** (with the oracle case's `viewport` line):

1. `GetViewport` (+0x80; 0x1403d5a30): `RSGetViewports(1)`, each of x, y,
   w, h + 0.49999 (`__real_3efffeb0`) truncated through 64 bits
   (`CVTTSS2SI RAX`); a zero width/height in the parameters takes it. With
   no viewport bound the original reads its uninitialised stack — the
   oracle case binds Kunos's full-screen viewport first.
   `GPUDEVICE_PARAMETERS` (0x18): {width, height, two words of purpose not
   established, the framebuffer view at +0x10}; `CPostEffect::Initialize`
   passes zeros and `PFX_DEVICEPARAM::m_gpuDeviceFramebuffer`.
2. The back buffer: the parameters' view, else `OMGetRenderTargets(1)`'s;
   none fails with E_FAIL. `CreateSurface_D3DDefaultDeviceSurface(3,
   view)` (0x140435130) → `CreateSurface_D3DSurface(view, 1, 0, null,
   false)` (0x140435180: 0x170 bytes, `RegisterD3DSurface` by its vtable
   +0x38, the tag at +0x28) and object type 3.
3. The depth: `OMGetRenderTargets(0, null, &dsv)`; a bound depth view goes
   to `CreateSurface_D3DDefaultDeviceSurface(4, …)`, **which only makes
   kind 3: the depth surface is always null.**
4. The device viewport {0, 0, back buffer's width, height, 0, 1};
   `SetViewportHeightReverse(false, 0)`, `SetViewportPixelOffset(0, 0)`.
5. `SetRenderTarget(0, back buffer)` (+0x30; 0x1403d5740, the same code
   as `_ED3D10OMRENDERTARGETS`): `OMSetRenderTargets(surface's count,
   its colour views, its depth view)`, the surface kept at +0x8d0 + 8·slot,
   and `SetViewport` (+0x78; 0x1403d5970: `RSSetViewports(1)` with the
   integers as floats) of the surface's size. A null surface in slot 0
   binds nothing (`OMSetRenderTargets(0, …)`).
6. `SetDepthStencilSurface(null)` (+0x38; 0x1403d5750):
   `OMGetRenderTargets(8, …)`; only a bound depth view is unbound
   (`OMSetRenderTargets(8, the same colours, null)`); the surface kept at
   +0x910.

Then `InitializeDevice`'s tail: `IGPUQueryOcclusion::IsSupported`
(0x140438ec0) returns true; +0x8c0 = 0x1000000 and +0x8c4 = 0x10001
(purpose not established); `InvalidateRenderStateModeCache` (+0x9e4 =
−1), `InvalidateSamplerStateModeCache(−1)` (20 slots at +0x9fc = −1),
`SetRenderStateMode(0)` (+0x9e8; modes ≥ 0x40 refused),
`SetRenderStateMode_BlendColor(0, 0, 0, 0)` (+0x9ec, and the render cache
invalidated again). None of these calls the device.

`GetDeviceFormatSupport(kind, format)` (0x1403d7b90), kinds 3..6 only
(else 0): `CheckFormatSupport`'s bits translated — RENDER_TARGET (1<<14)
→ 1, DEPTH_STENCIL (1<<16) → 2, TEXTURE2D (0x20) → 0x10000000 and
0x20000, TEXTURECUBE (0x80) → 0x20000000, TEXTURE3D (0x40) → 0x40000000,
BLENDABLE (1<<15) → 0x80000; an sRGB format (29, or 72 + the bits of
0x8280049: 72, 75, 78, 91, 93, 99 — `GPUUtil_IsForceSrgbWriteFormat`
0x1403cf070) adds 0x50000 and 0x40000.

### `IGPUSurface` (GPUInterfaceSurface.cpp)

`IGPUResource` (0x140434b90) → `IGPUPixelContainer` (0x14043a440, kind 1)
→ `IGPUSurface` (0x140435410, kind 6 at +0x10, an empty attachment list,
attachment index −1). `RegisterD3DSurface(view, …, texture, …)`
(0x140435650) with a view and no texture:

* object type 1; `D3D10BASE__RESOURCE_DESC::SetFromRenderTargetOrDepthStencilView`
  (0x140434a90) at +0x38: `SetFromResource` (0x140434540: cleared, height
  and depth 1; the dimension by `GetType`; per dimension the description's
  fields at +0 format, +4 width, +8 height, +0xc depth or array size, +0x10
  mips, +0x14 usage, +0x18 bind, +0x1c CPU access, +0x20 misc, +0x24
  samples, +0x28 quality (2D), +0x2c the dimension; the level sizes
  +0x60..+0x68 = max(1, size >> the view's mip)); then by the bind flags
  `SetFromRenderTargetView` (0x140434790: the view's description through
  `D3D10BASE__VIEW_DESC::Set` 0x140433cc0 at +0x30 — kind 1, format, a
  view class 0..9, the D3D dimension, mip slice / slices — and the level
  sizes again) or `SetFromDepthStencilView` (not read);
* `GPUPIXELCONTAINER_DESC::SetFromD3DResourceDesc` (0x14043a1f0) at +0xa8:
  the view's format (else the resource's), 6, the level width and height,
  `GPUUtil_GetGPUMultisampleType(samples)` (0x1403d0480: 0 for ≤ 1, the
  count up to 64, 64 beyond or negative), quality;
* usage flags +0x24: 1 for a render target, 2 for a depth-stencil bind;
* `UpdateGPUUSAGE_QUERY` (0x14043a3e0): +0xc0 =
  `GetDeviceFormatSupport(6, format)`, +0xc4 = `CheckFormatSupport(format)`
  — the two `CheckFormatSupport` lines of every surface;
* the view kept (+0x108), its resource (+0x30), as render-target (+0x110)
  or depth view (+0x118) by the view kind;
* a render target: `GenerateFramebufferAttachmentTable` (0x140434da0: ten
  null slots at +0xe8), then `AttachFramebuffer(0, this)` (+0x48;
  0x1404359e0: `DetachFramebuffer` of the slot, then the target's
  `AttachToOtherSurfaceFramebuffer` (0x140435b20: a different owner must
  match size and multisampling; `AttachOMRenderTargetFromOtherSurface`
  0x140435000 puts the view in colour slot 0..7 (+0x128) or depth (+0x168)
  and recounts +0x120 = highest colour slot + 1; the pair listed; the
  owner's table slot = this; a self-attachment's index at +0xf0)).

### Who made a device call: `stacks`

`stacks` in a script writes, for every later log line, the acs.exe return
addresses on the stack (`CaptureStackBackTrace`, by the image's `.pdata`)
to `<log>.stacks`; `functions.py <pdb> --stacks <log.stacks> <log> <from>
<to>` names them. The call chains below come from it.

### Internal arguments: `watch`

`watch <function> <label> [<arg>:<bytes>]...` logs every call of an acs.exe
function — the first eight integer arguments (rcx, rdx, r8, r9, the
stack's), xmm0..3, and the bytes behind chosen pointer arguments — and
re-arms itself after each hit (int3, then one single-stepped instruction
with the trap flag). It checks the port inside a function, before the
device calls: e.g. `watch CRenderTextureArray::Initialize RTA 3:96` and
`watch CRenderTexture::Initialize RT 2:32` give every `RENDERTEXPARAM`
`CPostEffect::Initialize` computes (77 hits in the default case: the 16×16
of `CTextureUtil`; then arrays of 3 × {flags 0x10000, 1512×982, R16G16B16A16_FLOAT},
of 227×147 R8G8B8A8, 114×74, 57×37, 29×19 R11G11B10, 10 × 227×147, …).

### `CRenderTexture` (GPURenderTexture.cpp)

`RENDERTEXPARAM` (0x20 bytes, copied to +0x38): flags, width, height,
format, levels, multisample, quality, view format.
`CRenderTexture::Initialize` (0x1403d1f50) turns the flags into
`CreateTexture`'s flags at +0x58 (bit 8 → 0x10000000, 12 → 0x1200000, 20 →
0x1000, 21 → 0x2000, 24 → 0x10000, 25 → 0x240000, 28 → 0x1000000), takes
the format for an empty view format, sets the used size and the texture
coordinates' scale and offset. `InitializeDevice` (0x1403d23b0): unless
flag bit 31, `CreateDeviceResources` (0x1403d1280) once the device and a
format exist: the size + twice +0x9c (a border, 0 here); not a power of
two → only marked (+0x74 |= 2) unless flag bit 0 or a global
(0x14155e323) — then rounded up; a shared texture from the list at +0x108
if one has one; `CreateTexture(w, h, levels, usage 1 (render target),
format, 0, 0, +0xa8, flags | 0x100 for flag bit 10)` (once more with one
level on failure); the sampler mode 8 / 0 / 4 for flags 0x10 / 8 / 4;
level 0's surface (+0xb0); per level the surfaces and viewports {0, 0, w,
h, 0, 1} (+0x80, 0x18 bytes each); a separate render-target surface only
for multisampling, flag bit 1, a different view format or the global
`ms_bForceDifferentRT` (`CreateRenderTargetSurface`); a colour fill when
`ms_bClearWhenInitializeDevice`. For the cases measured its only device
calls are the `CreateTexture`'s.

### `CPostEffect::Initialize` (0x1403bbb80) — being read

Arguments (from `IPfxBaseContext::Initialize`): the device param, the
glare quality, the depth-of-field quality, the flags (`EPFX_INITFLAG`,
acs.pdb), the init param. The flags' names: 0x200 FIXEDWIDTH_EFFECT, 0x400
EFFECTMASK (= DESTINATIONWORK_FLAG), 0x800 RENDERSCENE_EXTERNAL, 0x1000
RENDERSCENE_BLENDING, 0x2000 RENDERSCENE_MULTISAMPLEMODE, 0x4000
RENDERSCENE_SRGB, 0x8000 GLAREMODULATOR, 0x10000 DEPTHTEXTURE, 0x20000
DEPTHFACTORSOURCETEXTURE, 0x40000 AUXEFFECTBUFFER_ATLEAST_1 — the same bit
is LENSDISTORTION, APERTUREAIRYDISC, MOTIONBLUR, GEOMETRYBLUR,
CHROMATICABERRATION, GAUSSIANBLUR, HEATSHIMMER(_PARTICLE) —, 0x80000
AUXEFFECTBUFFER_ATLEAST_2, 0x100000 BLUR_UNLIMITEDRECURSION_FLAG, 0x200000
INTERNALVELOCITYTEXTURE_FLAG, 0x400000 AUXREDUCEBUFFER, 0x800000 FEEDBACK,
0x1000000 FEEDBACK_BLENDING_FLAG, 0x2000000 INTERNALNORMALTEXTURE /
LINEARDEPTH, 0x4000000 AMBIENTOCCLUSION_FLAG, 0x8000000 ANTIALIAS_FLAG,
0x10000000 LIGHTSHAFT, 0x20000000 / 0x40000000 ANAMORPHICLENS_ASPECTRATIO /
_APERTURE, 0x80000000 INDIRECTTONEMAP / COLORGRADINGLUT; the glare
precision in 0xf0 (`PFXGP_*`: 0x10 HIGH, 0x20 PARTIAL, 0x40 LOW, 0x80
MODE_LOW). Kunos passes 0x10060210 = LIGHTSHAFT | 0x40000 |
DEPTHFACTORSOURCETEXTURE | FIXEDWIDTH_EFFECT | PRECISION_HIGH.

The object is a global: `CPostEffect*` at 0x14155d670 (`IPfxBaseContext::
Initialize` makes it once). The oracle's `peek <va> <offset> <bytes>`
reads the fields of the original's object after any call — the state
check inside the function, as `ac_car_dump` is for the physics.

The first section — **ported** (`post_effect_init.cpp`,
`normaliseInitFlags`), **checked with `peek`**: for Kunos's 0x10060210
and alpha output 2 the original holds +0x1d8 = 0x10060210, +0x1dc =
0x10060611, +0x310 = 0, +0x314 = 1, +0x3d0 = 1, as ours computes (and,
from later sections, +0x420 = 1, +0x510 = +0x514 = 10):

* refused while a scene is open (+0) — "Cannot call while
  BeginPostEffectScene() and EndPostEffectScene()";
* an existing device is reset (vtable +0x18) instead of recreated;
* the init param copied to +0x1e0 (or `PFX_INITPARAM::Initialize`d) and
  again to +0x2dc; the flags to +0x1d8 and +0x1dc (the working copy);
  `SetRenderSceneHeightReverse_Gcm(false)` (+0xa);
* checks: a device param, glare quality ≥ 0, an immediate context
  (`GetType` +0x380 = 0), `m_nEffectViews` ≥ 1;
* +0x3d0 = alpha output 1 or 2;
* the low nibble of the flags (the multisample mode): none → all four,
  then only the lowest set bit kept (1 > 2 > 4 > 8);
* the glare precision: none → all three (and that fact remembered); with
  nibble 1 the lowest of 0x10 > 0x20 > 0x40 kept, with 2, 4 or 8 the
  highest (0x40 > 0x20 > 0x10); a defaulted LOW adds MODE_LOW (0x80); not
  LOW clears it;
* alpha output 2 → flags |= 0x400;
* +0x310 = `m_nAuxiliaryRenderSceneBuffers` clamped to 0..16; +0x314 =
  `m_nAuxiliaryEffectBuffers`, raised to 1 by 0x40000, to 2 by 0x80000,
  and with 0x40000 to 1 or (bit 20) 2 more times;
* booleans from 0x40000: +0x129, +0x12a, +0x12b, +0x12d, +0x12e, +0x132,
  +0x133, +0x138; +0x12c from bit 21; +0x130/+0x131 from AMBIENTOCCLUSION;
  +0x136/+0x137 from bit 27 (ANTIALIAS); +0x139 from GLAREMODULATOR;
  +0x13a, +0x13c from EFFECTMASK; +0x13d from RENDERSCENE_EXTERNAL
  (refused together with DEPTHTEXTURE); +0x12f = 1;
* `IGPUDevice::CreateDevice` with {0, 0, 0, 0, the framebuffer view}; the
  device's back buffer (+0x58 → +0x20) and depth surface (+0x50 → +0x28).

The second section — **ported** (`post_effect.cpp`, `PostEffect::initialize`),
**checked with `peek`** after the original's Initialize: +0x128..+0x139 =
01 01 01 01 00 01 01 01 00 00 01 01 00 00 00 00 01 00, +0x2fc =
0x3fc51560 (1512/982), +0x314 = 1, +0x318 = 907, +0x324 = +0x358 = 1.0,
+0x3d8 = 0, +0x3e8 = 0, +0x3f8 = 0, +0x3fc = +0x3fd = 1, +0x420 = 1 and
+0x421..+0x42b = 0, +0x460/+0x464/+0x468/+0x46c = 0/0/1/2, +0x510 = +0x514
= 10 — all as ours derives them (decompilation lines 600–1000):

* +0x30 = the back buffer's pixel description (format, type, width,
  height, multisampling; vtable +0x28), +0x38 = the depth surface's, or
  the back buffer's with format 0;
* +0x421 = flags bit 2, +0x422 = bit 1, +0x423 = bit 3 (the multisample
  mode); +0x424 = (bit 1 or 2) and bit 8, which also adds RENDERSCENE_SRGB;
* the sizes: effect width/height = `m_uiEffectBufferWidth/Height` or the
  back buffer's; render scene width/height = `m_uiRenderSceneWidth/Height`
  or the effect buffer's;
* glare quality = min(argument, 7); depth-of-field quality = min(argument,
  15 when `TEXSHADERSET::ms_bSupport_BokehAperture`, else 12);
* the formats from the init param (effect, render scene, depth, glare,
  glare partial, velocity); a missing render-scene format is the effect
  format and the other way round (unless +0x424);
* +0x3d8 = the device's depth-texture support (+0x8c4) and DEPTHTEXTURE,
  not for a multisampled `m_nMultisamples/Quality`; partial = flags 0x20;
  low = 0x40 without 0x20; +0x128 = depth of field (quality ≥ 0); +0x3fc =
  DEPTHFACTORSOURCETEXTURE; +0x3fd = (+0x130, +0x12b, depth of field,
  +0x132, LIGHTSHAFT or +0x137) and (+0x3d8 or DEPTHFACTORSOURCETEXTURE);
  +0x3f8 = −1 for AUXREDUCEBUFFER;
* +0x426 = any of +0x421..+0x423; the LDR format 28, or 29 (and +0x425)
  with RENDERSCENE_SRGB and +0x426; with +0x426: +0x427 = not +0x423,
  +0x428 = not +0x422, else both 0;
* +0x420 (a render-scene copy) = +0x3d0, or 1 for mode 8 (with +0x429),
  RENDERSCENE_EXTERNAL or +0x424;
* an effect format taken over from the render scene is dropped again
  when +0x3fd and the format is under 4 bytes, 24 or 25, FP10, or has no
  alpha;
* the criterion width = the effect width, 1280 for FIXEDWIDTH_EFFECT, or
  `m_uiEffectBufferCriterionWidth` when given (Kunos: 907);
* the aspect ratio (+0x2fc) = effect width / height unless given; the
  depth-of-field table at 0x141521698 + quality · 0x1c (7 words per
  quality: [0] edge quality, [1] aperture shape, unless the init param
  gives them); ANAMORPHICLENS_ASPECTRATIO defaults the glare aspect scale
  to 1.5 and the image-sensor aspect scale to 1.33333302 (0x3faaaaa8),
  ANAMORPHICLENS_APERTURE the eclipse aspect scale to 0.666670024
  (0x3f2aaae3); otherwise 1;
* `GPUUtil_GetGPUMultisampleTypeAndQuality`; the members made:
  `m_pRenderBuffer` (CRenderTextureArray, +0x100), `m_pRenderGlare`
  (+0x108), `m_pGlareModulatorWork` (+0x120, with +0x139),
  `m_pEffectColorAlphaDestinationWork` (+0x118, with +0x13c),
  `m_pDepthOfField` (+0x110), one auto-exposure parameter set per effect
  view (+0x1c8, +0x1d0).

Then (0x1403bcd00..): the members are allocated, and **CTextureUtil's
device resources are made here**, between the members and the format
selection: its +0x21610 = 0, +0x21660 (the noise texture) = +0x12f,
+0x21680 = +0x3cc (`m_uiMaxParticles`: the heat-shimmer buffers),
+0x21684 = `m_nEffectViews`, then `CSingleTextureUtil::InitializeDevice`
(vtable +0) — the 1748 calls above (`initializeTextureUtil`).

The formats and the copy (0x1403bcfa0..0x1403bd3a4; ported,
`PostEffect::selectRenderBuffer`):

* the RTA flags: +0x3d8 → 0x20000, RENDERSCENE_MULTISAMPLEMODE → 0x10000;
* the effect format: given, else `SelectRenderSceneHdrFormat` (0x1403b0150:
  `GetDeviceFormatUsageSupported(1 | 0x80000 with RENDERSCENE_BLENDING, 3,
  {10, 10, 11, 2, 24, 28, 87}, 7, 10)`) or with +0x427 the LDR format;
* the glare format: given, else `SelectGlareFormat(low)` (0x1403b01e0: the
  first of {low ? 24 : 26, 10, 11, 24, 28, 87, 88} `CheckDeviceFormat(0x20001,
  3)` takes, formats over 4 bytes skipped unasked when low; the first one
  when none); the glare partial format: given, else with PARTIAL
  `SelectGlarePartialFormat` (0x1403b02c0: {24, 24, 28, 87, 88}, mask
  0x20001, default 24), else R8G8B8A8_UNORM_SRGB for an FX8 glare format
  with +0x425, else UNKNOWN;
* a copy (+0x420) when the render-scene and effect formats are both given
  and differ, or the sizes differ; `cVar42` (a register) = the copy forced
  apart from the format: alpha output, RENDERSCENE_EXTERNAL, +0x424, a size
  difference, the +0x3fd check below;
* the depth format handed on: the init param's, else **0x7fffffff** (the
  device depth surface's; 0x1403bd04d — an integer, not a float NaN);
* without a copy `GPUUtil_GetRenderableTileSize` (0x1403d0440) may force
  one (returns ≥ 2) — not ported;
* +0x3fd: `CheckDeviceFormat(0x80001, 3, render-scene format or effect
  format)` (0x1403bd0ce); refused and the device byte +0x8c0 = 0 → a copy;
* GLAREMODULATOR with `IsRenderTargetMemoryCanBeDiscarded` → a copy (not
  ported);
* +0x42a (copy and effect buffer one texture): a copy, none of +0x130,
  +0x128, +0x129, +0x12a, +0x12b, +0x12d, +0x12e, +0x132, +0x134 (set later
  in Initialize, 0 on a new object), +0x136, +0x138, and the scene no larger
  than the effect buffer → not +0x13d and not +0x429;
* the indices: +0x460 = 0, +0x464 = (+0x310 ≠ 0), +0x468 = (copy without
  +0x42a) ? max(1, +0x310 + 1) : 0, +0x46c = +0x468; count = +0x310 + 1
  (+1 for a copy without +0x42a);
* depth of field: +0x42b = the device byte +0x8c0, 0 for **aperture shape**
  5 (the table's word [1], or `m_eApertureShape`) with
  `CDepthOfField::GetCompositeScatterWidthGather`; +0x314 = max(+0x314,
  !+0x42b, +1 for that shape); then count += max(0, +0x314) and +0x46c =
  max(+0x468, +0x310 + +0x464 − 1) + 1;
* the copy's format: without a copy the effect entry's view format is the
  render-scene format; with mode 8 (+0x423) the LDR format by default (and
  `bVar51`); else the effect format, or with +0x424 the HDR one;
  `ShareRenderTexture(effect, copy)` (local_7b8) when the copy is not
  forced, not mode 8, of the effect format and size — not ported.

The render buffer (0x1403bd3a4..0x1403bd740): 20 RENDERTEXPARAMs {0, 0, 0,
0, 1, 0, 0, 0}; the effect entry at +0x468 (unless +0x42a) {0x40000 with a
copy else 0x100, effect size, effect format, 1, multisampling (none with a
copy), its view format}; the copy at +0x460 {0x100 | 0x80000000 for
RENDERSCENE_EXTERNAL, render-scene size, format, 1, multisampling, view =
format}; auxiliary copies from +0x464 copied from +0x460; auxiliary effect
buffers from +0x46c copied from +0x468 with no multisampling and 0x100 →
0x40000. Each entry without bit 31 has its multisampling checked down
(quality first, then the count) with `CheckDeviceMultisampleMode` (vtable
+0x258) for its format (view, else texture) and the depth format
(0x7fffffff: +0x38's; 0: D24_UNORM_S8_UINT) — not ported, none in the
case; at count 0 the quality is 0. +0x510 = the copy entry's format,
+0x514 = its view format or that. `CRenderTextureArray::Initialize(count,
entries, depth, false, flags)`. Measured with `watch`: 3 × 1512×982
R16G16B16A16_FLOAT, flags 0x100, 0x40000, 0x40000, depth 0x7fffffff,
flags 0.

After it: +0x3e8 (between a copy and the effect buffer) = max(0,
ceil(logf(max((effect used w + 1)/copy used w, …h)) / logf(0.5)) − 1) pool
textures (`CRenderTexturePool::AllocateTexture`, not ported; 0 here);
+0x3f8 < 0 (AUXREDUCEBUFFER) the same from 16 / effect width, pairs
(not ported). Then the GLAREPARAM and `CRenderGlare::Initialize` (ported:
"CRenderGlare" below); the glare modulator work {1 entry}; the effect colour/alpha work
(+0x13c): `Initialize(alpha output 2 ? 2 : 1, {0, back-buffer size and
format, 1}, UNKNOWN, shared, 0)` (ported); depth of field: the aperture
filter format (`m_fmtApertureFilter`, else the effect format) kept when
+0x421 is clear or it is floating point / FX16 and `CheckDeviceFormat(0x20001,
3)` takes it (0x1403be1f9..0x1403be24a; ported), then DOFPARAM and
`CDepthOfField::Initialize` (not ported). The InitializeDevice calls in
order: render buffer, glare modulator work, effect colour/alpha work,
`CRenderGlare` (next: its first device call is a 227×147 texture,
`CRenderGlare::CreateDeviceResources`). **`yebis_probe`: 1792/1792 lines
identical**, to that point.

### `IGPUTexture` (GPUInterfaceTexture.cpp) — ported, `gpu_texture.cpp`

`IGPUDevice::CreateTexture` (0x1403d6800; vtable +0x1e8): (width, height,
levels, usage, format, multisample type, quality, `IGPUTexture**`, flags);
a null out or a zero size is E_INVALIDARG → `IGPUTexture::CreateTexture`
(0x140436c50):

* the description: the size, `levels` (0 = the full chain), one slice;
  usage bit 0 (render target) or 1 (depth) stores the `GPUUtil_GetTypelessFormat`
  (0x1403cfff0) of the format; samples `GPUUtil_GetNumMultisamples` (0 → 1),
  ≥ 2 refused ("Multisample-texture is not supported"); bind 0x20 for
  usage bit 0, 0x40 for bit 1, plus SHADER_RESOURCE (8) unless flags bit 0
  (then usage STAGING 3, CPU read 0x20000);
* `CreateTexture2D`, then `CreateShaderResourceView` {the requested format
  (a depth format through `GetShaderResourceFormatFromDepthStencilFormat`:
  not ported), TEXTURE2D, mip 0, every mip (−1)};
* a new `IGPUTexture` (0xf8 bytes; 0x1404368b0: kind 3, sampler mode −1),
  `RegisterD3DTexture` (0x140436a20, vtable +0x48), created flag +0x20; per
  level the bytes counted (`IncreaseGPUAllocatedMemorySizeInBytes`, not
  kept).

`RegisterD3DTexture`: only a TEXTURE2D or TEXTURE2DMS view; object type 0;
`D3D10BASE__RESOURCE_DESC::SetFromShaderResourceView` (0x140434970: the
resource, `D3D10BASE__VIEW_DESC::Set(SRV)` 0x140433f20 — kind 3, the
view class, MostDetailedMip at +0x28, MipLevels at +0x2c, array fields —
then mip and first slice moved by the caller's offsets, the level sizes);
the pixel description; the level count +0xe4 = the view's MipLevels (as
GetDesc reports it); the usage query (two `CheckFormatSupport`); the view
kept; `CreateLevelSurfacesAttachToTexture` (0x1404366a0, vtable +0x38: one
surface per level); `SetSamplerStateMode(0)` (0x140436580, vtable +0x68:
modes < 0x10).

`IGPUSurface::CreateSurface_D3DTEXTURE_ATTACHED_D3DSURFACE` (0x140435250):
`CreateRenderTargetOrDepthStencilViewFromShaderResourceView` (0x1404340b0)
of (format UNKNOWN, the level as mip offset, the slice, count 1) decides
by the resource's bind: a render target gets a `CreateRenderTargetView`
(format: the SRV's when the resource is TYPELESS, else UNKNOWN; the RTV
dimension by the SRV's: 1D/2D {mip}, arrays and 3D {mip, slice, count},
2DMS nothing, 2DMS array {slice, count}, a cube → dimension 7 with the
array fields) and `RegisterD3DSurface`; a depth target a
`CreateDepthStencilView` (not ported); anything else
`RegisterD3DNonBoundRenderTextureResource` (0x140435880: the descriptions
from the SRV moved to the level and slice, the usage query, no views).
Then the texture's tag, object type 5, the texture (+0xd0), level
(+0xe0), slice (+0xe4).

`IGPUTexture::SetImage2D(data, level, slice, flag)` (0x140436bd0): the
texture's `CheckSetImage2D` (vtable +0x20 → `IGPUPixelContainer::
CheckSetImage2D` 0x14043a4d0: data, not multisampled, a type-3 container
only slice 0, a view surface only level 0 / slice 0, DEFAULT usage), then
the level surface's `SetImage2D` (0x140435950): its own check, then
`UpdateSubresource(resource, firstSlice · mipLevels + mip
(GetD3DSubresourceIndex 0x140434b70), null box, data, width ·
GPUUtil_GetPixelFormatSize(format), 0)`.

`GPUUtil_GetPixelFormatSize` (0x1403cef60): 16 / 12 / 8 / 4 / 2 / 1 bytes
by family (R10G10B10A2, R11G11B10, R9G9B9E5 and the B8G8R8A8/X8 formats
4; B5G6R5, B5G5R5A1 2; R8 and A8 1); `GPUUtil_IsTypelessFormat`
(0x1403d0260): format ≤ 16 with bit `format & 31` of 0x8202, or
`format − 19` ≤ 63 with that bit of 0x9248020422104111.

### `CTextureUtil::InitializeDevice` (0x1403e6890) — the constant textures

In call order (stacks of the default case):

1. `CRenderTexture::InitializeDevice` → `CreateDeviceResources`
   (0x1403d1280): a 16×16 render texture — `T2D#0` (R8G8B8A8_TYPELESS, its
   view and render-target view R8G8B8A8_UNORM). **Not ported yet**: the
   probe makes the same `CreateTexture` call as a stand-in.
2. **The 4×4 dither texture** (+0x21620) — **ported, identical bytes**
   (`texture_util.cpp`): `CreateTexture(4, 4, 1, 0, R8G8B8A8_UNORM, 0, 0,
   …, 0)` (the arguments from the disassembly at 0x1403e6ad0: Ghidra drops
   the stacked ones of a virtual call); the Bayer matrix {0 8 2 10 / 12 4
   14 6 / 3 11 1 9 / 15 7 13 5} (constants 0x140529390, 0x140529370,
   0x140529380, 0x140529360), each v · 0.0625 + 0.03125; texel j of row r =
   (M[r][j], M[r][0], M[r][0], M[r][j]); bytes (int64)(v · 255.99989
   (0x437ffff9)); `SetImage2D` level 0; sampler mode 0xd (point, wrap).
3. **The Gaussian-noise texture** — **ported, all nine levels identical**
   (`texture_util.cpp`): with the flag at +0x21660 (who sets it: not
   read; set in the default case), `CreateTexture(256, 256, 0 levels,
   usage 0, R8G8B8A8_UNORM, 0, 0, +0x21668, flags 4)` (flags from R15 =
   4: only bit 0 is read by `IGPUTexture::CreateTexture`),
   `GPUTexUtil_Build2DMipmaps(texture, ppfx_GaussianNoise, 2.2
   (0x400ccccd), true, true, null)`, sampler mode 0xf (trilinear, wrap).
   `ppfx_GaussianNoise` (0x140530e20, 256 KB RGBA8, `GaussianNoise.obj`)
   is read from the user's acs.exe in memory (`yebis/acs_image.h`).

   `GPUTexUtil_Build2DMipmaps(texture, pixels, gamma, ditherColour,
   ditherAlpha, out)` (0x1403de7e0): level 0 is a copy of `pixels`; level
   n from level n−1 (`GPUUtil_TexLevelDimension` 0x1403cff40 = max(1,
   size >> n)): a pair of columns (2x, 2x+1) where the width halved, else
   column x, the same for rows; per channel `(uchar)(int64)((bias +
   (float)(a + b + c + d)) · 0.25)`; bias 2.0, or with the channel's dither
   flag and the level's larger side ≥ 4 the matrix entry [x & 3][y & 3]
   of {0 2 0.5 2.5 / 3 1 3.5 1.5 / 0.75 2.75 0.25 2.25 / 3.75 1.75 3.25
   1.25} (0x140529350, 0x140529320, 0x140529340, 0x140529310); every
   level to `SetImage2D` (vtable +0x30); the levels freed unless `out` is
   given. **`gamma` is not used** (the 2.2 the caller passes changes
   nothing).
4. **The spectrum** (+0x21670) — **ported, all nine levels identical**
   (`gpu_math.cpp`, `texture_util.cpp`): `CreateTexture(256, 1, 0, 0,
   R8G8B8A8_UNORM, 0, 0, flags 4)`; texel i = `GetABGR8` of
   `GPUMath_Wavelength_to_RGB((float)i · 1.4901961 (0x3fbebebf) + 350
   (0x43af0000), sRGB = true, gamma 2.2, normalise = true, soft clip =
   true, softness 0.2 (0x3e4ccccd))` (arguments from the disassembly at
   0x1403e6f30); texels 0 and 255 all zero; `Build2DMipmaps(…, 2.2, true,
   true)`; sampler mode 3 (trilinear, border).

   **The spectrum's maths** (the disassembly's operation order):
   * `GPUMath_Wavelength_to_CIEXYZ` (0x1403a0ac0): the CIE 1931 table at
     0x141521000 (.data, 97 × {X, Y, Z, λ}, 355..835 nm); λ clamped to it,
     t = (λ − 355) / 5 (a DIVSS), i = (int)floorf(t), next = min(i + 1,
     96), each of X, Y, Z = (next − this) · (t − i) + this; alpha 0.
   * `GPUMath_Wavelength_to_CIEPhotopicLuminousEfficiency` (0x1403a09f0):
     the table at 0x141520d60 (83 × {V, λ}, 375..785 nm), the same
     interpolation with next = min(i + 1, 82).
   * XYZ → RGB with one of two 3×3 matrices loaded onto the stack
     (0x1403a0e4d..0x1403a0f2b; sRGB 3.24047899, −1.53715003, … from
     0x140515d4c…, the other 0.418434381, … from 0x140515c84…): r = ((Y·m4
     + X·m0) + Z·m8) + 0, g = ((X·m1 + Y·m5) + Z·m9) + 0, b = ((X·m2 +
     Y·m6) + Z·m10) + 0.
   * `FUN_1403add60` (no acs.pdb name): over every entry of the XYZ table,
     both matrices' r, g, b (the same arithmetic, the negative entries as
     subtractions), the per-channel maxima from −FLT_MAX (0x140515e40),
     then the largest of the three: 0x14155deec (sRGB), 0x14155defc
     (other). Its flag at 0x141521610 is set to 1 when it runs and never
     cleared: it recomputes on every call. **M (sRGB) = 2.5166893.**
   * `Wavelength_to_RGB(λ, srgb, gamma, normalise, softClip, softness)`
     (0x1403a0db0): XYZ → RGB, alpha 0; a gamma ≠ 1 (UCOMISS) forces
     normalise and soft clip; normalise: k = 1 / M, each channel and
     alpha · k; softness > 0 becomes ((max(g, 0)·0.7152 + max(r, 0)·0.2126)
     + max(b, 0)·0.0722) · softness (0x140515c9c, c60, c38); soft clip with
     s > 0: e0 = expf(0 / s), per channel v = logf(expf(c / s) + e0) · s,
     kept unless v < c or not M ≥ v (then max(c, 0)); with s ≤ 0 every
     channel max(·, 0); alpha = the photopic value; a gamma ≠ 1 raises
     each positive channel (alpha too) to 0.454545438 (0x3ee8ba2e, powf).
     expf, logf, powf are msvcr120's (`core/crt.h`).
   * `COLORT4<float>::GetABGR8` (0x14040e950): per channel 255 from 1 up,
     (uint)(int64)(c · 255.99989) above 0, else 0; R in the low byte.
5. Heat-shimmer particles (`PfxNewArray<PFX_PARTICLE_HEATSHIMMER>`, when
   +0x21680 ≠ 0: not ported) and **the radial falloff** (+0x21678) —
   **ported, five levels identical**: `CreateTexture(64, 64,
   GPUUtil_LevelsFromDimension(64) − 2 = 5, 0, A8_UNORM)`; per level (w = h
   = max(1, 64 >> n), pw = 1/w, ph = 1/h; zero when pw ≥ 1 or ph ≥ 1) u =
   ((((x + 0.5)/w − pw·0.5)·(1/pw)) / ((1/pw) − 1))·2 − 1, v alike, d =
   √(v² + u²) (no square root at 0 and 1), g = expf(d·d / −0.346020728
   (0xbeb129a1)), above d = 0.75 (0x3f400000) times (1 − d)·4, 0 from d =
   1; the byte `GetARGB8(g, g, g, g) >> 24`; `SetImage2D` per level;
   sampler mode 3 (0x1403e700f..0x1403e73ec).
6. **Three 1×1 R8G8B8A8 textures** filled by memset 0x00 (+0x21630), 0x7f
   (+0x21638), 0xff (+0x21640), sampler mode 5 — **ported, identical**.
7. **The depth surface** (+0x21650): `CreateDepthStencilSurface` (vtable
   +0x208; 0x1403d70c0) of the 16×16 render texture's level-0 size
   (its CRenderTexture's +0x80 viewports), D24_UNORM_S8_UINT (0x2d) —
   `IGPUSurface::CreateSurface` (0x140435e80): `CheckFormatSupport` first
   (single-sampled and SHADER_SAMPLE 0x200 → bind + 8), a R24G8_TYPELESS
   texture bound 0x48, `CreateRenderTargetOrDepthStencilViewFromResource`
   (0x140434330: a DSV of TEXTURE2D) and `RegisterD3DSurface` (the depth
   branch: `SetFromDepthStencilView` 0x140434880 with `VIEW_DESC::Set(DSV)`
   0x140433e00; no attachment table) — **ported, identical**.
8. **The 16×16 ramp** (+0x21658): texel i = (i, i, i, i), sampler mode 5
   — **ported, identical**.
9. **The draw buffers** — **ported, identical** (`gpu_buffer.cpp`):
   `CreateVertexBuffer(192, 768, 0x200)` (vtable +0x220) → 768 dynamic
   vertex buffers; `CreateIndexBuffer(8, 1, R16_UINT, 0x800, …, {0, 1, 2,
   3} at 0x1405232a0)` (vtable +0x228) → one immutable index buffer with
   that data; `CreateIndexBuffer(32, 768, R16_UINT, 0x200)` → 768 dynamic
   index buffers. `IGPUBuffer::BuildBuffer` (0x140437730): usage STAGING
   for flags bit 0, DYNAMIC for 0x200, IMMUTABLE for 0x800 (the last test
   wins); bind VERTEX for kind 8 else INDEX; CPU write 0x10000 above
   IMMUTABLE; the same initial data for every buffer; the current buffer
   = count − 1. Its post-loop Map of immutable data never runs (the loop
   clears the flag it tests).

### `CRenderTextureArray` (GPURenderTextureArray.cpp) — ported, `render_texture_array.cpp`

`Initialize` (0x14040ede0): `count` CRenderTextures from the params (one
param for all when shared); a multisampled texture with flag bit 8 gets
0x200 (resolve) unless the array's flags hold 0x10000; the first drawn
texture (not bit 31) with more than one level gets a chain of
ceil(log2 w) single-level textures 2^(ceil(log2 w) − 1) ×
2^(ceil(log2 h) − 1), flags 1; the depth format kept (+0x58; 0x7fffffff =
the device depth surface's). `InitializeDevice` (0x14040f710): once; each
texture's and the chain's InitializeDevice; the multisampling of the last
texture without 0x40000; a depth texture only with flags 0x20000, the
device byte +0x8c3 and no multisampling (not ported); the depth surface as
large as the largest texture without bit 31 and 0x40000, of the depth
format (0x7fffffff → the device depth surface's, D24_UNORM_S8_UINT without
one), tagged 0x10000000 / 0x100 from the textures, attached to slot 8
(vtable +0x48) of each texture surface of its size and multisampling. Not
ported: tiled textures, the second (multisampled-depth) pass. For the case:
three 1512×982 R16G16B16A16_FLOAT render textures (stored TYPELESS), the
1512×982 D24S8 depth surface; the effect colour/alpha work's two 1512×982
R8G8B8A8_UNORM, no depth.

### `CRenderTexturePool` (GPURenderTexturePool.cpp) — ported, `texture_pool.cpp`

A list (+0x38, count +0x40) of references {owned byte, CRenderTexture*}
(0x10 bytes each). `AllocateTextures(n, out[], w, h, format, shareable,
flags, mask)` (0x140411900; `AllocateTexture` 0x1404118a0 is n = 1): with
`shareable`, the list's textures whose +0x10 byte is set and that
`CanBeShared` (0x140412020: used size +0x5c/+0x60, param format +0x44,
param flags +0x38 under the mask) fill `out` first, in list order, up to
n; every slot left empty gets a new CRenderTexture with +0x10 =
`shareable`, `Initialize({flags, w, h, format, 1, 0, 0, 0})`,
`InitializeDevice` at once when the pool has a device (+0x28), appended
as an owned reference; a texture found gets its count (+0x08, 1 from
`CGPUResourceManage`'s constructor 0x1403dd6d0) + 1. `PostTexture`
(0x140411ea0): a reference not owned, at the front or the back, count + 1.
`InitializeDevice` (0x1404120e0): the device kept, each owned texture's
`InitializeDevice` in list order. `ClearAllGPUResources` (0x140411fb0):
each texture's `CRenderTexture::ClearAllGPUResources` (not ported).

CTextureUtil's pool (+0x21608) is shared: the render buffer's reduce
chains (+0x3e0 from the copy, `(int64)(size · 0.5 + 0.99)` per level,
0x1403bd9bb..0x1403bda1c; +0x3f0 pairs for AUXREDUCEBUFFER, from the
effect buffer, 0x1403bdb7b..0x1403bdbe2), the glare's reduce chain and the
depth of field's level textures ask it; its textures are made by
`CTextureUtil::InitializeDeviceSharedTexturePoolWithCheck` (0x1403e57c0)
near the end of `CPostEffect::Initialize`. For the case the original
makes, in this order, 756×491, 378×246 (the glare's), 454×295, 227×148
×3 (the depth of field's), 64×32 … 4×2 R8G8B8A8 (the luminance's).

### `CDepthOfField` (GPUDepthOfField.cpp) — textures ported, `depth_of_field.cpp`

**DOFPARAM** (0x84 bytes; names by use) as `CPostEffect::Initialize` builds
it (0x1403be09c..0x1403be46b): the depth-of-field table at 0x141521690 +
quality · 0x1c holds {float width scale, int aperture levels, int edge
quality, int aperture shape, int level combination, int small width, float
small scale} (q0 {0.25, 1, 1, 1, 1, 128, 0.125} … q3 {0.5, 3, 2, 0, 1, 160,
0.125} … q15 {1.0, 7, 4, 5, 6, 384, 1.0}); the width
(int64)((float)criterion · (scale · sqrtf((aspect / eclipse scale) /
aspect)) + 0.99), min criterion, min effect width, or
`m_uiDepthOfFieldWidth`; the height (int64)(width / (aspect / eclipse
scale) + 0.499998987), below 16 as the glare's. +0x00 0; +0x04/+0x08 the
size; +0x0c the edge type = {0, 0, 2, 6, 6}[edge quality] (0x1403cc0a0,
table at 0x14155df60; −1 → 0x10000000); +0x10 the aperture levels
(`m_uiDepthOfFieldApertureLevels` or the table); +0x14 the filter format
checked above; +0x18 the shape type = {0..5}[shape] (0x1403cc030, table at
0x14155df40); +0x1c the level combination (the table's, < 0 → 6;
`m_eApertureLevelCombination` when ≥ 0; −2 when `m_aApertureLevelBuffers
[0][0]` ≥ 0); +0x20..+0x57 −1, or that init table for a negative
combination; +0x58 −1; +0x5c the small width (`m_uiApertureResultBlurWidth`
or the table); +0x60 the small scale (`m_fApertureResultBlurScale` or the
table); +0x64 `m_bApertureResultBlurModify`; +0x65 1 (reduce); +0x68 2;
+0x6c the device byte +0x8c0; +0x6d shape = 5; +0x70 aspect / image-sensor
scale; +0x74 eclipse / image-sensor scale; +0x78/+0x7c corrugation and
its shift; +0x80 1. `IsSupported_ShaderModel3` is asked for a zero shape
in the init param and its answer dropped (0x1403be256).

`Initialize` (0x14042b7c0): `ValidateInitParam` (0x14041f1c0: ≥ 16×16,
1..7 levels; a negative combination's table is checked there — not
ported, refused), the effect buffer's texture at +0x200, the param at +0x38
and +0xbc (object offsets = param's + 0xbc), `CreateSystemObjects`
(0x1404200a0), ResetDevice. `DOFPARAM::FillDefaults` (0x14041e3b0) is
repeated inline: levels 0 → 2, small width 0 → 160, small scale ≤ 0 →
0.125 (0x3e000000), aspect ≤ 0 → w/h, eclipse ≤ 0 → 1. +0x129 (param
+0x6d, shape 5, composite scatter) fixes the level counts and adds a whole
second path in CreateSystemObjects, CreateApertureFilterLevelParams and
CreateDeviceResources (index and vertex buffers, CPU-made textures) — not
ported, refused with the shape (`CPostEffect` refuses shape 5 earlier).

CreateSystemObjects without it: +0x160 = 0.25; no filter format →
`GetDeviceFormatUsageSupported(0x20001, 3, {10, 10, 11, 28, 2}, 5, 10)`;
+0x144/+0x148/+0x14c the effect texture's used size and format, +0x150 =
the filter format, +0x1f0 = +0x1f8 = 0; `SetDepthOfFieldFactorStore`
(0x14042bd90: a negative store → 16 for an FX16 filter format, 8 for FX8,
else 0; +0x154 = store ≠ 0 or +0x1ac); flag bit 0 = f; with +0x121 the
reduce levels +0x460 = max(0, ceil(logf(max((w+1)/ew, (h+1)/eh)) /
logf(1/ratio)) − 1); its own pool (+0x468); +0x228 = 0;

* `CreateApertureFilterLevelParams` (0x14041f750): +0x1c4..+0x1d3 = −1,
  +0x1e8 = 0; the combination tables laid on the stack (replayed from the
  disassembly; {a, b} per level, {−1, −1} ends): 0 {0,0}{1,1}{2,1}{2,2},
  1 {0,0}{1,1}{1,2}{2,2}, 2 {0,0}{0,1}{1,1}{1,2}, 3 {0,n}{0,2}{1,2}{2,2}
  (n = 1.2 (0x1404ae7ec) > effect width / width), 4 {0,0}{0,1}{0,2}{1,2},
  5 {0,0}{0,1}{0,2}{1,2}{1,3}, 6 {0,0}{0,1}{0,2}{0,3}; the combination
  min(+0xd8, 6), or the param's own table when negative. Per level i: b =
  the entry's b while its a ≥ 0; level 0 is "small" (k = 1) when its width
  ≤ the small width or ≤ effect width · small scale; a later level whose a
  differs from the previous one's (or past the table) halves
  ((int64)(size · 0.5 + 0.99), at least 3) and, if small, k = min(k+1,
  3); the widening factor {0, 0.5, 0.75, 1}[k] (0x14052dce8) — when > 0 the
  filter size is min(2w, effect w) × min(2h, effect h); the record {w, h,
  filter w, filter h, shape type, b, …, widened, factor} goes to
  `DOFLEVELPARAM::Initialize` (0x14041e420) with the edge type and +0x128;
* `DOFLEVELPARAM::SetApertureFilterDiameter` (0x14041e5f0): diameter =
  {3,5,9,17,−1 / 2,3,5,9,−1 / 3,5,9,15,−1 / 1,2,3,4,−1 / 3,5,9,17,−1 /
  0,1,2,3,4 / 3,5,9,−1,−1 / 3,5,9,−1,−1}[shape type][b]; the radius by
  shape type: 0 d·1.05 (0x1404f959c), 1 (int)(d·2 − 1)·0.95 (0x1404b5a28),
  2 sqrtf(2)·d, 3 powf(2, d)·2 − 1, 4 d, 5 FUN_140431620 (not ported), 6/7
  sqrtf(2)·d; the integer part at +0x1c; +0x24 = radius (+ factor when
  widened and not shape 5);
* `DOFLEVELPARAM::Initialize`: +0x30 = +0x24 / height; the shared-texture
  count +0x60 by shape type: 0 (d = 17 → 2 − +0x128), 1 (d > 1), 2 and 5
  1, 3 min(d − 1, 2), 4 (d < 4 ? 0 : 4), 6 3, 7 4; a wider filter adds 1
  for shapes 1..3, 5, 0 with d > 16, 4 with d > 8, else at least 1; edge
  bit 1 without bit 2 adds 1; +0x70 = widened;
* `UpdateApertureFilterLevelParams` (0x14041fdb0): per level the pass
  constants +0xc0..+0xf4 from +0x30, the previous level's, +0x140 bits 1
  and 2 and +0x1b0/+0x1bc/+0x1c0 (constants 0x3f1c28f6, 0x3f028f5c,
  0x3f7ae148, 0x3f933333, 0x38d1b717, 0.25) — read from the decompilation
  only, **not ported** (no device call depends on it).

Then: the effect texture posted to the front of its own pool when edge
bit 3 is clear and it `CanBeShared` at (w, h, filter format, f, 0)
(+0x208); per level: +0x40 = 0, its own pool's texture (+0x38: w × h,
filter format, shareable unless edge bit 3, f, mask 0); +0x60 textures
from CTextureUtil's pool (+0x68: w × h, filter format, shareable, f, mask
1); +0x70 at the filter size in +0x150's format (+0x78); without the
result blur modify the result +0xa0 {f, filter size, +0x150}, with it
+0x80 {size} and, for a wider filter, +0x88 {filter size}, +0xa0 the
latter; edge bit 2: two {f, size, filter format} at +0x48/+0x50, +0x58 =
+0x50, and +0xa8 (+0x90/+0x98 with the modify) the first of them when the
filter size and formats agree, else new; +0x15c = 0; +0x220 its own
texture with edge bit 2 and +0x1f0, else the effect texture (count + 1);
the reduce chain (+0x458) from the effect's used size in CTextureUtil's
pool ((int64)(size / ratio + 0.99), the effect's format) — for the case
756×491, the glare's, shared; +0x194 = −FLT_MAX; +0x140 = the edge type;
`SetResultBlurScale(1)` (0x14042bcd0: with the modify, +0xa0 = +0x88 and
+0xa8 = +0x98 where they exist; 0 picks +0x80 and +0x90).

`InitializeDevice` (0x140430090) → `CreateDeviceResources` (0x140422750)
without the composite scatter: its own pool's `InitializeDevice`; per
level the result (+0xa0, or +0x80 and +0x88), +0x48/+0x50, +0xa8 unless it
is +0x48 (with the modify +0x90, +0x98), +0xb0, +0xb8; +0x220 unless it is
the effect texture; +0x218 = 0. For the case (levels 454×295, 227×148,
227×148 of combination 1, shape 3, edge type 2): the own pool's 454×295
and 227×148 (level 2 shares level 1's), the three results, and
CTextureUtil's pool gets 454×295 and three 227×148 (counts 1, 2, 3) —
**`yebis_probe`: 2100/2100 lines identical**; the shared pool in order
756×491, 378×246, 454×295, 227×148 ×3, as the original makes it.

### `CTextureLuminance` / `CTextureLuminanceManage` (GPUTextureLuminance.cpp) — textures ported, `texture_luminance.cpp`

`CPostEffect::Initialize` (0x1403bec84..) makes per effect view the scene
luminance query (`m_pAutoExposureParam[i].m_pQuerySceneLuminance`, +0x1c8
+ i·0x68 + 0x60) with TEXLUMMANAGE_PARAM {5, w, h, 0} — w =
`GPUMath_AdjustTextureSizeRoundDown(effect used width >> 3)` (0x1403cdb70:
(int)pow(2.0, (int)(log(n) / log(2.0))), the CRT's double functions), h
alike; a width over 128 → 128 and h = (int64)(128.0 / aspect +
0.499989986 (0x3efffeb0)) — and the scene depth query
(`m_pAutoFocusParam[i].m_pQuerySceneDepth`, +0x1d0 + i·0x48 + 0x40) with
{1, 1, 1, 0}. For the case 189 → 128, 122 → 64.

`CTextureLuminanceManage::Initialize` (0x140433110) → CreateSystemObjects
(0x140432ea0): the param at +0x38; a CTextureLuminance (+0x48); a render
texture (+0x50) {0x400, w, h, R8G8B8A8_UNORM, 1}; the luminance's +0x40 =
kind 0 → 0, 1 → 3, else kind − 1; its CreateSystemObjects(+0x50, ratio
+0x44, mode 0). `CTextureLuminance::CreateSystemObjects` (0x140431b70): its
1×1 target (+0x38) {0x1400, 1, 1, R8G8B8A8_UNORM}; the mode (+0x68); the
source's used size rounded down to powers of two (inline, double); reduce
levels +0x88 = max(0, ceil(logf(max(1/w, 1/h)) / logf(1/ratio)) − 1) (ratio
≥ 2), each from CTextureUtil's pool ((int64)(size / ratio + 0.99),
R8G8B8A8_UNORM, shareable, 0, 0) — 64×32 … 4×2 for the case.

`CTextureLuminanceManage::InitializeDevice` (0x1404339e0): +0x50's, then
the luminance's (0x140432b60 → CreateDeviceResources 0x140431ed0: its
target, sampler mode 5; mode 0 → 2 with the device byte +0x8c6, else 4
with occlusion queries (+0x8c8), else 1; modes 3/4 make occlusion queries
(vtable +0x238 `CreateQueryOcclusion`: 1, or +0x40 — not ported); modes
1..3 the staging surface (+0x98) through `IGPUDevice::CreateSurface(w, h,
format, out, 1)` (0x1403d72b0, vtable +0x218: usage 0, flags 1 → STAGING,
CPU read)), then its history reset (+0x500 = 4, +0x504 = 0.25, +0x508 = 2,
17 entries — not ported). `InitializeValue` (0x140433820): the history
from a value, a colour and four scales, then `ColorFill` of +0x50 — only
the fill is ported (the values come from CPostEffect's defaults).

### The end of `CPostEffect::Initialize` — ported

After the luminance queries (and +0x140..+0x180, feedback — none here):
the InitializeDevice calls (render buffer, glare modulator work, effect
colour/alpha work, glare, depth of field, +0x140..+0x180, feedback, per
view the luminance then the depth query), `CTextureUtil::
InitializeDeviceSharedTexturePool` (0x1403e5920 → WithCheck 0x1403e57c0:
the shared pool's InitializeDevice), +0x21610 = 1; the parameter defaults
(0x1403bfaa0..0x1403c06a4: render-scene parameters, matrices) and
`UpdateParameters` (called at 0x1403c06a4) — no device calls, ported (see
"CPostEffect's bytes and UpdateParameters"); then the clears:
`CTextureUtil::ClearAllGPUResources` (its pool), the render buffer's
`CRenderTextureArray::ClearAllGPUResources(null, 1.0 (0x1414196f0), 0)`,
`CRenderGlare::ClearAllGPUResources`, the depth of field's (with +0x128),
the feedback arrays, +0x3e0, +0x3f0 pairs; `InitializeAutoExposure` and
`InitializeAutoFocus` (0x1403c83d0, 0x1403c8540: per view
`InitializeValue`); finally `SetRenderTarget(0, +0x20)` and
`SetDepthStencilSurface(+0x28)`. **`yebis_probe`: 2475/2475 lines, the
whole of Initialize, identical.**

The clears: `CRenderTexture::ColorFill` (0x1403d2ff0; `ClearAllGPUResources`
0x1403d3390 is ColorFill(colour, −1)): render target 0 and the depth
surface kept (`GetRenderTarget(0, &out)`, `GetDepthStencilSurface(&out)` —
Ghidra drops the out arguments and prints the restore as SetRenderTarget(0,
0); the disassembly passes the kept one), `ApplyRenderState_ScissorTestEnable
(0)` (vtable +0x100: E_NOTIMPL), per level SetDepthStencilSurface(null),
SetRenderTarget(0, the level's surface), `IGPUDevice::Clear(0x10000000,
colour, 1.0, 0)` (0x1403d64c0, vtable +0x1a0: bit 28 clears every colour
view of render target 0's output-merger arrays, flags & 3 its depth view),
the render surface skipped as the same surface; then both put back.
`CRenderTextureArray::ClearAllGPUResources` (0x1404104e0): the same per
texture and level but with the array's depth surface (dropped when smaller
or of other multisampling) and flags 0x10000000 | 1 (| 2 with stencil bits:
`DoesHaveGPUStencilBits` 0x1404115d0 reads +0x5c, set only by the depth
texture path), then the chain textures with no depth. `CRenderGlare::
ClearAllGPUResources` (0x14041c400) and `CDepthOfField::
ClearAllGPUResources` (0x14042b930): their members in the order noted in
`render_glare.cpp` and `depth_of_field.cpp` (the latter clears +0x50 twice
when +0x58 is set).

### The sources — ported, `post_effect_sources.cpp`

`CPostEffect::RegisterDeviceTexture` (0x1403afd00): two maps keyed by the
application's view — +0xb0 view → IGPUTexture, made by
`IGPUDevice::CreateTexture(w, h, 0, 0, format, view, out)` (0x1403d6ba0,
vtable +0x1e0: a zero size is E_INVALIDARG; `CreateTexture_GPUDEVICETEXTURE`
0x140437040 → `CreateTexture_D3DTexture(view, srgb)` 0x140436f50 →
`RegisterD3DTexture` — the srgb bool is not read there), and +0xc0 view →
CRenderTexture, made by `CRenderTexture::InitializeDeviceTexture(device,
texture)` (0x1403d24d0, vtable +0x28: the texture's level count, level
surfaces and viewports; render and resolve surfaces = level 0's for a
render-target texture; param {0, w, h, the pixel format, levels}; +0x74 |=
2 off powers of two; +0x6c = 0, +0x70 = 1) — each on first use.
`SetEffectSource(view, w, h, format, kind)` (0x1403c7150): +0x58 the view's
render texture, +0x60 the kind. `SetDepthFactorSource(source, view, w, h,
format, factor format, scale, offset)` (0x1403cb120): +0x6c9 = 1; the
view's render texture (registered unless its texture exists), then
(0x1403caf70) — EPFX_DEPTHFACTORSOURCE R 0, G 1, B 2, A 3, DEPTHTEXTURE 8,
AUTO 9; EPFX_DEPTHFACTORFORMAT DEPTHVALUE 0, EFFECTFACTOR 1,
EFFECTFACTOR_OPTIMIZED 2, CIRCLEOFCONFUSION_TOSCREENRATIO 3, AUTO 5 (acs.pdb)
—: source AUTO → R for D32_FLOAT_S8X24 / R32_FLOAT / D24_UNORM_S8_UINT /
D16_UNORM (0x80210000100000), else A; with no texture DEPTHTEXTURE (+0x3d8)
or A; format AUTO → DEPTHVALUE for those formats, else 2; a texture without
DEPTHFACTORSOURCETEXTURE (+0x3fc) is E_NOTIMPL; a texture (not for the
depth texture) at +0x400 / +0x50 with the scale and offset, else none with
1 and 0; +0x408 source, +0x40c format, +0x410 scale, +0x414 offset, +0x418
1/scale, +0x41c −offset/scale. **`yebis_probe`: 2485/2485.**

### `CRenderGlare` (GPURenderGlare.cpp) — textures ported, `render_glare.cpp`

**GLAREPARAM** (0x64 bytes; acs.pdb has no layout, names by use) as
`CPostEffect::Initialize` builds it (0x1403bdbf9..0x1403bde66): +0x00 flags
0; +0x04/+0x08 the effect size; +0x0c the glare width =
(int64)((float)criterion · (scale · sqrtf((aspect / glare aspect scale) /
aspect)) + 0.99 (0x3f7d70a4)) — Ghidra prints the product ungrouped; the
disassembly multiplies scale by the root first — then min(criterion),
min(effect width), or `m_uiGlareWidth`; the scale `m_fGlareWidthScale` or
the table at 0x141521650 ({float scale, int bloom levels} per glare
quality: 0.125/2, 0.15/3, 0.2/4, 0.25/5, 0.375/6, 0.5/7, 0.75/8, 1.0/9);
+0x10 the height = (int64)(width / (aspect / glare aspect scale) +
0.499998987 (0x3effffde)); below 16 the smaller side becomes 16 and the
other (int64)(aspect · width + 0.4999…) or (int64)(16.0 (0x1404afed8) /
aspect + 0.4999…) — as the binary does it; +0x14 0; +0x18 the result blur,
+0x1c its max width (else effect width / 2); +0x20 glare format, +0x24
partial format, +0x28 effect format; +0x2c bloom levels
(`m_uiGlareBloomLevels` or the table); +0x30..+0x3c 0; +0x40 star streaks,
+0x44 star softness; +0x48 ghost, +0x49 afterimage, +0x4a MODE_LOW (flags
bit 7); +0x4c effect views; +0x50 1 (reduce), +0x54 2 (the reduce ratio);
+0x58 LIGHTSHAFT, +0x59 +0x129, +0x5a +0x139; +0x5c aspect /
image-sensor scale; +0x60 eclipse scale / image-sensor scale.
`GLAREPARAM::FillDefaults` (0x1404131e0): bloom levels ≤ 0 → 8; +0x30 ≤ 0
→ 2 (the levels kept at full size); streaks < 0 → 16, ≤ 16, ≥ 1 with the
light shaft; bloom levels ≤ +0x30 − 2 + (int)(logf(w) / logf(2)); effect
views ≥ 1; blur clamped to 0..1, its max width 0 → effect width / 2, blur 0
when the glare is not narrower than it; +0x5c ≤ 0 → w/h; +0x60 ≤ 0 → 1;
partial and effect formats default to the glare format.

`Initialize` (0x14041c290): the checks (w, h ≥ 16; bloom levels, streaks ≤
16; with +0x50 an effect size), the param at +0x38 and +0x9c (the object's
offsets below are the param's + 0x9c), `CreateSystemObjects`
(0x140413c00):

* FillDefaults; +0x2e8 = bloom levels, +0x31c = softness; no glare format
  → `GetDeviceFormatUsageSupported(0x20001, 3, {10, 10, 11, 24, 28, 87,
  88}, 7, 10)` on the global device;
* +0x260 reduce levels (with +0x50) = max(0, ceil(logf(max((w+1)/ew,
  (h+1)/eh)) / logf(1/ratio)) − 1), each a pool request
  (`CRenderTexturePool::AllocateTexture` 0x1404118a0) of (int64)(size /
  ratio + 0.99) in the effect format with the light shaft, else the glare
  format; flag bit 28 adds 0x1000000 on even, 0x2000000 on odd levels;
* +0x248 (array): {f, w, h, source} (f = flags bit 0, source = effect format
  with the light shaft, else glare), the modulator's {f|8} or an unused
  bit-31 entry, {f|8}, and with a softness {f|8, glare format}; bit 28
  alternates 0x2000000 (even) / 0x1000000 (odd) on entries here and below;
* +0x2b8 {f, w, h, partial}; +0x2c0 (+0x59), +0x2c8 (+0x14) the same;
  +0x2d0 (blur > 0) {min(2w, max width) × (int64)(that / (w/h))};
  +0x270 {f (|0x1000000 with bit 28)}; +0x288, +0x290 (streaks > 0) alike;
* the bloom levels +0x268[i], with a 0x38-byte record each at +0x278: r = i
  − +0x30 + 1; r ≥ 1 → scale `powf(2, −r)`, 3 textures, else 1 and 2; size
  (int64)(w·scale + 0.99), 3 when ≤ 3; a fourth twice the size when r ≥ 1
  and (width ≤ effect width / 16 or the last level); all {f|8, glare
  format}; the record: r, scale, `powf(2, i)·scale`, texture 2 (or +0x248's
  texture 2), textures 0, 1, the doubled one, 0;
* +0x280 (streaks > 0): streaks + 2 of {f|8, partial}; +0x298 (ghost): 2
  shared; +0x2a8 (afterimage): per view 2 shared of {f|0x408}; +0x2b0 1.0
  per view; +0x2d8 {f (|0x1000000)}, +0x2e0 {f} (light shaft);
* then about seventy parameters with fixed values (+0x118..+0x32c; in
  `RenderGlare::State` by offset, purpose not established).

`InitializeDevice` (0x14041ccb0) → `CreateDeviceResources` (0x140415520), in
this order: +0x248, +0x2b8, +0x2d0, +0x2c8, +0x2c0, the bloom levels,
+0x270, +0x280 (then `SetSamplerStateMode_Filter` (vtable +0x78) 1 for the
first `streaks` textures, else 0), +0x288, +0x290, +0x298
(`SetSamplerStateMode_Address` (+0x80) 0 each, then 1 for the first),
+0x2a8, +0x2d8, +0x2e0; with the ghost the 64×64 A8_UNORM radial fade
(+0x2a0): `CreateTexture(64, 64, 1, 0, 0x41)`, texel = GetARGB8 >> 24 of
`GPUFillTexture_RadiusFade` (0x1403de070) at ((x + 0.5)·(1/64), (y +
0.5)·(1/64)) with texel size 1/64 and inner radius 0.5, `SetImage2D(…, 1)`,
`SetSamplerStateMode(0)`. For the case: 39 textures, 227×147 (R16G16B16A16
for +0x248's two, R11G11B10 elsewhere), 454×294, 114×74, 57×37, 29×19,
58×38, and the fade — **`yebis_probe`: 2065/2065 lines identical**, the
fade's bytes included. Next in the original: `CDepthOfField::
CreateDeviceResources` → `CRenderTexturePool::InitializeDevice` (454×295).

### CPostEffect's bytes and `UpdateParameters` — ported, `post_effect_params.cpp`, `post_effect_update.cpp`, `depth_of_field_optics.cpp`

The measure: the oracle's `peek 0x14155d670 0 3032` after Initialize
(`captures/yebis/pfx_after_init.hex`) against our `PostEffectImage`
(pointer words skipped). **0 of 758 words differ** (`yebis_probe`).

`UpdateParameters` (0x1403b9d70) runs at the end of Initialize
(0x1403c06a4), in `EndPostEffectScene_Process` (0x1403b855b, 0x1403b8989),
`BeginTemporaryFilter` (0x1403b0383) and `ApplyDepthOfFieldFilter`
(0x1403c628d). Its parts, in order:

* `UpdateParameters_ChangeFormat` (0x1403b8f00): tonemap AUTO (+0x6fc =
  −1) → 2, or with +0x428 0x50005 (0x30002 with +0x424), with +0x422 alone
  0x50008 (0x30002 with +0x424); with +0x423 a low half of 8 takes the
  high half's; +0xba2 = the halves equal; +0xba3 = +0x427 and a low half ≠
  8; +0x50c = `FUN_1403cbef0(+0x6fc, +0xba3)` — the table {0, 1, 10, 2, 4,
  6, 8, 14, 1} (`FUN_1403cbe60`, built from 0x14051db50 / 0x14051dba0) by
  the low half, the even entries moved up one with +0xba3, and with +0xba3
  and unequal halves 0x30001 → 12, 0x30002 → 13, else −1; +0x4e8..+0x4fc
  by the high half (0x30000..0x70000: +0x4f4/+0x4f8 {3, 16}, {6, 17},
  {9, 18}, {12, 19}, {15, 0}, +0x4f0 = 2, 5, 8, 11, 14 minus +0xb85);
  +0x500..+0x508 those three with 1, 4, 7, 10, 13 moved up one; +0xb0c =
  +0x700 / +0x704 clamped to [0.1 (0x3dcccccd), 32 (0x42000000), or 16
  (0x41800000) with +0x426].
* `UpdateParameters_DepthOfFieldOpticalParameters` (0x1403b92f0): +0x6c9 =
  0, +0xb88 = 0; the focus range +0x724/+0x728 from +0x71c/+0x720 clamped
  into (near, far·0.99 (0x3f7d70a4)) and (.., far), a far end ≤ 0 the far
  plane, one not past the near end moved 1 % (0x3c23d70a) towards far;
  +0x9ac the light shaft's effective switch; the factor store
  (`UpdateParameters_DepthOfFieldFactorStore` 0x1403b8df0: the smallest
  fixed-point width — FX8 8, FX16 16, `FUN_1403cc3e0` — of the copy's
  format (+0x460, else +0x510; the depth-factor source's when set), the
  effect buffer's (+0x468) and the aperture filter's (depth of field
  +0xd0), 0 when none; `SetDepthOfFieldFactorStore`); +0xbb0 = −1; the
  depth range narrowed by the motion-blur, heat-shimmer and antialias
  falloffs (refused); `CDepthOfField::SetDepthOfFieldParameters(near, far,
  +0x538, +0x53c, +0x540, +0x6cc, +0x6d0, +0x6d8, {0,1,2,3}[+0x6d4], +0x6dc,
  +0x6e0, +0x6ec, +0x6f0, 0)`, depth of field +0x380 = 0 (the optical
  vignetting, mode 2: refused); +0xb88 = depth of field +0x164; +0xba8 =
  `GetAiryDiscDiameterToScreenRatio(+0x9b0, 1)`·0.5; +0xb87 = +0x6d8 > 0,
  0 < near < far, +0xb88, +0x930; without it +0xb9c = far, +0xb8c = 1,
  +0xb90 = 0 (+0x72c's float-format range: refused), with it +0xb9c =
  +0x6cc and +0xb8c..+0xb98 the depth of field's +0x1b4..+0x1c0; then
  +0xb94 = 1/+0xb8c, +0xb98 = −(+0xb90/+0xb8c).
* `UpdateParameters_Base` (0x1403b46c0): `EffectiveApertureAiryDiscEnable`
  (0x1403ba090; +0xba5), +0xbcc (ambient occlusion: +0xab9 with
  +0xac8..+0xad0 > 0, off with +0x6ea), +0xbac, +0x991, +0x999, +0xaf9,
  `EffectiveHeatShimmerParticleEnable` (0x1403ba2e0; +0xbc4 u16 = 0),
  +0xbc7, +0xbc6, +0xbc8, +0xbc9, the glare's light shaft
  (`CRenderGlare::SetLightShaftEnable` 0x14041ca60: +0x1b0), +0xbad =
  +0xbb4 = 0, +0xbb0 = −1, the motion blur (refused), +0xbb8,
  `GetAntialiasFalloffEnable` (0x1403baba0) into +0xbca, +0xbcb, +0x98 =
  0, +0xbcd, +0xb89, +0xbce, +0xb8a, +0xba0, +0xba1.
* The glare: `SetPerspectiveByFrustum(+0x538, +0x53c, +0x540)`
  (0x14041d360: +0x128 the tangent, ≤ 0 → tanf(0x3ec90fdb), +0x12c,
  +0x130, +0x124 = atanf·2); glare +0x150 = +0x730 ≠ 0; the vignetting
  modes 1..3 (refused).
* `UpdateParameters_TonemapDestination` (0x1403b9cd0): +0xbd0 = +0xd0,
  else +0xd8's level surface (vtable +0xa0), else +0xe0's current one,
  else the back buffer (+0x20).
* `CTextureUtil::SetRenderSceneHeightReverse_Gcm` (0x14040d930):
  CTextureUtil +0x2161c = 0 whatever the argument.

The depth of field's optics (from the disassembly,
`ghidra_projects/decomp/dis_dof_optics.txt`; offsets on CDepthOfField):

* `SetDepthOfFieldParameters` (0x14042c730): +0x168 near, +0x16c far,
  +0x174 the tangent (≤ 0 → tanf(0x3ec90fdb)), +0x178/+0x17c the offsets,
  +0x170 = atanf·2, +0x188 the focus distance, +0x190 the image diameter;
  then `CalculateOpticalParameters`; +0x164 = usable and 0 < +0x170 < π.
* `CalculateOpticalParameters` (0x14042c150): +0x3b0 =
  `CalculateMaximumAperture(+0x170, +0x188, +0x190)`; the focal length f
  (+0x180) = ((focus·diameter)·0.5) / ((tan·2)·0.5·focus + diameter·0.5),
  or diameter / ((tan·2)·0.5·2) without a focus; parameters 1 and 3 with
  a8 > 0 and a9 ≠ 0 take the aperture from sign(a8 − focus)·|a9|·(tan·2)·
  (focus − f)·(a8 − f) / (a8 − focus); then by parameter — 0 an f-number,
  1 a diameter, 2 and 3 the same scaled by powf of the two focal lengths —
  snapped by `GetStopUnitFnumber` (0x140431680: 2^(floorf((log₂ f·2)/unit
  + 0.49999 (0x3efffeb0))·unit·0.5) with a unit +0x388 > 0) and limited by
  +0x3b0 when +0x38c; +0x198 the f-number before the limit (at least
  +0x3b0 with +0x38c); unusable without a focus or a diameter, else a
  missing f-number is 1e20 (0x60ad78ec); the circle of confusion (+0x19c) =
  diam·f/(focus − f), its ratio to the diameter (+0x1b0); the factor
  transform (+0x1b4..+0x1c0) {x, y, 1/x, −y/x}: with the store on (+0x154
  = 1) and a store > 0, x = ratio/(lim + ratio) clamped to [1e-4
  (0x38d1b717), 0.5], lim 0.2 / 0.4 / 1 for a store ≤ 8 / ≤ 10 / more
  (raised by a10's ratio), y = 1 − x; store 0: x = 64000 (0x477a0000) /
  |(n − focus)/n − 1|, y = −x; otherwise {1, 0, 1, 0} (0x140515190).
* `CalculateMaximumAperture` (0x14042bec0): 0 without +0x394; +0x394
  without +0x398; else powf((the focal length)/f₃, 1 − e)·s, the lens
  lengths +0x398, +0x3a4, +0x3ac converted from fields of view by
  `GPUMath_LensFocalLengthFromFov` (0x14039f0a0) unless +0x39c; e = +0x390
  without +0x3a0, else 1 − log(num/s)/log(f₇/f₃) in three cases by +0x3a8
  and +0x3a0 against +0x170 (spelled out in `depth_of_field_optics.cpp`).
* `GetAiryDiscDiameterToScreenRatio(a, b)` (0x14041efc0): ((+0x188·+0x18c)
  /(+0x188 − +0x180))·(a·2.4392 (0x401c1bda)) / b / +0x190.
* `SetScatterIndirectBokehAberrationType` (0x1403ce4c0), the defaults'
  +0x229, +0x280, +0x3b4, +0x3b8, +0x3c0, `SetMaximumApertureAdaptive`
  (0x1403c31f0: +0x390..+0x3ac), `SetApertureStopUnit` (0x1403c3160:
  +0x388), `SetApertureBokehAnamorphicFocusEnable` (0x1403c3430: +0x3bc,
  only with the composite scatter, +0x129).

### The case setters — ported, `post_effect_setters.cpp`

The measure: the oracle's `peek 0x14155d670 0 3032` after the case's
setters (`captures/yebis/pfx_before_apply.hex`). **0 of 758 words
differ** (`yebis_probe`, the setters called in `image.script`'s order).

Every IPfxBaseContext wrapper the case calls only forwards to CPostEffect,
but three touch the object themselves: `GetAutoExposureAdjusted`
(0x14039bf00: the view's +0x54), `SetGlareGenerationRangeScale`
(0x14039d340: +0xb78), `SetGlareBloomLuminanceGamma` (0x14039d360:
+0xb7c). The CPostEffect setters, each with its writes:

| setter | address | writes |
|---|---|---|
| SetDepthFactorRangeFloatOptimizeEnable | 0x1403c49a0 | +0x6c9 = 1, +0x72c, depth of field +0x1ac |
| SetApertureAiryDiscEnable | 0x1403c46c0 | +0x9ad, 0 without the init flag +0x12a (failure) |
| SetRenderSceneCameraMatrix | 0x1403c2040 | +0x6c9 = 1; +0x55c the matrix (`MATRIXT44::Set` 0x1403ce370, a copy), handedness changed unless right-handed, +0x59c its inverse; none → both identity |
| SetRenderSceneViewMatrix | 0x1403c2190 | +0x6c9 = 1; +0x55c the view's inverse, handedness changed unless right-handed, +0x59c the inverse of that; none → both identity |
| SetAutoExposureEnable | 0x1403c86e0 | per view (−1 the active +0x1c0, 0x7fffffff all, of +0x2dc) +0x00; 0 and failure without the query (+0x60) |
| SetAutoExposureDelay | 0x1403c8b80 | +0x20 delay, +0x1c mode |
| SetAutoExposureRange | 0x1403c8a20 | lo ≤ hi (else E_INVALIDARG, nothing written): +0x24, +0x28 |
| SetAutoExposureMeteringArea | 0x1403c8c20 | a negative size moves the origin back, the area kept in [0, 1]: +0x0c w, +0x10 h, +0x14 x, +0x18 y |
| SetAutoExposureMiddleGray | 0x1403c8ac0 | 0 < gray < 1 (else E_INVALIDARG): +0x04, +0x08 |
| SetTonemapViewportScale | 0x1403c6f70 | a zero scale is 1: +0x42c, +0x430, +0x434, +0x438 |
| SetHeatShimmerParticleEnable | 0x1403c49d0 | +0x6c9 = 1; +0xa40, 0 without +0x133 |
| SetDepthOfFieldEnable | 0x1403c3130 | +0x930, 0 without +0x128 |
| SetLightShaftEnable | 0x1403c28f0 | the glare's (0x14041ca60: +0x1b0, on only with its param's +0xf4), +0x671 = glare +0x1b0 |
| SetChromaticAberrationEnable | 0x1403c4620 | +0x990, 0 without +0x138 (the second argument unread) |
| SetFeedbackEnable | 0x1403c5370 | +0x931, 0 without +0x134 |
| SetGlareShape(EPFX_GLARESHAPE) | 0x1403c26e0 | +0xb18 (the PFX_GLARESHAPEDEF overload 0x1403c26f0: −1 and the definition at +0xb1c..+0xb63) |
| SetGlareGhostConcentricDistortion | 0x1403c2ae0 | glare +0x198 |
| SetGlareBloomFilterThreshold | 0x1403cb530 | glare +0x310 |
| SetGlareBloomGaussianRadiusScale | 0x1403cb4f0 | glare +0x314 |
| SetGlareBloomNumLevels | 0x1403cb3b0 | glare +0x2e8 = n in 1..param's +0xc8, else +0xc8 |
| SetGlareStarFilterThreshold | 0x1403cb570 | glare +0x318 clamped to [1e-5 (0x3727c5ac), 0.9999 (0x3f7ff972)] |
| SetGlareStarSoftness | 0x1403cb460 | glare +0x31c = v (> 0, with param's +0xe0 > 0), else +0xe0 |
| SetGlareStarLengthFovDependence | 0x1403cb4b0 | glare +0x1a4 |
| SetGlareResultBlur | 0x1403cb410 | min(v, 1) for v > 0, then `CRenderGlare::SetResultBlur` (0x140413850: +0x32c; 0 and failure without +0x2d0; < 0 the param's +0xb4) |
| SetGlareAnamorphicLensFlareEnable | 0x1403c2a60 | glare +0x16c |
| SetLensDistortionEnable | 0x1403c4370 | +0x948, 0 without +0x129 |
| MultiplyMatrixColorSaturation(i, s) | 0x1403ca210 | +0x760 + 0x40·i times `GPUMath_ColorMatrixSaturation(s, s, s, false)`; +0x8e0 + i = 1 |

`SetEffectSource` writes +0x58, +0x60; `RegisterDeviceTexture` leaves the
maps' sizes at +0xb8 and +0xc8 (MSVC's std::map: head, size);
`SetDepthFactorSource` +0x6c9, +0x408..+0x41c.

The matrix helpers (`gpu_math.cpp`; scalar code, checked in the
disassembly `ghidra_projects/decomp/dis_matrix.txt`):
`GPUMath_MatrixInverse<float>` (0x1403cc630) is Gauss–Jordan with the
columns pivoted by magnitude (float(fabs(double)), the first largest
kept), 1/pivot scaling the pivot column, x − (a/b)·y elimination, and
stops on a zero pivot without writing its output (the setters then copy
an uninitialised stack: refused); `GPUMath_MatrixChangeHandedness`
(0x1403a23a0) negates [0][2], [1][2], [2][0], [2][1], [2][3], [3][2];
`MATRIXT44_MatrixMultiply<float>` (0x1403aeea0) sums ((a₀b₀ + a₁b₁) +
a₂b₂) + a₃b₃ into a temporary; `GPUMath_ColorMatrixSaturation`
(0x1403a3600) weights 0x3e59b3d0, 0x3f371759, 0x3d93dd98 (sRGB:
0x3e990abb, 0x3f162c13, 0x3dea747e), diagonal (1 − w)·s + w, the rest of
the row (0 − w)·s + w.

## Debt: what YEBIS still needs (parked 2026-11-22)

The maintainer parked YEBIS on 2026-11-22: the scene renderer comes first,
measured against the original with `video.ini [POST_PROCESS] ENABLED=0`
(the plain `CameraForward`, ksCameraYebis.md "Post-processing off"). Where
YEBIS stands: Initialize, `UpdateParameters`, the case's setters and the
sources match the original (2485/2485 device calls; CPostEffect's bytes 0
of 758 words differ after Initialize and after the setters). What is left,
in the order it is needed:

1. **The frame on the CPU** — `ApplyEffects` → `BeginPostEffectScene` →
   `EndPostEffectScene` → `_Process` / `_PreProcess` / `_InternalProcess`,
   `ApplyEffects_DepthFactorAlpha`, the glare's, depth of field's and
   luminance passes; `CTextureUtil`'s draw helpers (`DrawRectGPU_*`),
   `CTinyEffect` (passes, shaders, the 4096-byte constant buffer),
   `TEXSHADERSET`. The case reaches 642 functions (316 KB); 402 (~190 KB)
   are not cited in `src/yebis` (part of them STL and `PPFX::String`, not
   to port). Measure: the oracle's frame log, `yebis_probe` extended past
   Initialize (structure first, with the blobs masked, then the bytes).
2. **The branches the case does not take** (refused today): falloffs,
   light shaft, motion blur, heat shimmer and its particles, the
   vignetting modes, optical vignetting, a tonemap destination, aperture
   shape 5, the Airy disc, the float-format depth factor range — each
   when a ppfilters preset or an option reaches it.
3. **A device behind the `d3d.h` seam** — kgl / SDL_GPU: render targets
   (R16G16B16A16, R11G11B10), MSAA and resolve, depth textures as
   shader resources, the dynamic vertex ring (WRITE_DISCARD), the 1×1
   staging read-backs of the auto exposure (their latency in frames is to
   be measured on the original). The embedded DXBC already translate and
   compile.
4. **Kunos's side** (ksCameraYebis.md): `readPPSetOptions` (ppfilters ini
   → `pp`; the case types the values in by hand), `initRenderTargets`,
   `initPostProcessing`, `updateYebisParameters` (the camera fields),
   `renderApplyEffect` with the depth-resolve shader, the FXAA pass,
   `KGLPostProcessing`, `YebisPP`, `KGLYebisParticle*`.
5. **The open questions below.**

When the scene renderer matches the original without post-processing,
YEBIS resumes with item 1; the picture with it on is then measured with
`ENABLED=1` (the lighting changes too: `HDR_OFF_MULT` is 1 there).

## Not established

* Which parameter is the uninitialised word at 0x974, and whether any
  shader reads it.
* The real device's capability answers in the bottle.
* The Kunos side's exact values (ksCameraYebis.md); the case above types
  them in.
* The port beyond Initialize (line 2475): the frame — the parameter
  setters, `BeginPostEffectScene`, `EndPostEffectScene` and the passes
  (CTinyEffect, TEXSHADERSET, the constant buffers); inside Initialize, the
  luminance history values; in `UpdateParameters`, the refused branches
  (falloffs, light shaft, motion blur, heat shimmer, vignetting modes,
  optical vignetting, a tonemap destination); the depth of field's object
  outside the optical fields is not compared with the original's yet; `CRenderGlare`'s and `CDepthOfField`'s passes (and
  `UpdateApertureFilterLevelParams`); the composite scatter (shape 5); `CTextureUtil::CreateSystemObjects` (the
  16×16 render texture's param is the measured one). Inside the ported
  part, the paths the case does not take are refused, not guessed
  (`PostEffect::notPorted`): `GetRenderableTileSize`,
  `CheckDeviceMultisampleMode`, `ShareRenderTexture`, GLAREMODULATOR,
  aperture shape 5, a custom aperture level table. Not read: `SetFromDepthStencilView`, the buffer / 1D / 3D
  branches of the surface's resource description in our seam,
  `DetachFramebuffer`'s target call (+0x68).
* What Kunos's real viewport is when it initialises YEBIS (the oracle
  case assumes the full screen).
