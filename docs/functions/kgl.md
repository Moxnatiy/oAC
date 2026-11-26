# `kgl` — acs.exe's own Direct3D 11 layer

Addresses: acs.exe 1.16.4 (docs/research/00-install.md). The library is nine
translation units (`kgl\dx11\kgl.cpp`, `KGLShader.cpp`, `KGLTexture.cpp`,
`KGLCBuffer.cpp`, `KGLVertexBuffer.cpp`, `KGLIndexBuffer.cpp`,
`KGLRenderTarget.cpp`, `KGLCubeMap.cpp`, `kglWindow.cpp`), about 170 own
functions (27 KB) — a C API (`kglXxx`, opaque `void*` handles) over D3D11,
D3DX11, DXGI and DirectWrite. KunosSim's renderer (`Shader`, `GLRenderer`,
`GraphicsManager`, the YEBIS camera) calls only this API, which makes it the
seam for the port: `src/kgl` implements it over SDL_GPU (Metal), and the
original's compiled shaders run through our translator.

Decompilation: `ghidra_projects/decomp/kgl_all.c` (all 214 functions),
`kgl_states.asm`, `kgl_load.asm`.

## The shaders

**What `.fxo` is** (measured 2026-11-21, `tools/dxbc_msl`): a bare DXBC
container — all 144 files of `system/shaders/win` (72 effects, `_vs.fxo` +
`_ps.fxo`) are Shader Model **4.1** vertex/pixel programs (`SHDR`), with
`RDEF`, `ISGN`, `OSGN`, `STAT`. acs.exe itself embeds **2649** more DXBC
containers, all Shader Model **4.0** (2612 pixel, 37 vertex): YEBIS's
permutations. Across all 2793 the programs use 62 opcodes (no geometry,
hull, domain or compute stages, no indexable temps); up to 5 constant
buffers (slots ≤ 13), 16 textures (slots ≤ 21) and 16 samplers per shader.

**`kglCreateShader(name)`** (0x140019c50): `new KGLShader` (0x90 bytes),
`fileName` = name, `device`, then `loadShaderBinary(name)`.

**`KGLShader::loadShaderBinary(name)`** (0x14001f0c0): `<name>_meta.ini`
(`ERROR: Cannot find shader meta %S` when missing); `[METADATA] ALPHATEST`
→ `isAlphaTested` (+0x18) = ≠ 0; `PARTICLE` ≠ 0 → `ilType` (+0x1c) = 2,
else `SKINNED` ≠ 0 → 1, else 0. **The key `2D` (in `GL2D_meta.ini`) is
not read by kgl.** Then `readBlob(<name>_vs.fxo)` (0x14001ef50: the whole
file through an ifstream into a `D3DCreateBlob`) → `createVertexShader`;
`readBlob(<name>_ps.fxo)` → `createPixelShader`.

**`createVertexShader(blob)`** (0x14001f490): `reflectVars(blob)`,
`ID3D11Device::CreateVertexShader` (`ERROR: CreateVertexShader failed
(%S)`), then `inputLayout = getInputLayout(device, bytecode, size,
ilType)`. **`createPixelShader`** (0x14001f550): `reflectVars`,
`CreatePixelShader` (`ERROR: CreatePixelShader failed (%s)`).

**`reflectVars(blob)`** (0x14001f5f0): `D3DReflect`; per constant buffer
`addCBuffer(name, size, slot)` (0x14001fc50: a `KGLShaderCBuffer` {name,
size, slot} when the name is new); per variable not yet known by name
(`getVarByName` 0x14001fb90) a `KGLShaderVar` {name, cBufferName,
cBufferSlot, size, offset}; per bound resource of type 2 (texture) whose
**bind point is not 6..19** (`bindPoint − 6 > 13` unsigned: slots 0..5 and
20+) a `KGLShaderTexture` {name, slot = bind point} — slots 6..19 are left
out of the list (who binds them is not read). The vertex and the pixel
program both add to the same lists.

**`getInputLayout(device, bytecode, size, type)`** (0x14001eb00): a
`std::map<int, ID3D11InputLayout*>` (`inputLayouts`), one layout per type,
created with the first shader's bytecode that asks for it. The elements
(slot 0, per-vertex):

| type | elements (format, byte offset) | stride |
|---|---|---|
| 0 static (`MeshVertex`) | POSITION R32G32B32_FLOAT 0; NORMAL R32G32B32_FLOAT 12; TEXCOORD0 R32G32_FLOAT 24; TANGENT R32G32B32_FLOAT 32 | 44 |
| 1 skinned | type 0's four, then TEXCOORD1 R32G32B32A32_FLOAT 44; TEXCOORD2 R32G32B32A32_FLOAT 60 | 76 |
| 2 particle | POSITION R32G32B32_FLOAT 0; COLOR R32G32B32A32_FLOAT 12; TEXCOORD0 R32G32_FLOAT 28 | 36 |
| 3 | POSITION R32G32_FLOAT 0; COLOR R32G32B32A32_FLOAT 8; TEXCOORD0 … (the decompiler folds it into type 2; no caller asks for 3) | — |

The vertex shaders' input signatures agree: 65 static effects read
POSITION, NORMAL, TEXCOORD0, TANGENT; 3 skinned ones the six; the particle
one POSITION, COLOR, TEXCOORD0; `GL2D` POSITION.xy, COLOR, TEXCOORD0 (its
`ilType` is 0 — who draws with it is not read).

**`kglSetShader(s)`** (0x140019dc0): `IASetInputLayout(s.inputLayout)`
when it differs from `currentLayout`; `VSSetShader(s.vs)`,
`PSSetShader(s.ps)`. `kglShaderGetParam(s, 0)` (0x140019e60) =
`isAlphaTested`, `(s, 1)` = `ilType`, else −1. The `GetVarsCount`,
`GetVarDescAtIndex`, `GetCBuffersCount`, `GetCBufferDescAtIndex`,
`GetTexturesCount`, `GetTextureDescAtIndex` getters read those lists.
`Shader::Shader` (KunosSim, 0x140219de0) is the caller of
`kglCreateShader` and `kglShaderGetParam`.

## Constant buffers

`kglCreateCBuffer(size)` (0x140019870, `KGLCBuffer::KGLCBuffer`
0x140023cb0): a `D3D11_BUFFER_DESC {size, usage DEFAULT (0), bind
CONSTANT_BUFFER (4)}` (`ERROR: CBuffer CreateBuffer failed size=%d`).
**`kglCBufferMap(cb, data, size)`** (0x140019bb0):
`UpdateSubresource(cb.buffer, 0, null, data, 0, 0)` — the whole buffer.
**`kglCBufferBind(cb, slot)`** (0x140019bf0): the same buffer to
`VSSetConstantBuffers(slot)` and `PSSetConstantBuffers(slot)`.

## Textures and samplers

`kglCreateTextureFromFile(path)` (0x1400190e0) → `KGLTexture(path)`
(0x140023820): `D3DX11GetImageInfoFromFileW` (fileFormat: 0 BMP, 1 JPG, 3
PNG, 4 DDS), `D3DX11CreateShaderResourceViewFromFileW` with the default
load info (`ERROR: D3DX11CreateShaderResourceViewFromFileA failed %S`),
`initSize` (0x140023c10: width, height, format from the texture's desc).
`kglCreateTextureFromBuffer(data, size)` (0x140019210 → 0x140023970): the
same from memory: `D3DX11GetImageInfoFromMemory`, then
`D3DX11CreateShaderResourceViewFromMemory` with the load info (read from
the instructions at 0x140023970, 2026-11-22): Width, Height, Depth,
FirstMipLevel, MipLevels −1 (D3DX11_DEFAULT: the full chain), Usage 1
(IMMUTABLE), BindFlags 8, CpuAccessFlags 0, MiscFlags 0, Format = the
image info's, Filter −1 (default), MipFilter 4 (D3DX11_FILTER_TRIANGLE),
pSrcInfo null; see "Textures as D3DX makes them" below. `kglCreateTextureFromBufferWithFormat(
data, fmt, w, h)` (0x1400191a0 → 0x140023aa0): fmt 1 → R8G8B8A8_UNORM, 2
→ R32G32B32A32_FLOAT; a 1-mip immutable texture, pitch w · 4 (`FAILED
CREATING  TEXTURE`).

`kglSetTexture(slot, t)` (0x140019380): `PSSetShaderResources(slot, t's
view)`, or null. `kglSetTextureRT(slot, rt)` (0x140018ec0): the render
target's shader view. **Only the pixel stage gets textures and samplers.**

**A null view** (nothing set at a slot, or `kglSetTexture(slot, null)`):
D3D11 returns 0 for every read of it — `Sample`, `SampleLevel`,
`SampleCmp` alike. Metal has no null view, so the port binds stand-ins:
a black 2D texture, a black cube, and for a slot read with a comparison
sampler a depth-0 texture **with a comparison sampler that never passes**
(not the slot's own): under the shaders' LESS test a depth-0 texel passes
for a negative reference, which a shadow lookup with zero shadow matrices
and a positive bias is (`ksMultilayer_ps`: `v4.z − max(1 − |n·l|, 0.1) ·
cb3[12].x`). Found on the static cube map (acs.md, "The cube map"): drawn
before any frame bound the shadow maps, its ground is in full shadow in
the original.

### Textures as D3DX makes them (measured 2026-11-22)

`tools/d3dx_probe` (`d3dx_probe.exe <kn5> <log>`, in the bottle, where
`d3dx11_43.dll` is Microsoft's own, native) loads every active texture of
a kn5 exactly as `KGLTexture(data, size)` does and logs the image info,
the texture's format and mip count, and per level a hash of the rows;
`tex_cmp <kn5> <log>` runs kgl's decoder (`kgl/image.h`) on the same bytes
and compares. Logs: `captures/d3dx/` (eight kn5 files covering every DDS
pixel format a scan of the install's headers found).

* **Every uncompressed format becomes R8G8B8A8_UNORM**: RGB by the masks
  (A8R8G8B8, A8B8G8R8, R8G8B8 24-bit, X1R5G5B5, A1R5G5B5, A4R4G4B4,
  R5G6B5), luminance into R, G and B (L8, A8L8), an 8-bit palette
  (Cockpit_Belt_NM.dds in mercedes_sls) through its 256 entries with alpha
  255; alpha by its mask with DDPF_ALPHAPIXELS, else 255. A channel
  narrower than 8 bits goes **through a float**: v / max · 255 + 0.5
  truncated — not bit replication (v = 3 of 5 bits: 25, not 24). DXT1/3/5
  stay BC1/2/3; A32B32G32R32F (fourCC 116) is R32G32B32A32_FLOAT.
* **The texture always has the full mip chain** (MipLevels −1): the
  file's own levels are kept byte for byte, the missing ones generated by
  D3DX (the triangle filter; BC formats decoded, filtered and encoded
  again). Most textures of the eight files have fewer levels than the
  chain (lotus_elise_sc: 3 of 67 complete).
* With `kgl/image.cpp` converting as above, **every texture's format and
  every stored level are identical** to the original's (lotus 67/67,
  pitcrewtyre 17/17, imola 110/110, mercedes_sls 71/71, vallelunga/2
  19/19, silverstone1967 121/121, barcelona 190/190). Not done: the
  generated levels (D3DX's filter and BC encoder), PNG through WIC (402 in
  the install, not compared yet), A8-only DDS (none in the install).
* The generated levels are **not** a 2×2 average of the last stored level
  (three roundings tried: only uniform textures agree). They are read from
  d3dx11_43.dll itself (Ghidra project `ghidra_projects/d3dx11`, its
  public symbols from Microsoft's symbol server — 00-prior-art.md):
  `CBlt::Blt` (0x180017d88) tries `BltSame`, `BltCopy`, `BltNone`,
  `BltPoint`, `BltBox2D` (filter 5 only), `BltBox3D`, `BltLinear2D`,
  `BltLinear3D`, `BltTriangle2D` in turn; filter 4 (TRIANGLE) lands in
  **`BltTriangle2D`** (0x180019dd8): per axis the taps of 0x180019a84
  (source size, destination size, wrap = no MIRROR bit (filter bit
  16/17) — wrap here): for each source pixel a list of (destination,
  weight), weights below 1e-5 (0x3727c5ac) dropped; each source row
  decoded to floats (the codec), then for every source pixel, every y tap
  and every x tap `acc = (wx · wy) · src + acc`; a destination row whose
  last source row is in is clamped to [0, 1] (UNORM: type 0x2020202;
  SNORM 0x2030303 to [−1, 1]) and encoded. `CCodec_R8G8B8A8_UNORM`:
  Decode (0x180027430) byte · 0.00392156886 (0x3b808081); Encode
  (0x18001f990) clamps to [0, 255] after · 255 (0x437f0000), rounds with
  CVTSS2SI under `_controlfp(0, 0x300)` (to nearest, ties to even), with
  an ordered dither table and error diffusion only for the DITHER
  (0x80000) and DITHER_DIFFUSION (0x100000) filter bits — not set here.
  Each missing level comes from the one before.
* **Ported** (`kgl/d3dx_mips.h`, used by `image.cpp` for R8G8B8A8): every
  generated level of all 123 R8G8B8A8 textures with missing levels in the
  eight files is **identical** to the original's (`tex_cmp`). Not yet:
  the BC formats (D3DX's BC decode and `CCodecDXT::Encode` 0x180029094),
  R32G32B32A32_FLOAT, cube maps; the float grouping of the tap builder is
  the decompiler's (identical results so far).
* The BC path (being read): `CCodecDXT` (ctor 0x180028cd0 picks the
  block functions by format: +0x90 decode, +0x98 encode; `Encode`
  0x180029094, `Decode` 0x1800295b0 work on 4-row strips).
  `D3DX11DecodeDXT1` (0x18002e4d0): c0, c1 from the 5:6:5 words, each
  channel `(float)v · 1/31 (0x3d042108)` or `· 1/63 (0x3c820821)`, alpha
  1; c0 > c1 (as words): entries 2 and 3 = (c1 − c0) · 1/3 (0x3eaaaaab) +
  c0 and · 2/3 (0x3f2aaaab) + c0 (alpha t · 0 + 1); else entry 2 =
  (c1 − c0) · 0.5 + c0 and entry 3 = 0 (transparent black); entry 1 is c1
  (the disassembly: the decompilation shows the difference there).
  `D3DX11DecodeDXT3` (0x18002e72c): DXT1 on the colour half, alpha 4 bits
  · 1/15 (0x3d888889). `D3DX11DecodeDXT5` (0x18002e7b8): a0, a1 = byte ·
  0x3b808081; a1 < a0: a_i = ((7 − i) · a0 + i · a1) · 1/7 (0x3e124925),
  i = 1..6; else ((5 − i) · a0 + i · a1) · 0.2 (0x3e4ccccd), i = 1..4,
  a6 = 0, a7 = 1; 3-bit indices from bytes 2..4 and 5..7.
  `D3DX11EncodeDXT1/3/5` (0x18002e960, 0x18002ead8, 0x18002ec44) over the
  colour core `FUN_18002dabc` with `OptimizeRGB` (0x1800301d8) /
  `OptimizeRGBA` (0x1800309b0); the DXT5 alpha endpoints from
  `FUN_18002fb74` (steps 6 or 8: min/max (excluding 0 and 1 for 6), up to
  8 Newton passes while the gradient² ≥ 1/64 (0x3c800000) and the span ≥
  1/256 (0x3b800000), the weights at 0x180009ad0/0x180009ae8 (6) or
  0x180009b00/0x180009b20 (8)).
* The encoders, as read (2026-11-22; `ghidra_projects/decomp/d3dx_bc.c`,
  `d3dx_bc_int.c`). The last argument of each is the dither flag — off for
  generated mips (no DITHER bit in MipFilter 4); the dither paths (error
  spread 7/16 0x3ee00000, 3/16 0x3e400000, 5/16 0x3ea00000, 1/16
  0x3d800000) are not needed by acs.exe's loading.
  * `EncodeDXT1(block, 16 HDRColorA, dither)`: the colour core
    `FUN_18002dabc(block, colours, allow3Colour = 1, dither)`.
  * `EncodeDXT3`: alpha 4 bits = (uint)(a · 15 (0x41700000) + 0.5),
    packed low nibble first; then the core with allow3Colour = 0.
  * `EncodeDXT5`: each alpha first quantised to (int)(a · 255 + 0.5) ·
    0x3b808081, its min and max; the core (allow3Colour 0); then: min == 1
    → bytes ff ff, indices 0; else 6 steps when min == 0 or max == 1, 8
    otherwise; `FUN_18002fb74` (above) gives the endpoints, each to
    (int)(e · 255 + 0.5); 8 steps: equal → bytes a, a and indices 0; else
    byte 0 = max-end, byte 1 = min-end, the palette ((7 − i)·a0 + i·a1)·
    1/7, indices through {0, 2, 3, 4, 5, 6, 7, 1} (0x180009ab0); 6 steps:
    byte 0 = min-end, byte 1 = max-end, ((5 − i)·a0 + i·a1)·0.2, a6 0, a7
    1, map {0, 2, 3, 4, 5, 1} (0x180009a98); index of each alpha: s = (a −
    p0) · (steps − 1)/(p1 − p0) (0 when p0 == p1); s > 0: s < steps − 1 →
    map[(int)(s + 0.5)], else 1 (6 steps: 7 when a ≥ (p1 + 1) · 0.5); s ≤
    0: 0 (6 steps: 6 when a ≤ p0 · 0.5); three bytes per 8 indices.
  * The colour core `FUN_18002dabc(block, colours, allow3, dither)`: with
    allow3, alpha < 0.5 counts as transparent; all 16 → block {0, ffff,
    ffff, ffff}; any → 3 colours, else 4. Each colour quantised to 5:6:5
    ((int)(c · 31 (0x41f80000) + 0.5) · 1/31, (int)(g · 63 (0x427c0000) +
    0.5) · 1/63) and scaled by the perceptual weights at 0x180040ed0..d8
    (.data: values to read from memory); endpoints by `FUN_18002d368(&a,
    &b, colours, steps)` (D3DX's OptimizeRGB for BC1 — to read), unscaled
    by 0x180040ee0..e8, packed by `FUN_18002d248` (5:6:5 — to read);
    4 colours with equal words → {w, w, 0, 0}; the words ordered so that
    3-colour blocks have c0 ≤ c1 and 4-colour c0 > c1; the palette
    rebuilt from the words (as the decoder, in the weighted space), and
    each pixel's index from its projection onto c1 − c0 times (steps −
    1)/|c1 − c0|² (map 0x180009a78 for 3, 0x180009a88 for 4); 3 colours:
    transparent pixels index 3.
* **The BC port** (`kgl/src/d3dx_bc.cpp`, used by `image.cpp`; read
  2026-11-22/23). The disassembly corrected the decompiler's grouping in
  three places, each a factor formed once: `FUN_18002d368`'s spread terms
  `(c − mid) · (inv · d)` and its iteration's `(c − min) · (e · l)`, the
  core's projection `(c − c0) · (d · step)`; and the palette rebuilt from
  the words is `(v · k) · weight` for every channel (the decompiler showed
  r as `weight · v · k`). Edge blocks: the columns and rows past the level
  copied from {0, 0, 0, 1} (CCodecDXT::Encode).
* **Measured**: `d3dx_probe.exe bc` runs the DLL's own D3DX11EncodeDXT1/3/5
  (at their addresses, dither 0) — 24 000 synthetic blocks, 0 differ;
  `tex_cmp --kn5-blocks <kn5> <texture> <level> emit | wine d3dx_probe.exe
  bc - - | tex_cmp … cmp` runs it on the blocks of a real level through a
  pipe (nothing on disk): INTERNAL_glass_REFLECTION.dds level 1, 16 384
  blocks, 0 differ. `d3dx_probe.exe synth <kind> <size> <seed> <log>` /
  `tex_cmp --synth …` load a synthetic DDS (synth_dds.h; seed ≥ 1000:
  structured) in both. The eight files: every level identical in 66/67,
  16/17, 88/110, 64/71, 17/19, 88/121, 162/190 textures — **every
  remaining difference is a level 2 pixels wide or high** (2×2, 2×1, 2×N,
  N×2; then the 1×1 after it): the filtered values differ by ulps there
  (e.g. synthetic DXT1 64², seed 7, level 5: a green of 27.51/63 rounds the
  other way). The taps (FUN_180019a84, checked in the disassembly), the
  accumulation, the decoder and the encoder agree; four hypotheses
  (filtering from two levels up, from the unencoded floats, block-aligned
  sizes, the edge pattern) were tried and refuted — the source is still to
  be found in the binary. Narrowed since: it happens **only for BC
  formats** (R8G8B8A8 levels of the same sizes agree) and **with both
  filters** (TRIANGLE and LINEAR), and the encoder with the dither
  argument 1 does not explain it either — so it lies in CCodecDXT's
  handling of a partial block or in the image box CImageSlice hands the
  BLT (the codec copies it from D3DX11_BLT +0x14 to +0xa0..+0xb4 and
  compares it with the rect +0x30..+0x44 to choose between decoding the
  existing block and filling the edge) — `CImageSlice::Allocate` and
  ResampleTexture's BLT set-up are the next to read.
* **Mip filters by loader** (2026-11-23): `kglCreateTextureFromBuffer`
  (KGLTexture's load info: MipFilter 4) builds the chain with TRIANGLE;
  `kglCreateTextureFromFile` passes no load info, and
  `CAsyncTextureProcessor::Initialize` (0x1800176bc) leaves every field −1,
  which `Process` (0x180017760) turns into Filter 3 and MipFilter 3 —
  **LINEAR**, `CBlt::BltLinear2D` (0x180019010): the taps of 0x180018f10
  (t = ((float)u + 0.5) · (src/dst) + 0.5, i = (int)t, i − 1 weighted
  ((float)i + 1) − t, i weighted 1 − that, wrapped), (wx0·a + wx1·b)·wy0 +
  (wx0·c + wx1·d)·wy1, not clamped — checked in the disassembly. Ported
  (`linearFilterRGBA`, `completeMipChain(img, filter)` called by kgl's
  loaders; `image.cpp` now returns the file's levels only). Measured with
  `d3dx_probe.exe <kn5> <log> defaults` / `tex_cmp <kn5> <log> defaults`:
  lotus 64/67, driver_ocolus 19/20, imola 89/110 fully identical — the
  rest the same BC 2-pixel levels. R32G32B32A32_FLOAT (no clamp, the codec
  copies): Old_Hangar4.dds 6000×3000, all 13 levels identical. PNG through
  WIC: driver_ocolus's PNGs identical, level 0 and every generated level.
  Still open: cube maps.

`kglCreateSampler(filter, address, maxAnisotropy, mipLodBias)`
(0x140018be0): filter 0 → ANISOTROPIC (0x55) with that max anisotropy; 1 →
MIN_MAG_MIP_LINEAR (0x15); 2 → MIN_MAG_MIP_POINT (0); 3 →
COMPARISON_MIN_MAG_LINEAR_MIP_POINT (0x94) with comparison LESS (2);
address 1 → CLAMP (3) for U, V, W, else WRAP (1); `MipLODBias` = the
fourth argument; MinLOD 0, MaxLOD FLT_MAX (0x7f7fffff). `kglSetSamplerPS(
s, slot)` (0x140018cf0): `PSSetSamplers(slot)`.

## Buffers and drawing

`kglCreateVertexBuffer(size, stride, data)` (0x140019fc0) and
`kglCreateDynamicVertexBuffer` (0x14001a020) → `KGLVertexBuffer`
(0x140023d40): usage IMMUTABLE (1) or DYNAMIC (2) with CPU write
(0x10000), bind VERTEX_BUFFER (1) (`FAILED TO CREATE VERTEX BUFFER
size:%d stride:%d dynamic:%d`). `kglVertexBufferMap(vb, data, size)`
(0x14001a090) / `KGLVertexBuffer::map`: `Map(WRITE_DISCARD)`, memcpy,
`Unmap`; `mapNoOverWrite(data, offset, size)` (0x140023ec0):
`Map(WRITE_NO_OVERWRITE)`, the bytes copied at that offset.
`kglSetVertexBuffer(vb)` (0x14001a0d0): slot 0, the buffer's stride,
offset 0. `kglCreateIndexBuffer(count, indices)` (0x14001a120 →
0x140023f60): immutable, `count` bytes (the caller passes bytes),
`kglSetIndexBuffer` (0x14001a170): **R16_UINT** (0x39), offset 0.
`kglDraw(count, start)` (0x14001a1b0), `kglDrawIndexed(count, start,
baseVertex)` (0x14001a190). `kglSetPrimitiveType(t)` (0x140019340): 0
TRIANGLELIST, 1 LINELIST, 2 LINESTRIP, 3 TRIANGLESTRIP.
`kglSetViewport(x, y, w, h)` (0x140018ee0): depth 0..1.

## The fixed states

Created once (`initDX11` 0x14001a590, `initBlendStates` 0x14001aeb0,
`initCullStates` 0x14001b0a0) and picked by index:

| `kglSetBlendState(i)` (0x140018ff0) | blend | colour | alpha | write | alpha to coverage |
|---|---|---|---|---|---|
| 0 | off | SRC_ALPHA, INV_SRC_ALPHA, ADD | ONE, ONE, ADD | RGBA | no |
| 1 | on | SRC_ALPHA, INV_SRC_ALPHA, ADD | ONE, ONE, MAX | RGBA | no |
| 2 | off | SRC_ALPHA, INV_SRC_ALPHA, ADD | ONE, ONE, MAX | RGBA | **yes** |
| 3 | on | SRC_ALPHA, INV_SRC_ALPHA, ADD | ONE, ONE, MAX | none | no |

(Blend factor 0, sample mask 0xffffffff; `blendStates` at 0x141560bf0.)

| `kglSetDepthState(i)` (0x140019020) | depth test | write | function |
|---|---|---|---|
| 0 | on | on | LESS |
| 1 | on | off | LESS_EQUAL (`depthStencilStateZWriteOFF`) |
| 2 | off | off | ALWAYS |
| 3 | on | on | LESS_EQUAL |

(Stencil off; `depthStates` at 0x141560c10.)

| `kglSetCullState(i)` (0x140019050) | fill | cull | depth bias | multisample |
|---|---|---|---|---|
| 0 | solid | FRONT | — | `videoSettings.aaSamples ≠ 1` |
| 1 | solid | BACK | — | off |
| 2 | solid | none | — | off |
| 3 | solid | none | −100, clamp 0.1 (0x3dcccccd), slope 0 | off |
| 4 | wireframe | none | — | off |
| 5 | solid | FRONT | — | off |

(Front faces clockwise (FrontCounterClockwise 0), depth clip on, scissor
off, antialiased lines off; `cullStates` at 0x141560bc0; state 0 is
applied at creation.)

**`kglSetDefaultState`** (0x140018920): triangle list; no vertex buffer,
no geometry/hull/domain shaders, no pixel or vertex shader; blend 0, cull
**2**, depth 0; `currentLayout` = null.

`kglClearColor(rgba)` (0x140018f80): the active render target view, when
there is one. `kglClearDepth(d)` (0x140018fb0): depth only, stencil 0.
`kglSwapBuffers` (0x140019080): `Present(videoSettings.vSync ≠ 0)`; a
failure prints `swapChain->Present failed` and calls `ResizeBuffers(0, 0)`.

**The screen.** `initDX11`: `createDeviceAndSwapChain` (0x14001a790),
`createDepthBuffer` (0x14001acc0: an R32_TYPELESS texture of the video
size, `aaSamples` samples (1 with HDR post-processing), bind 0x48 (depth +
shader resource), viewed as D32_FLOAT (0x28), dimension TEXTURE2D or
TEXTURE2DMS); the back buffer's view as `screenRenderTarget`; the four
depth states; fullscreen when asked (`***** GOING FULLSCREEN ***`).

## Alpha to coverage at one sample (measured 2026-11-23)

Blend state 2 (`eAlphaToCoverage`: every kn5 material with `alphaTested`
— `ksPerPixelAT`, `ksTree`, `ksGrass`) is drawn with
`enable_alpha_to_coverage` on our one-sample screen. The original in the
bottle runs in safe mode (log.txt: `trying safe mode`), so it too draws
them with one sample. `kgl_probe`'s fourth frame: on the one-sample
screen, alpha 1 covers 2048 of 2048 pixels, alpha 0.25 none — Metal
thresholds the single sample. Which alpha exactly covers it in D3D11 (and
in the bottle's translation) is not measured; the install's alpha-tested
textures are mostly 0 / 255 (the pit indicator's: 171 266 texels at 0,
88 911 at 255 of 262 144).

## Not read yet

`createDeviceAndSwapChain`, `kglInit`, `kglOpenWindow`, `kglResizeBuffers`,
the render targets (`kglCreateRenderTarget`, `…Depth`, `kglSetRenderTarget(s)`,
`kglResolveRenderTarget`, `kglCreateTextureFromRT`,
`kglRenderTargetSaveToFile`), the timestamp queries, the
fonts (`kglCreateFont`, `kglBlitStringWide`, `CCollectionLoader` — read in
acs.md), `kglSaveScreenCapture`, `kglGetVideoModesList`.

## The port (`src/kgl`)

* `kgl/dxbc.h` reads a container whole: `RDEF` (constant buffers,
  variables, bindings), `ISGN`/`OSGN`, and the program decoded to
  instructions and operands — every one of the 2793 shaders reads exactly
  to its length.
* `kgl/msl.h` translates a program to Metal Shading Language. Registers are
  `float4`s holding 32-bit patterns; integer instructions read and write
  them through `as_type` (bit-exact); comparisons give all-ones masks.
  SDL_GPU's limits are met by remapping: the constant buffers become one
  uniform block (slot 0), the (texture, sampler) pairs a program samples
  with become SDL_GPU's paired sampler slots; a texture sampled with a
  comparison is a `depth2d`. Stage linkage is by register (`user(locN)`),
  as D3D11 links a pair compiled together. **All 2793 translate and
  compile with Metal** (`dxbc_msl <install> --compile`, ~8 minutes; Metal
  compiles each in ~0.17 s, so the port compiles lazily). Compiling is not
  correctness: each effect is checked by rendering against the original.
* `kgl/kgl.h` is the API under the original's names: shaders (the meta,
  both programs, the reflection lists, `kglShaderGetParam`), constant
  buffers (CPU copies assembled into each program's uniform block per draw,
  bound to both stages as `kglCBufferBind` does), textures (DDS and PNG
  through `kgl/image.h`; PNG's chain made by SDL_GPU — D3DX11's filter is
  not measured; JPG and BMP not decoded yet), the four samplers, vertex and
  index buffers (a WRITE_DISCARD map is an upload that cycles the buffer;
  16-bit indices), the fixed blend/depth/cull tables above, viewport,
  clears, draws; a pipeline cache keyed by shader, states, primitive and
  formats. A program input missing from its input layout skips the draw
  with a message (what D3D11 does then is not measured).
* **Checked end to end** (`tools/kgl_probe <install>`, 2026-11-21): the
  original's `GL` and `GLTextured` programs (cbuffers `cbCamera` slot 0,
  224 bytes; `cbPerObject` slot 1, 64 bytes; `GL` reads the colour from
  NORMAL.xyz and TANGENT.x) draw a quad each into a 64×64 target through
  kgl — the vertex colour, a 2×2 texture through the point sampler, blend
  state 1 over the first — and **all 16 384 channels read back as
  expected** (± 1/255). `tests/test_kgl_dxbc.cpp` checks the reader and the
  translator on a program made token by token.
* Render targets are in `kgl.cpp` (create, depth, destroy, the screen's
  two, set, clear, resolve as an empty pass with a resolve texture, a
  target as a texture; a multisampled one read as a texture is refused —
  SDL_GPU cannot). **Checked by `kgl_probe`** (2026-11-22): a 4×
  multisampled target resolved and drawn as a texture, and a colour target
  with a depth target of its own under depth state 0 (a quad behind
  hidden, one in front shown) — 0 of 16 384 channels off by more than
  1/255 in each. Not checked: a depth target read by a shader through a
  comparison sampler (the shadow maps — with the scene's shaders), mip
  generation (`GENERATE_MIPS`), format 4 as R32_TYPELESS (ours makes
  R32_FLOAT). Not ported: cube maps, the timestamp queries,
  `kglSaveScreenCapture`, the fonts (Screen2D's SDL_ttf stays), the window
  functions (SDL's).

### Render targets as acs.exe makes them (read 2026-11-22, `ghidra_projects/decomp/kgl_rt.c`, `kgl_rt2.c`, `kgl_depth.c`)

`KGLRenderTarget` (acs.pdb, 0x30): `rtTexture` 0x0, `renderTargetView`
0x8, `shaderResourceView` 0x10, `renderTargetViewDepth` 0x18, `format`
0x20, `width` 0x24, `height` 0x28, `samples` 0x2c.

* `KGLRenderTarget::KGLRenderTarget(device, format, w, h, depth, samples,
  mips)` (0x1400232d0). Colour: Texture2D {w, h, MipLevels = mips,
  ArraySize 1, format, SampleDesc {samples, 0}, DEFAULT, BindFlags 0x28
  (RENDER_TARGET | SHADER_RESOURCE), MiscFlags GENERATE_MIPS when mips ≠
  1}, a render target view and a shader resource view with no
  description. Depth: Texture2D {w, h, 1, 1, R32_TYPELESS (0x27),
  {samples, 0}, BindFlags 0x48 (DEPTH_STENCIL | SHADER_RESOURCE)}, a
  depth-stencil view D32_FLOAT (0x28) TEXTURE2D (3) or TEXTURE2DMS (5),
  a shader view R32_FLOAT (0x29) TEXTURE2D (4) or TEXTURE2DMS (6), mip 0,
  1 level. `CheckMultisampleQualityLevels` (vtable +0xf0) is called, its
  answer not used. Errors print "ERROR: CreateTexture2D rtTexture(Depth)
  failed", "ERROR: CreateRenderTargetView failed", "ERROR:
  CreateDepthStencilView failed", "CreateShaderResourceView (depth)
  failed".
* `kglCreateRenderTarget(w, h, format, samples, mips)` (0x1400196e0):
  prints "Creating render target %d %d"; format 0 R8G8B8A8_UNORM, 1
  R16G16B16A16_FLOAT, 2 R32_FLOAT, 3 R16_FLOAT, 4 R32_TYPELESS.
  `kglCreateRenderTargetDepth(w, h, samples, mips)` (0x1400197a0) prints
  nothing. `kglDestroyRenderTarget` (0x140019810) releases the RTV, SRV,
  texture, DSV.
* KunosSim's `RenderTarget(graphics, format, w, h, colour, depth, mips)`
  (0x14021c030): eR32F → 2, eR32Typeless → 4, eR16F → 3, eR16G16B16A16 →
  1, eR8G8B8A8 → 0; the `_MS` formats take `videoSettings.aaSamples`; the
  depth target, when asked, multisampled with the `_MS` formats (not
  eR16F).
* The screen (`kglResizeBuffers` 0x1400193d0, `createDepthBuffer`
  0x14001acc0): the swapchain R8G8B8A8_UNORM (0x1c) with SampleDesc.Count
  = aaSamples (createDeviceAndSwapChain 0x14001a1d0; feature level 10_0
  turns MSAA off), its render target view as `screenRenderTarget`
  (samples −1, no texture or SRV); the depth R32_TYPELESS with aaSamples
  samples — 1 when kgl's `videoSettings.hdrPostProcessing` — DSV D32_FLOAT;
  both bound. In the bottle the safe mode writes aaSamples 1 (acs.md), so
  the original draws without MSAA there.
* `kglSetRenderTarget` (0x140018d20) keeps the depth view, null → no
  colour target; `kglSetRenderTargets(rt, depth)` (0x140018e40);
  `kglSetRenderTargetNative(view, depth)` (0x140018e10);
  `kglRenderTargetClear(rt, rgba, depth)` (0x140018d90: ClearRenderTargetView
  when it has a colour view, ClearDepthStencilView (DEPTH) when it has a
  depth view); `kglClearDepth(d)` (0x140018fb0) the active depth view;
  `kglResolveRenderTarget(src, dst, f)` (0x140019650):
  ResolveSubresource(pDst = the **second** argument's texture (RDX ←
  [R10], R10 = the second), 0, pSrc = the **first**'s (R9 ← [RCX]), 0,
  {0x1c, 10, ?, 0x36, 0x29}[f]) — format 2 leaves the stack slot unset
  (not established what it holds). Corrected 2026-11-26 (mirrors.asm's
  caller passes the MS target first): earlier notes had (dst, src).

### Cube maps (read 2026-11-23, `ghidra_projects/decomp/cubemap.c`)

`KGLCubeMap` (0x58): `size` 0x0, `mips` 0x4, `txDepth` 0x8,
`dsvDepthSingle` 0x10, `txCube` 0x18, `rtvCubeSingle[6]` 0x20, `srvCube`
0x50.

* `kglCreateCubeMap(size, format, mips)` 0x140018a30: `new KGLCubeMap(
  device, size, format, mips)` (ctor 0x140023530):
  * txDepth: size × size, MipLevels = mips, ArraySize 1, D16_UNORM (0x37),
    one sample, DEFAULT, DEPTH_STENCIL (0x40) — "ERROR: FAILED TO CREATE
    CUBE DEPTH %d"; its DSV: D16_UNORM, TEXTURE2D (3), mip 0 — "…CUBE DSV
    SINGLE";
  * txCube: format 1 → R16G16B16A16_FLOAT (10), anything else →
    R8G8B8A8_UNORM (0x1c); MipLevels = mips, ArraySize 6, one sample,
    DEFAULT, RENDER_TARGET | SHADER_RESOURCE (0x28), MiscFlags
    GENERATE_MIPS | TEXTURECUBE (5) — "…CUBE TEXTURE";
  * six RTVs: TEXTURE2DARRAY (5), mip 0, FirstArraySlice i, ArraySize 1 —
    "…CUBE RTV SINGLE";
  * the SRV: TEXTURECUBE (9), most detailed mip 0, MipLevels = mips —
    "…CUBE SRV".
* `kglDestroyCubeMap` 0x140018b00; the dtor 0x1400237a0 releases the five
  kinds of object.
* `kglCubeMapBeginFace(c, face)` 0x140018b30: `OMSetRenderTargets(1,
  &rtvCubeSingle[face], dsvDepthSingle)` (vtable +0x108); `RSSetViewports`
  {0, 0, size, size, 0, 1} (+0x160); `activeDepthStencilView` = the DSV.
  No clear (the camera clears).
* `kglCubeMapEndFace` 0x140017870: `C2 00 00` — RET 0, nothing.
* `kglCubeMapGenerateMips(c, level)` 0x140019310: `GenerateMips(srvCube)`
  (+0x1b0) when mips > 1 and level == 0xffffffff.
* `kglSetTextureCubeMap(c, slot)` 0x1400192c0: `PSSetShaderResources(slot,
  1, &srvCube)` (+0x40), a null view for a null cube.

Ported (`kgl/kgl.h`): the cube is one SDL_GPU cube texture; a face's RTV
is a `KGLRenderTarget` over it with `layer` = the slice (the colour
target's `layer_or_depth_plane`); GenerateMips is
`SDL_GenerateMipmapsForGPUTexture`.
