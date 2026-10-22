# `KunosSim`

Addresses: acs.exe 1.16.4 (docs/research/00-install.md). Decompilation and
disassembly: `ghidra_projects/decomp/kn5io.c`, `kn5io.asm` (not in git).

## `KN5IO` — the kn5 reader

Layout (`tools/pdb_type.py`, size 0xc0): base `IModelImporter`; `isBinary` 0x8;
`materialList` 0x10 (`MaterialList`: `materials` vector of `shared_ptr<Material>`,
`textures` vector of `Texture`); `skinOverridePath` 0x48; `loadSuccess` 0x60;
`graphics` 0x68; `loadingVersion` 0x70; `savingVersion` 0x74; `currentVersion` 0x78;
`root` 0x80; `loadingFilename` 0x88; `bonesToSolve` 0xa8; static `dlc_keys`
(`std::vector<unsigned int>`, 0x14155a310).

| method | address |
|---|---|
| `KN5IO::KN5IO(GraphicsManager*)` | 0x1402145a0 |
| `addDLCKey` (static) | 0x140214de0 |
| `addTextureFolder` | 0x140214e90 |
| `getSkinOverridenTexturePath` | 0x140214f90 |
| `load` | 0x1402151a0 |
| `loadBinaryV1` | 0x140215650 |
| `loadBinaryV2` | 0x140215aa0 |
| `loadMaterialsBinary` | 0x140216240 |
| `loadString` | 0x1402170f0 |
| `loadTexture` | 0x1402171a0 |

The writer (`save`, `saveBinary`, `saveMaterialsBinary`, `saveTexture`…) is in the
PDB's type but has no public symbol in acs.exe — not looked for.

All integers are little-endian; "int" is a 32-bit `int` read with `read(&x, 4)`.

### `load` (0x1402151a0)

1. Clears `materialList`, stores the file name, prints `LOADING MODEL %S`.
2. Makes a root `Node` named `"KN5: " + file name`.
3. Opens the file (`std::ifstream`, binary).
4. Reads **6 bytes of magic — not checked** (every file in the install has
   `sc6969`), then **int `loadingVersion`**, prints `VERSION=%d`. If
   `loadingVersion > currentVersion` it prints
   `ERROR: KN5IO trying to load version v%d on KN5 v%d system` and **goes on**.
5. **If `loadingVersion >= 6`**: reads an int **DLC key**. Non-zero and not in
   `KN5IO::dlc_keys` → the file is closed and `load` returns **null** (the model is
   not loaded). The key is only a gate: nothing is decrypted.
6. `loadMaterialsBinary`, then `loadBinaryV1` if `loadingVersion == 1`, else
   `loadBinaryV2`, on the root.
7. Closes the file; resolves `bonesToSolve` (skinned-mesh bones whose node was not
   found while reading, see below).
8. If the root has children: the **first child** is taken, removed from the root
   (`Node::removeChild`, vtable +0x20), the root is deleted, and the child is
   returned. Otherwise the empty root is returned.

### `loadString` (0x1402170f0)

int length, then `length` bytes, decoded with `ksDecodeUtf8` into a `wstring`.

### `loadMaterialsBinary` (0x140216240)

1. int texture count (`Loading %d textures`), then that many `loadTexture`.
2. int material count; for each:
   * string name; string shader name (`Material::setShader`);
   * byte `alphaBlend`, byte `alphaTested`: `blendMode = eAlphaBlend` if the first
     is non-zero, then `blendMode = eAlphaToCoverage` if the second is — the
     second wins;
   * **only if `loadingVersion > 4`**: int depth mode: 0 → `eDepthNormal`,
     1 → `eDepthNoWrite`, 2 → `eDepthOff`, anything else → `eDepthNormal`;
   * int property count; each: string name, float (4), vec2 (8), vec3 (12),
     vec4 (16) — 40 bytes after the name. The value is stored into the material
     variable of that name (`Material::getVar`) according to the shader
     variable's type (`eFloat` ← the float, `eFloat2` ← the vec2, `eFloat3` ←
     the vec3, `eFloat4` ← the vec4, `eMatrix`). A name the shader does not
     have is read and dropped. **`ksSpecularEXP` below 1.0 is set to 1.0**
     (float 1.0 at `__real@3f800000`);
   * int texture-mapping count; each: string slot name
     (`Material::getResourceIndex`), int (4 bytes, the slot), string texture
     name. Names with `::` are split (path handling — the full rule is
     not taken down yet: lines 1381–1600 of the decompilation).

### `loadTexture` (0x1402171a0)

int `active`. **If 0, nothing else is read** (Content Manager's reader reads
the name and size regardless). Else: string name, int size, then:

* a skin override for that file name (`getSkinOverridenTexturePath`) exists →
  the texture comes from the skin folder, the embedded bytes are skipped
  (`seekg(size, cur)`);
* the resource store already has a texture of that name → reuse it, skip the
  bytes;
* otherwise read the `size` bytes and create the texture from the buffer
  (`ResourceStore::getTextureFromBuffer`).

### `loadBinaryV2` (0x140215aa0) — one node, then its children

int node class, string name, int child count, byte `isActive` (→ `Node+0xd8`).
Then by class:

| class | object | reads |
|---|---|---|
| 0 | `Node` (0xe0) | nothing more |
| 1 | `Node` | 0x40 bytes: `Node::matrix` (+0x8, `mat44f`) |
| 2 | `Mesh` (0x168) | see below |
| 3 | `SkinnedMesh` (0x188) | see below |
| other | none | `ERROR newNode IS NULL` |

**Mesh (class 2)**, destination offsets from the disassembly:

| read | size | field |
|---|---|---|
| byte | 1 | `Renderable::castShadows` +0xe0 |
| byte | 1 | `isVisible` +0xe1 |
| byte | 1 | `isTransparent` +0xe2 |
| int n | 4 | vertex count |
| n × `MeshVertex` | n × 44 | `vertices` (pos vec3, normal vec3, texCoord vec2, tangent vec3) |
| int m | 4 | index count |
| m × u16 | m × 2 | `indices` |
| int | 4 | material id; `< 0` or `>= materials` → `ERROR: matid=%d`, `loadSuccess = false` |
| int | 4 | `layer` +0xf4 — **only if `loadingVersion > 2`** |
| float | 4 | `lodIN` +0xf8 — idem |
| float | 4 | `lodOUT` +0xfc — idem |
| vec3 | 12 | `boundingSphere` centre +0xe4 — **only if `loadingVersion > 3`** |
| float | 4 | `boundingSphere` radius +0xf0 — idem |
| byte | 1 | `Mesh::isRenderable` +0x148 — idem |

**SkinnedMesh (class 3)**: the same three bytes; int bone count, each: string
bone name + 0x40 bytes bind matrix — the bone node is looked up by name; if not
found yet, a `BoneSolvePair` is queued and solved at the end of `load`;
int n, n × `SkinnedMeshVertex` (76 bytes: the 44 above + `weights` vec4 +
`bones` vec4 — bone indices as floats); int m, m × u16 indices; int material id
(same check); if `loadingVersion > 2`: `layer`, `lodIN`, `lodOUT`. **No bounding
sphere and no `isRenderable` for skinned meshes.**

Then `child count` times: `loadBinaryV1`/`loadBinaryV2` (by `loadingVersion`) with
the new node as parent.

### `loadBinaryV1` (0x140215650)

The same header; classes 0, 1 as above; a mesh reads the three bytes, vertices
(44 bytes each), then **u32 indices narrowed to u16**, then the material id. No
layer/LOD/bounding sphere, no skinned meshes. Not used by any file of the
install (versions present: 6 × 1024, 5 × 64, 4 × 1).

### The install against this reader (kn5)

1089 kn5 files, all with magic `sc6969`; versions 6 (1024), 5 (64), 4 (1);
DLC keys: 0 in 528 files, eleven non-zero keys in the rest (where the game gets
the keys it registers with `addDLCKey` — not established).

## `Curve` (Curve.obj) — `.lut` files

Layout (size 0x80): vfptr; static `openedFiles`; `references` 0x8
(`vector<float>`, the x column); `values` 0x20 (`vector<float>`, y); `fastStep`
0x38 (float, purpose not established); `cubicSplineReady` 0x3c; `cSpline` 0x40
(`CubicSpline<float,float>`); `filename` 0x60.

Methods: ctors 0x1400ce4a0 / 0x1402058b0, `addValue` 0x140205ae0, `getCount`
0x1402068e0, `getCubicSplineValue` 0x1402068f0, `getMaxReference` 0x140206930,
`getPairAtIndex` 0x140206940, `getValue` 0x140206990, `load` 0x140206a50,
`loadEncrypted` 0x140206f50, `print` 0x140207350, `scale` 0x1402073e0.

### `load(path)` (0x140206a50)

Prints `Loading lut %S`. Same rule as `INIReader`: if `getPath(path) + ".acd"`
exists, `loadEncrypted(path, acd)`; else the file is read as text (wide stream)
line by line; each line is split on `|` (`getline(…, L'|')`) and **only a line
that splits into exactly two parts** is used: `addValue(stof(part0),
stof(part1))` — the left column is the reference (x), the right the value (y).
`stof` = `wcstod` then narrowed; no number at the start of a part throws
`invalid stof argument`. A missing file: `ERROR: Lut file not found %S`.

### `loadEncrypted` (0x140206f50)

`decryptFile(acd, getFileName(path))`, UTF-8 decoded, then tokenised with
`wcstok_s` on `L"\n"` (so empty lines vanish); a line containing `|`: first
token up to `|` is the reference, the rest of the line (`wcstok_s(…, L"\n")`)
the value, both `stof`. Lines without `|` are skipped.

### `addValue(x, y)` (0x140205ae0)

Appends `x` to `references` and `y` to `values`; `cubicSplineReady = false`. No
sorting, no duplicate check: the file's order is kept.

### `getValue(x)` (0x140206990) — linear, clamped

* empty → prints `EMPTY CURVE, RETURNING ZERO (%S)`, returns 0;
* `x <= r[0]` → `v[0]`;
* else the first `i >= 1` with `x <= r[i]`; none → `v[last]`;
* result `((v[i] - v[i-1]) * (x - r[i-1])) / (r[i] - r[i-1]) + v[i-1]` — in this
  operation order, all float.

`getMaxReference` = `r[last]` (no empty check). `scale(k)`: `v[i] = k * v[i]`.
`getPairAtIndex(i)`: `(r[i], v[i])`, `(0, 0)` out of range. `getCount` = size of
`values`.

### `getCubicSplineValue(x)` (0x1402068f0)

Computes the spline once (`CubicSpline::computeCoefficients(references,
values)`, then `cubicSplineReady = true`) and returns `valueAt(x)`.

## `CubicSpline<float,float>` (kml template, instantiated in KunosSim)

Layout: vfptr; `mElements` (`vector<Element>`); `Element` = { `x`, `a`, `b`,
`c`, `d` } floats (0x14 bytes).

### `computeCoefficients(xs, ys)` (0x140205c20) — a natural cubic spline

Clears `mElements`. If the sizes differ: nothing (not checked further). If
`n < 3`: prints `CubicSpline :: [ERROR] Must have at least three points for
interpolation` and leaves `mElements` empty. Otherwise, all float, the
compiler's 4× unrolling aside:

```
h[0] = x[1] - x[0];  l[0] = 1;  mu[0] = 0;  z[0] = 0
for i = 1 .. n-2:
    h[i]     = x[i+1] - x[i]
    l[i]     = (x[i+1] - x[i-1]) * 2.0f - h[i-1] * mu[i-1]
    mu[i]    = h[i] / l[i]
    alpha[i] = (y[i+1] - y[i]) * (3.0f / h[i]) - (y[i] - y[i-1]) * (3.0f / h[i-1])
    z[i]     = (alpha[i] - h[i-1] * z[i-1]) / l[i]
l[n-1] = 1;  c[n-1] = 0;  z[n-1] = 0
for j = n-2 down to 0:
    c[j] = z[j] - mu[j] * c[j+1]
    b[j] = (y[j+1] - y[j]) / h[j] - (c[j] * 2.0f + c[j+1]) * h[j] * 0.33333334f
    d[j] = (c[j+1] - c[j]) / (h[j] * 3.0f)
elements i = 0 .. n-2: { x[i], y[i], b[i], c[i], d[i] }
```

Constants: 2.0f `__real@40000000`, 3.0f `__real@40400000`, 1/3
`__real@3eaaaaab` (= 0.33333334f). The last point gets no element.

### `valueAt(x)` (0x140207410)

Empty → 0. Binary search for the first element with `e.x >= x`
(`lower_bound`), then one element back unless it is the first. `t = x - e.x`;
result `t * e.b + e.a + t * t * e.c + t * t * t * e.d`, evaluated left to right
as written. Beyond the last element the last cubic is extrapolated.

## `Camera` (Camera.obj, acs.pdb 0x210) and the cockpit camera

Layout (the parts used): `fov` +0x8 (vertical, degrees), `matrix` +0xc
(the camera's world matrix: row 1 right, row 2 up, row 3 −forward, row 4
position), `nearPlane` +0x70, `farPlane` +0x74, `aspectRatio` +0x1a8 (−1:
the video mode's width / height), `dofFactor` +0x1b0. Matrices are row
vectors (`p' = p · M`), right-handed, depth 0..1. Ported in
`src/gfx/camera.{h,cpp}`.

* `getPerspectiveMatrix` (0x14020ef00): `t = 1 / tanf(fov · 0.017453292
  (0x3c8ef998) · 0.5)`, `M11 = t / aspect`, `M22 = t`, `M33 = far / (near −
  far)`, `M34 = −1`, `M43 = near · far / (near − far)`, `M44 = 0`.
* `getViewMatrix` (0x14020eff0): `mat44f::createLookAt(position, position −
  row 3, row 2)`.
* `mat44f::createLookAt` (0x140024090): `z = normalize(eye − target)`, `x =
  normalize(up × z)`, `y = normalize(z × x)`; rows `(x.x y.x z.x 0)`, `(x.y
  y.y z.y 0)`, `(x.z y.z z.z 0)`, `(−eye·x, −eye·y, −eye·z, 1)`.
* `mat44f::setFromHeadingUp` (0x1400602f0): row 1 = `normalize(h × u)`, row 2
  = `u`, row 3 = `−h`; row 4 untouched.
* `rotateHeading` (0x14020f940) / `rotatePitch` (0x14020fa80) / `rotateRoll`:
  `matrix = createFromAxisAngle(Y / X / Z, a) · matrix` (`XMMatrixMultiply`
  0x140056cf0 is `__vectorcall`: the new rotation in XMM0–3 is the left
  operand) — a rotation in the camera's own frame.
* `mat44f::createFromAxisAngle` (0x1400571a0), checked in the instructions:
  `M11 = x·x·k + c`, `M12 = z·s + y·x·k`, `M13 = z·x·k − y·s`, `M21 = y·x·k −
  z·s`, `M22 = y·y·k + c`, `M23 = x·s + z·y·k`, `M31 = y·s + z·x·k`, `M32 =
  z·y·k − x·s`, `M33 = z·z·k + c`, `c = cosf(a)`, `s = sinf(a)`, `k = 1 − c`.
* `mat44f::createFromEuler` (0x140118ef0): from identity, `M = R · M` for
  `Ry(−e.x)`, `Rx(e.y)`, `Rz(e.z)`; **then `M12`, `M21`, `M23`, `M32` are
  negated** (XORPS with the sign mask, 0x140118fe0..); then `M41..M43 = t`.
  It inverts `ReplayRecorder::recordFrame`'s encoding `x = atan2f(−M31,
  M33)`, `y = asinf(M32)`, `z = atan2f(−M12, M22)` (0x1401609d0). (The sign
  flips were missed at first: the benchmark frame came out rolled the wrong
  way — the frame comparison caught it.)

### `CameraOnBoard` (ksACCamera, 0x170) — `eCockpit`

Ctor (0x1400c84e0): `onBoardFov` 54, `farPlane` 15000, `isWorldAligned`
true, then `cfg/camera_onboard.ini` (`INIReaderDocuments`: the user's
Documents) `[MODE] IS_WORLD_ALIGNED`, `FOV` (0 → 54), `[GFORCES]`, `[SHAKE]`,
`[ROTATION]`; `cfg/camera_manager.ini` `[SHAKE] GFORCEX/Y/Z`, `SHAKEMULT`
scale them; per car `car.ini` `[GRAPHICS] ON_BOARD_PITCH_ANGLE`, `SHAKE_MUL`,
`ON_BOARD_LOOKBACK_OFFSET` and the user's `cfg/cars/<car>/view.ini`
`[CAMERA] ON_BOARD_PITCH_ANGLE` override → `customCameraSettings` {pitch,
yaw} in radians (· 0.017453292).

`update` (0x1400c9ea0), in order:

1. in replay mode `dt ·= replayManager.timeMult`; `car` = the focused car;
2. `h = normalize(−(−bodyMatrix row 3))` (sign flip, then `· −1.0f`
   0x1404abb9c), `u = normalize(bodyMatrix row 2)`; world-aligned: `h` with
   y = 0 renormalised, `u = (0,1,0)`; `camera.matrix.setFromHeadingUp(h, u)`;
3. `camera.fov = onBoardFov`, `farPlane = farPlane`, `nearPlane = 0.05f`
   (0x3d4ccccd at camera+0x70, 0x1400ca1a6), `dofFactor = 0`; name
   `ON_BOARD`, no chromatic aberration, no lens flare, shadow splits
   (1.3, 80, 250, 500), exposure from the car and `hdrLevels`;
4. position = `driverEyesPosition · bodyMatrix`, plus — unless VR without
   `[VR] ENABLE_CAMERA_SHAKE` — a g-force offset (`gForceMix · accG` in the
   body frame, lagged by `gForceLagMix`) and a shake (`SignalGenerator3D`,
   frequency and scale · clamp(speed · 0.01, 0, 1), still camera → 0) times
   `shakeMul`, all scaled by clamp(speed · 0.3, 0, 1) — **not ported**;
5. TrackIR, or `lookLeftRight` (0x1400c9b80: the look-left/right head
   rotation, then `rotateHeading(customYaw + headRotationAnimation)`,
   `rotatePitch(customPitch)`) or `lookBack`.

`CarAvatar::bodyMatrix` = `makeBodyMatrix(physicsState.worldMatrix)`
(0x1400d8ec0, in `CarAvatar::update`): the world matrix with its translation
moved by `graphicsOffset` (car.ini `[BASIC] GRAPHICS_OFFSET`, read in
`CarAvatar::initCommon`) in the car's frame; `GRAPHICS_PITCH_ROTATION` ≠ 0
adds an X rotation (not ported). `driverEyesPosition` = car.ini `[GRAPHICS]
DRIVEREYES` (overridable by the user's `view.ini`).
