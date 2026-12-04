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
   * int texture-mapping count; each: string resource name
     (`Material::getResourceIndex`), int (4 bytes, the slot; read, not
     used), string texture name — resolved as in "Texture mappings" below.

### `loadTexture` (0x1402171a0)

int `active`. **If 0, nothing else is read** (Content Manager's reader reads
the name and size regardless). Else: string name, int size, then
(decompilation `ghidra_projects/decomp/kn5io.c`, `resstore.c`):

1. `over = getSkinOverridenTexturePath(Path::getFileName(name))`; if empty,
   again with `Path::getFileName(name after its last ':')`
   (`find_last_of(L"::")` — any colon; the whole name when there is none).
2. **The key is `Path::getPath(loadingFilename) + L"::" + name`** — the
   kn5's folder, not the name alone: every kn5 of one folder (a car and its
   LODs) shares textures through the store, files of other folders never do.
3. `over` non-empty → `ResourceStore::getTexture(over, false)` (from the
   file: D3DX's default load info, LINEAR mips), **its `fileName` replaced
   by the key**, pushed onto `materialList.textures`; the embedded bytes
   skipped (`seekg(size, cur)`).
4. else the store has the key (`hasTexture`) → `getTextureFromBuffer(key,
   null, 0)` returns the stored one, pushed; bytes skipped.
5. else the `size` bytes read and `getTextureFromBuffer(key, bytes, size)`
   (TRIANGLE mips), pushed.

### Texture mappings (in `loadMaterialsBinary`, 0x140216240)

Per mapping, `res = getResourceIndex(resource name)`. **`-1` → nothing
more, no message.** Else, with `key = Path::getPath(loadingFilename) +
"::" + texture name`:

* `key.compare(L"NULL") != 0` (always: the key holds "::") →
  1. `over = getSkinOverridenTexturePath(texture name)` (the name itself
     this time, not its file name); if empty, the same second try as
     `loadTexture` (after the last ':', `getFileName`);
  2. `over` empty → `MaterialList::getTextureFromName(key)` (0x14022b6c0:
     the first of this file's textures whose `fileName` equals the key —
     `std::_Find_if`, 0x14022b4c0); its `kid` null → `ResourceStore::
     getTexture(key, false)` — the store by the key (a texture another kn5
     of the folder loaded; the key is never a file);
  3. `over` non-empty → `"Assign texture override for textureless kn5. RES:
     %S  FILENAME:%S"` (resource name, `over`) and `getTexture(over,
     false)` — printed for **every** mapping with an override, the textured
     kn5 too (the original's log shows it for lotus_elise_sc.kn5).
  The Texture's `kid` and `fileName` go into the resource (+0x8, +0x10).
* still no `kid` → `"ERROR [%S] couldn't set texture %S for mat: %S
  res:%S"`.

### `ResourceStore` (acs.pdb 0x20; `GraphicsManager::resourceStore` +0x180)

`store` (`map<wstring, Texture>`) 0x8, `graphics` 0x18; made with
`operator new(0x20)` in `GraphicsManager`'s ctor (0x140201620) after
`setShadowMapBias`. `Texture` (0x28): `kid` 0x0, `fileName` 0x8.

| method | address | |
|---|---|---|
| `getTexture(path, noLoad)` | 0x1402000d0 | stored → it; else `Path::fileExists(path, false)` and `!noLoad` → `Texture(path)` (`kglCreateTextureFromFile`, `fileName = path`), stored under the path; else an empty Texture |
| `getTextureFromBuffer(key, data, size)` | 0x140200250 | stored → it; else `Texture(data, size)` (`kglCreateTextureFromBuffer`) with `fileName = key`, stored |
| `hasTexture(key)` | 0x1402003c0 | map lookup |

`Texture`'s ctors: `()` 0x1400322f0; `(path)` 0x1401fddc0; `(RenderTarget*)`
0x1401fde40 (`kglCreateTextureFromRT(kidColor)`); `(data, size)` 0x1401fde80;
`(data, w, h, PixelFormat)` 0x1401fdec0 (`eRGBA8` → kgl format 1, `eRGBA32`
→ 2, else 0, `kglCreateTextureFromBufferWithFormat`).

### `getSkinOverridenTexturePath(name)` (0x140214f90), `addTextureFolder` (0x140214e90)

For each folder of `skinOverridePath` (0x48, a `vector<wstring>`, in
`addTextureFolder` order): `folder + L"/" + name`; the first that
`Path::fileExists(…, false)` prints `"SKINNED TEXTURE %S FOUND,
OVERRIDING"` and is returned; none → `L""`. Callers of `addTextureFolder`:
`CarLodManager::loadLod` (`content/cars/<car>/skins/<CarAvatar::
getCurrentSkin>`), `PitCrew::PitCrew`, `DriverModel::DriverModel`,
`LollipopCrew::LollipopCrew`; the track's folder (`ADDED TRACK SKIN
OVERRIDE: default` in log.txt) comes from `TrackAvatar::init3D`
(`system/cfg/track_skins.ini`, not read yet).

### `Path` (ksCommon)

* `getPath(p)` (0x140231bc0): `p` up to its last `/` or `\` (without it);
  **the whole string when there is none**.
* `getFileName(p)` (0x140230910): after the last `/` or `\`; the whole
  string when there is none.
* `fileExists(p, noAcd)` (0x1402305e0): `getPlatformSpecificPath(p)`; unless
  `noAcd`, `FolderEncrypter::fileExists(getPath(p) + L".acd",
  getFileName(p))` true → true; else an `ifstream` opened for reading. No
  texture folder of the install has an `.acd` beside it (only the cars'
  `data.acd`: `find content -name '*.acd' ! -name data.acd` is empty), so
  for textures only the file is checked.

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
* `rotateOnAxis` (0x14020f9f0): `matrix = createFromAxisAngle(axis, a) ·
  matrix`, the axis as passed (not normalised).
* `moveForward` (0x14020f0a0): `M4i = (−M3i) · d + M4i` (the sign by XORPS
  before the product); `moveRight` (0x14020f0f0): `M4i = M1i · d + M4i`;
  `moveUpWorld` (0x14020f130): `M42 += d` (M41, M43 rewritten unchanged).
  Ported: `render/camera.h`.

### `CameraMouseControlBase` (Camera.obj's neighbour, acs.pdb 0x40) — read and ported 2026-12-04

Fields: vtable +0, `MOVE_SPEED` +0x8, `MOVE_SPEED_SHIFT` +0xc,
`MOVE_SPEED_CTRL` +0x10, `mouseRotationSpeed` +0x14, `moveSpeed` +0x18,
`isVertialStrafeActive` +0x1c, `useRightButtonForMouseLook` +0x1d,
`moveSpeedShift` +0x20, `moveSpeedCtrl` +0x24, `target` (Camera*) +0x28,
`lastMousePoint` (pair<long,long>) +0x30, `lastMouseDown` +0x38
(`ghidra_projects/decomp/cam_mouse_base.c`, `cam_mouse_base_dis.txt`).

* ctor (0x14020fc20): immediates 5.0 (0x40a00000), 0.05 (0x3d4ccccd), 50
  (0x42480000) into the three constants and copied into the three speeds;
  `mouseRotationSpeed` 0.01 (0x3c23d70a); the word 0x100 at +0x1c (strafe
  off, right button on); `target` = the camera; the point and the press
  cleared. Dtor 0x14020fc70; `getCamera` 0x14020fcb0 (`target`).
* `update` (0x14020ff30): `stepKeyboard(dt, moveSpeed)`, `mouseLook(dt, 0)`.
* `stepKeyboard` (0x14020fe00): `speed *= moveSpeedShift` with VK_SHIFT,
  then `*= moveSpeedCtrl` with VK_CONTROL (GetAsyncKeyState ≠ 0); with
  `isVertialStrafeActive`: VK_NEXT → `moveUpWorld(−(dt·speed))`, VK_PRIOR
  → `moveUpWorld(dt·speed)`; VK_UP / VK_DOWN → `moveForward(±dt·speed)`;
  VK_LEFT / VK_RIGHT → `moveRight(∓ / ±dt·speed)`, in that order.
* `mouseLook` (0x14020fcc0; its floats unused): GetCursorPos;
  GetAsyncKeyState(2, or 1 without `useRightButtonForMouseLook`). When down
  now and `lastMouseDown`: `rotatePitch(−(((float)(y − lastY) ·
  mouseRotationSpeed) · fov) · 0.0166666675 (0x3c888889 at 0x1404abae8))`
  (integer subtraction, CVTDQ2PS, MULSS in that order, XORPS); then
  `XMMatrixInverse` (0x14006c280) of the matrix the pitch left, and
  `rotateOnAxis(its row 2's x y z, (float)(lastX − x) · speed · fov ·
  0.0166666675)` — the heading about the world's up seen in the camera's
  frame. Always: `lastMouseDown = down`, `lastMousePoint = cursor`.

Ported: `render/camera_mouse_control_base.h`; GetAsyncKeyState and
GetCursorPos are seams (the app: its AsyncKeyState with the mouse buttons
as VK 1 and 2, SDL's global mouse position).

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

## The renderer over kgl: `CBuffer`, `Shader`, `ShaderManager`, `GraphicsManager`, `GLRenderer`

Read 2026-11-21 (decompilations in `ghidra_projects/decomp/kunossim_render.c`,
`glrenderer.c`, `gui_render2d.c`; `setviewmatrix.asm`). Ported as
`src/render`; kgl itself is docs/functions/kgl.md.

### `CBuffer` (0x28 bytes)

| offset | type | field | notes |
|---|---|---|---|
| 0x0 | int | `size` | |
| 0x4 | int | `slot` | |
| 0x8 | bool | `isSystem` | set by `initCBuffers` for the four system buffers |
| 0x9 | bool | `isPS` | set false by both ctors; nothing read sets it — purpose not established |
| 0xa | bool | `isVS` | as `isPS` |
| 0x10 | void* | `kid` | `kglCreateCBuffer(size)` |
| 0x18 | uchar* | `data` | `new[size]`, zeroed |
| 0x20 | bool | `touched` | |

* `CBuffer()` 0x140219900: all zero. `CBuffer(slot, size)` 0x140219890 and
  `init(slot, size)` 0x140219990: data zeroed, kid created, touched (init
  also clears `isSystem`).
* `set(src, offset, n)` 0x140219a50: memcpy in, touched. `get` 0x140219970:
  memcpy out. `touch` 0x140219a80. `map(src, n)` 0x1402199f0:
  `kglCBufferMap(kid, src, n)`, untouched.
* **`commit`** 0x140219920: touched → `kglCBufferMap(kid, data, size)`;
  then `kglCBufferBind(kid, slot)` — always for a non-system buffer, only
  when touched for a system one; untouched after.
* `~CBuffer` 0x140219a10: `kglDestroyCBuffer` when data and kid exist.

### `ShaderVariable` (0x40), `ShaderResource` (0x30), `Shader` (0xc8)

`ShaderVariable`: `name` 0x8, `type` 0x28 (`eVariableType`: eFloat 0, eFloat2,
eFloat3, eFloat4, eMatrix 4, eTypeUndefined 5), `size` 0x2c, `offset` 0x30,
`buffer` 0x38. The ctor (0x140209460) types it by size 4/8/12/16/64; any other
size is undefined and prints `ERROR: Variable type cannot be found` unless the
name is `bones`. `set(data)` 0x140209600 = `buffer->set(data, offset, size)`.
`ShaderResource`: `name` 0x8, `slot` 0x28.

`Shader`: `name` 0x8, `vars` 0x28, `resources` 0x40, `cBuffers` 0x58 (its
own), `options` 0x70 (nothing read fills it), `isAlphaTested` 0x88, `ilType`
0x8c (`ILType`: Default 0, Skinned 1, Particle 2, GUI2D 3), `guid` 0x90,
`useNullPS` 0x94, static `guidCount`, `graphics` 0x98, `filename` 0xa0, `kid`
0xc0.

* ctor 0x140219de0: `kid = kglCreateShader(filename)`, `useNullPS` false,
  `isAlphaTested = kglShaderGetParam(kid, 0) ≠ 0`, `ilType = param 1`,
  `initShaderBinary`.
* `initShaderBinary` 0x14021a490: `name = Path::getFileNameWithoutExtension
  (filename)`, `guid = ++guidCount`, `reflectVars`.
* **`reflectVars`** 0x14021a550: (1) each constant buffer the program
  declares: `GraphicsManager::getCBuffer(name)`; when null, a new
  `CBuffer(slot, size)` into `cBuffers`. (2) each variable **whose buffer is
  not a system one** (`getCBuffer(cBufferName)` null — the whole block is
  under that test; corrected 2026-11-22, the first reading had every
  variable): the own buffer whose slot is the variable's (else null); a
  name already in `vars` is skipped; else `new ShaderVariable(name, buffer,
  offset, size)`. A system buffer's variables get none. (3) each texture:
  `ShaderResource(name, slot)`.
* `apply` 0x14021a3b0: `kglSetShader(kid)`. `getVar(name)` 0x14021a3c0: the
  first with that name, else null.
* `~Shader` 0x140219ef0: the own CBuffers deleted, `kglDestroyShader(kid)`.

### `ShaderManager` (0x28: `graphics` 0x8, `shaders` 0x10)

`getShader(name)` 0x140227b40: `std::_Find_if` with a lambda (0x1402277e0)
comparing `Shader::name`; when absent, and `system/shaders/win/<name>_ps.fxo`
and `_vs.fxo` both exist (`Path::fileExists`), `new Shader(graphics,
"system/shaders/win/<name>")` pushed; else `ERROR: Shader %S NOT FOUND,
RETURNING NULL` and null. `cleanup` 0x140227ae0: each shader's deleting
destructor.

### `GraphicsManager` (0x4e0) — the part the 2D layer uses

Fields: `videoSettings` 0x10 (`VideoSettings` 0x50: aaSamples 0x0, width 0x4,
height 0x8, hWnd 0x10, isFullscreen 0x18, vSync 0x19, anisotropic 0x1c,
aaQuality 0x20, shadowMapSize 0x24, fpsCapMS 0x28, dxgiModeIndex 0x30,
worldDetail 0x34, ppHDREnabled 0x38, ppHeatShimmer 0x39, ppFXAA 0x3a,
ppRaysOfGod 0x3b, ppQuality 0x3c, ppGlare 0x40, ppDof 0x44, tripleBuffer
0x48, refresh 0x4c), `stats` 0x60, `lightingSettings` 0x74, `renderFlags`
0x128 (`maxFrameLatency` 0x0, `mipLodBias` 0x4),
`suspendViewportUpdateOnSetRenderTarget` 0x130, `gpuProfiler` 0x138,
`pvsProcessor` 0x140, `currentCubeMap` 0x148, the resize events 0x150/0x168,
`resourceStore` 0x180, **`state`** 0x188, `gl` 0x380, `customSunDirection`
0x388, `errorStrings` 0x398, `glRenderers` 0x3b0, `multiSampleQuality` 0x3c8,
`samplerStates` 0x3d0, **`sysBuffers`** 0x408, `cBuffersMap` 0x4a8,
`shaderManager` 0x4b8.

`RenderState` (0x1f8): `textures[32]` 0x0, `cullMode` 0x100, `blendMode`
0x104, `depthState` 0x108, `material` 0x110, `projectionMatrix` 0x118,
`viewMatrix` 0x158, `worldMatrix` 0x198, `shader` 0x1d8,
`currentRenderTarget` 0x1e0, `currentDepth` 0x1e8, `overrideNoMS` 0x1f0.
Enums: `CullMode` eCullFront 0, eCullBack, eCullNone, eCullBiased,
eCullWireFrame, eCullFrontNoMS 5; `BlendMode` eOpaque, eAlphaBlend,
eAlphaToCoverage; `DepthMode` eDepthNormal, eDepthNoWrite, eDepthOff,
eDepthLessEqual; `SamplerState` eDefaultSampler, eLinearClamped.

* **ctor** 0x140201620 (the part read): `anisotropic = 4`, `LightingSettings`
  ctor, `mipLodBias = 0`, `initRenderFlags`, kglInit (and the safe mode,
  docs/functions/acs.md), `initCBuffers`, `initSamplerStates`, then **`gl =
  new GLRenderer(this, 32 (0x20), true)`**.
* `initRenderFlags` 0x140202f60: `system/cfg/graphics.ini`, verbose:
  `[DX11] MAXIMUM_FRAME_LATENCY` (getInt), `MIP_LOD_BIAS` (getFloat) — the
  two lines in log.txt before the display modes.
* **`initCBuffers`** 0x140202d20: cbCamera (slot 0, 0xe0), cbPerObject (1,
  0x40), cbLighting (2, 0xa0), cbShadowMap (3, 0xd0), all `isSystem`.
  cbLighting's defaults: 0x20 `lightingSettings.lightColor` (12 bytes; the
  LightingSettings ctor is not read); 0x00 (1, −1, 0)/√2 (x = 1/sqrtf(2), y =
  x·−1, z = x·0); 0x10 (0x3ecccccd ×3, 1); 0x40 (0x3e909091, 0x3edcdcdd,
  0x3f34b4b5, 1); 0x30 (0x3f40c0c1, 0x3f48c8c9, 0x3f73f3f4, 1); 0x50 2.0;
  0x80 0; 0x84 10000 (0x461c4000); 0x88 400 (0x43c80000); 0x8c 500
  (0x43fa0000); 0x90 1.0. What the shaders call these fields is in their
  RDEF (not tabulated here).
* `initSamplerStates` 0x140203180: aniso = kglCreateSampler(0, 0,
  anisotropic, mipLodBias); shadow (3, 1); point (2, 0); pointClamp (2, 1);
  linearClamp (1, 1); linearShadow (1, 0); linearSimple (1, 0); then
  `setSamplerState` 0x140204800: PS slots 0 aniso, 1 shadow, 2 point, 4
  pointClamp, 3 linearShadow, 5 linearSimple. `overrideSamplerState`
  0x140204410: slot 5 ← linearSimple (eDefaultSampler) or linearClamp
  (eLinearClamped).
* **`beginScene`** 0x140202580: GPU profiler frame; `kglSetDefaultState`;
  state cull = none, depth = normal (kgl not called: kglSetDefaultState set
  them); blend → opaque through kgl when not already; screen targets
  (`kglGetScreenRenderTarget`, `…DepthTarget`) unless aaSamples ≠ 1 with HDR;
  `setSamplerState`; `setViewport(0, 0, width, height)`; stats zeroed;
  `updateLightingSetttings`. `endScene` 0x140202850: the `END_FRAME` query,
  `kglSwapBuffers`, the profiler's end.
* `setViewport(x, y, w, h)` 0x140204ff0: `kglSetViewport`; cbLighting 0x54 =
  1/w, 0x58 = 1/h (0x3f800000 over the float); touch.
  `setScreenRenderTargets` 0x140204880: screen colour, its depth (null when
  aaSamples ≠ 1 with HDR), the viewport over the video size.
  `setRenderTarget(rt)` 0x140204760: null → the screen's; else colour and
  depth (`kglSetRenderTargets`) or the colour alone (`kglSetRenderTarget`);
  the viewport over the target unless suspended. `clearRenderTarget`
  0x140202640 = kglClearColor; `clearRenderTargetDepth` 0x140202650 =
  kglClearDepth.
* **`getCBuffer(name)`** 0x1402028f0: `cbCamera`, `cbLighting`,
  `cbShadowMaps` (sic), `cbPerObject` → sysBuffers; else `cBuffersMap`'s; else
  null. `commitShaderChanges` 0x1402026a0: commit cbCamera, cbLighting,
  cbPerObject, cbShadowMap. `getShader` 0x140202c60 → the shader manager.
  `setShader(s)` 0x140204a00: `apply` when ≠ state's.
* **Matrices.** `setProjectionMatrix(m)` 0x140204660: cbCamera 0x40 = mᵀ;
  state's. `setViewMatrix(m, camera)` 0x140204d00: state's; cbCamera 0x00 =
  mᵀ; with a camera: 0xc0 its position (matrix M41..M43), 0xd0 nearPlane,
  0xd4 farPlane, 0xd8 fov; then **0x80 = (XMMatrixInverse(view ·
  projection))ᵀ** — `XMMatrixMultiply` with the view in XMM0–3 and the
  projection through RDX (0x140204ef9), the inverse's rows stored as columns
  (0x140204f2a..0x140204fce). `setWorldMatrix(m)` 0x1402050a0: state's;
  cbPerObject 0x00 = mᵀ. The getters 0x140202c30, 0x140202cc0, 0x140202cf0.
* **`setScreenSpaceMode`** 0x1402048e0: projection M11 = 2/W (0x40000000),
  M22 = 2/−H, M33 = −0.5 (0xbf000000), M41 = W/−W, M42 = H/H, M43 = 0.5
  (0x3f000000), M44 = 1, the rest 0; view and world identity. Callers:
  `Game::onIdle` (before evOnPreGUI, GUI::render, renderHUD, evOnPostGui),
  `ScreenCapturer::renderHUD`, the virtual mirror, the VR mirror textures.
* `setTexture(slot, tex)` 0x140204c70: tex's kid null → unbind when the slot
  holds one; else kglSetTexture when ≠ the slot's; the slot = kid.
  `clearTextureSlot` 0x140202660.
* `setBlendMode` 0x1402044e0, `setDepthMode` 0x140204580 (eDepthNormal → 0,
  NoWrite → 1, Off → 2, LessEqual → 3), `setCullMode` 0x140204510 (front →
  FrontNoMS under `overrideNoMS`): kgl's state only when it differs.
  **`resetRenderStates`** 0x140204440: blend 0, cull 0 (front), depth 0 —
  each through kgl; material, overrideNoMS, shader cleared; the 32 texture
  slots forgotten (not unbound).
* `createGLRenderer(n)` 0x140202710: `new GLRenderer(this, n, false)` into
  `glRenderers`. `getGL` 0x1400244d0.

### `GLRenderer` (0x110)

| offset | type | field |
|---|---|---|
| 0x8 | vector<pair<int, void*>> | `buffers` (vertex count, kgl dynamic buffer) |
| 0x20 | int | `currentIndex` |
| 0x28 | GraphicsManager* | `graphics` |
| 0x30 | eGLPrimitiveType | `primitive` (eLines 0, eLinesStrip 1, eTriangles 2, eQuads 3) |
| 0x34 | vec4f | `color` |
| 0x44 | bool | `useTexture` |
| 0x48 | vec2f | `texCoord` |
| 0x50 | Shader* | `shader` |
| 0x58 | IndexBuffer* | `fullQuadIB` |
| 0x60 | VertexBuffer<MeshVertex>* | `fullQuadVB` |
| 0x68 | Shader* | `glShader` |
| 0x70 | Shader* | `glShaderTex` |
| 0x78 | uint | `tempCounter` |
| 0x7c | MeshVertex[3] | `tempVertices` |
| 0x100 | MeshVertex* | `tempBuffer` |
| 0x108 | uint | `maxVertices` |

`MeshVertex` (0x2c): pos 0x0, normal 0xc, texCoord 0x18, tangent 0x20.

* **ctor** (graphics, maxVertices, fullQuad) 0x1401fdfe0: `tempBuffer =
  new MeshVertex[maxVertices]` (zeroed); buffers of n = 6, then each next =
  2·min(n, max), while n ≤ max (at least one), each
  `kglCreateDynamicVertexBuffer(min(n, max)·44, 44, null)`; one more of
  `max` when the last is smaller; primitive eTriangles; with `fullQuad`,
  `initFullScreenQuad` (0x1401feb30, not read).
* `begin(prim, shader)` 0x1401fe800: primitive, shader, currentIndex 0,
  tempCounter 0, useTexture false. `color3f` 0x1401fe820 (alpha 1),
  `color4f` 0x1401fe840 / 0x1401fe850, `texCoord2f` 0x1401ffbf0 (sets
  `useTexture`).
* **`vertex3f(x, y, z)`** 0x1401ffc20: at `maxVertices` prints `ERROR!
  GLRenderer::vertex3f currentIndex> %u` and returns. eLines, eLinesStrip,
  eTriangles: tempBuffer[i] = pos, normal = colour rgb, texCoord, tangent.x =
  colour alpha (tangent.y, .z untouched). eQuads: the first three go to
  `tempVertices` (same fields); the fourth writes tempVertices 0, 1, 2, 0, 2
  (whole) and itself — six vertices — and resets tempCounter.
* **`end`** 0x1401fe870: the first buffer with count ≥ currentIndex (none:
  `ERROR: Could not find suitable buffer for %d vertices in %d buffers` and
  `BUFFER: %d v` per buffer, then on with a null buffer);
  `kglVertexBufferMap(buffer, tempBuffer, currentIndex·44)`;
  `kglSetVertexBuffer`; the shader = begin's, else `GL` (untextured) or
  `GLTextured` (useTexture), fetched once through `getShader`;
  `setShader`, `commitShaderChanges`; then kgl's primitive eLines → 1,
  eLinesStrip → 2, eTriangles / eQuads → 0, returning before the draw when
  currentIndex < 1, 1, 3, 4; `kglDraw(currentIndex, 0)`;
  `kglSetPrimitiveType(0)`.
* `quad(x, y, w, h, textured, shader)` 0x1401ff420: eQuads, reset, corners
  (x, y) (x, y+h) (x+w, y+h) (x+w, y) with texture (0,0) (0,1) (1,1) (1,0)
  when textured; `end`. `quadCentred` 0x1401ff540: the same about a centre
  (half sizes · 0x3f000000). `quadCentredRotated` 0x1401ff6b0: world =
  createFromAxisAngle((0,0,1), angle) · translation(cx, cy) · the current
  world (the decompiler's order of the two `XMMatrixMultiply`; operands not
  confirmed in the disassembly), the quad at ±w/2, ±h/2, then the world put
  back. `fullScreenQuad` 0x1401feaa0: the full-quad VB/IB,
  `kglDrawIndexed(6, 0, 0)` (not ported).

### Who draws the 2D layer, and with which states

* `ksgui::GUI::render` 0x140254c10 (active, no render target) and
  `doRender2D` 0x1402539d0: `resetRenderStates`, `setDepthMode(eDepthOff)`,
  `setBlendMode(eAlphaBlend)`, each visible control's render, the taskbar,
  the `GUI` profiler query.
* `ksgui::Control::render` 0x140244b80 (on `controlGLR`): background —
  begin(eQuads), backColor, (l,t) (l,b) (r,b) (r,t), end; backTexture —
  `setTexture(0)`, backTextureColor, `quad(…, true)`; border —
  begin(**eLinesStrip**), borderColor, (l,t) (l,b) (r,b) (r,t) (l,t), end;
  the text (`Font::blitString`); the children.
* `SplashScreen::renderHUD` 0x1401a0f90: `setScreenRenderTargets`, depth
  off, `setTexture(0, …)`, alpha blend, then its quads.
* **`StartingLights::renderLight`** 0x1401a3420: color3f, `setTexture(0,
  texture)`, `begin(eQuads)`, `quad(x, y, w, h, true)` — which draws — then
  **`end()` again**, which draws the same six vertices a second time
  (currentIndex is still 6, useTexture still set): every light is blended
  twice.

### The port and what it measured (2026-11-21)

`src/render` holds the five classes; `gfx::Screen2D` replays a frame's 2D
draws through them on kgl (`GL`, `GLTextured` translated from the install's
`.fxo`; `kglInit` with the swapchain's format). Strings stay SDL_ttf
textures drawn as GLTextured quads (FW1FontWrapper is identified, not
reversed). Not ported: `initFullScreenQuad`, the lighting settings, the GPU
profiler, cameras in `setViewMatrix`, KunosSim's `RenderTarget`;
`XMMatrixInverse` is a cofactor inverse (same matrix, not the same last
bits).

Against `captures/menu_orig/frame_027.png` (`tools/frame_diff.py
--region`): the ESC menu's opaque buttons mean |d| ≤ 0.033/255; the edge line
(`ESCMenu::render`, eLines at x = 100) now lands in **column 99 through the
rasteriser itself** (Metal's line rule matches D3D11's here), so
`Screen2D::line`'s x − 1 shift is gone; the race control panel's bars,
icons and texts in place. The splash against `splash_orig/frame_017.png`:
0.264 % of pixels > 8/255 (glyph edges, as before), the AC logo ≤ 1/255.

## The 3D scene without post-processing (map, 2026-11-22)

The target: `video.ini [POST_PROCESS] ENABLED=0` (set in the bottle on
2026-11-22), which builds the plain `CameraForward` (log.txt "CREATING
CAMERA FORWARD"; ksCameraYebis.md "Post-processing off"). The original's
frames: `captures/scene_pp_off/` (F8 at 4 and 8 s after TIME TO INIT,
`tools/ac_input/session_shot.sh`; lotus_elise_sc at magione, the start
camera — it moves, so the two shots differ; the shots are JPEG, so a
comparison needs a tolerance or a lossless capture).

Decompilation: `ghidra_projects/decomp/scene_core.c` (CameraShadowMapped,
Node, Mesh, Material, SkinnedMesh, Model, BoundingFrustum, PvsProcessor).

### The camera's vtable (`??_7CameraForward@@6B@` 0x1404ed0a8)

| slot | function |
|---|---|
| +0x10 / +0x18 / +0x20 | `Camera::getPerspectiveMatrix` 0x14020ef00, `getViewMatrix` 0x14020eff0, `getFinalWorldMatrix` 0x14020eed0 |
| +0x28 | `CameraShadowMapped::shadowMapPass` 0x14020d6a0 |
| +0x30 | `CameraShadowMapped::renderPass` 0x14020cf20 |
| +0x38 | `CameraForward::render` 0x14021fc40 |
| +0x40 / +0x48 / +0x50 | `resetHDR` 0x140220150, `onResize` 0x14021f990, `setSolveBlurRenderTarget` 0x140220250 |

### `CameraShadowMapped::renderPass` (0x14020cf20) — the main pass

1. `setDepthMode(eDepthNormal)`; a `CameraMeshFilter(camera, Opaque, …)`
   and a `MaterialFilter`; a `RenderContext {graphics, materialFilter,
   meshFilter, camera}`;
2. with a render target of its own: `setRenderTarget`, cull front;
3. `Camera::renderCamera` (the camera's constant buffer), `clearBuffers`;
4. the sky: world = identity, depth off, `PvsProcessor::begin(ctx,
   Classic, none, none)`, `SkyBox::render(ctx)`, `PvsProcessor::end`;
5. the opaque pass: depth normal, `PvsProcessor::begin(ctx, Classic,
   &shadowRT, graphics->currentCubeMap)`, the root node's render (vtable
   +0x18), `end`; `Camera::renderAxis` when the debug field asks;
   profiler `MAIN_PASS`;
6. the transparent pass: a `CameraMeshFilter(…, Transparent, …)`, depth
   no-write, `PvsProcessor` around the root's render again, depth normal;
   profiler `TRANS_PASS`.

Read whole 2026-11-23 (`ghidra_projects/decomp/renderpass.c`, `.asm`):
the filters' layer is `(int)camera->maxLayer` (float +0x1ac, CVTTSS2SI at
0x14020cf9d); the render target is the camera's (+0x190), set only when
not null; the sky step runs only with `skyBox` (+0x98) and sets the world
matrix to the identity (rows 0x1404ae810, 0x1404ae820, 0x1404ae830,
0x1404af0a0); the PvsProcessor is `graphics->pvsProcessor` (+0x140), the
cube map `graphics->currentCubeMap` (+0x148); **the transparent pass
reuses the opaque pass's `MaterialFilter`** (its last material kept);
`renderAxis(mode == 1)` when `axisRenderingMode` (+0x7c) ≠ 0.
`clearBuffers` (0x14020ee60): `eColor` → colour, `eDepth` → depth,
`eColorAndDepth` → both, `eDontClear` → nothing. Ported as
`render::renderPass` (`render/camera_pass.h`; the sky and the shadow maps
are the caller's, neither ported); `scene_probe` draws through it — its
frame byte for byte the one drawn before by hand.

### The lighting — read 2026-11-23 (`ghidra_projects/decomp/lighting.c`, `.asm`, `sunanimator.c`, `initlighting.c`)

`GraphicsManager::lightingSettings` (`LightingSettings` 0xb4 at +0x74),
`useCustomSunDirection` +0x8, `customSunDirection` +0x388.

* `LightingSettings()` 0x140201da0: direction (0, −1, 0); lightColor (1,
  0.97 0x3f7851ec, 0.92 0x3f6b851f); every horizon/sky/sun/ambient colour
  1; angle, headingAngle 0; pitchAngle 45; fogColor (0.1, 0.7, 0.9),
  fogLinear 2000, fogBlend 0.5; cloud cover 0.6, cutoff 0.7, colour 0.2,
  offset 0; saturation 1; gameTime 0; sunAngleGamma 1.
* `loadLightingSettings()` 0x1402042b0 = `(L"system/cfg/colorCurves.ini")`,
  called by the GraphicsManager ctor (0x140201a42) and
  `WeatherManager::applyCustomWeather` (with the weather's file).
  `loadLightingSettings(path)` 0x140203250: `[HEADER] VERSION`; mult 1, or
  `[HEADER] HDR_OFF_MULT` when `ppHDREnabled` is off; **VERSION ≥ 2**:
  HORIZON HIGH, HORIZON LOW, SKY LOW, SKY HIGH, SUN LOW, SUN HIGH, AMBIENT
  LOW, AMBIENT HIGH, each `getFloat4` (r, g, b, w) → `((w·c)·(1/255))·mult`
  (1/255 = 0x3b808081 at 0x1404abae4); **VERSION < 2**: `getFloat3 ·
  (1/255)`, no mult, and AMBIENT HIGH copied raw (0x1402041ef); then
  `[HEADER] ANGLE_GAMMA` → sunAngleGamma; `updateLightingSetttings`.
  The install's colorCurves.ini is VERSION 3, HDR_OFF_MULT 0.28.
* `updateLightingSetttings` (sic) 0x140205190 — also the last call of
  **`beginScene`** (0x140202580), so every frame:
  direction = customSunDirection when `useCustomSunDirection`; else
  `R = XMMatrixMultiply(XMMatrixMultiply(createFromAxisAngle((1,0,0),
  pitch·k), createFromAxisAngle((0,0,1), angle·k)),
  createFromAxisAngle((0,1,0), heading·k))` (k 0x3c8ef998), (0, −1, 0)
  through R as `((R2j·(−1) + R1j·0) + R3j·0) + R4j` (the zeros multiplied),
  normalised by `1/√((y² + x²) + z²)` unless the root is 0 or a NaN.
  `g = powf(1 − t, sunAngleGamma)`, `t = −dir.y` clamped (above 1 → 1,
  below 0 or a NaN → 0); each colour `(low − high)·g + high`. cbLighting:
  0x00 dir (w 0), 0x10 ambient, 0x20 sun (w 0), 0x30 horizon, 0x40 sky,
  0x5c fogLinear, 0x60 fogBlend, 0x64 fogColor, 0x70 cloudCover, 0x74
  cloudCutoff, 0x78 cloudColor, 0x7c cloudOffset, 0x90 saturation, 0x94
  gameTime. (0x54 is setViewport's.)
* `setCustomSunDirection` 0x140204560: the vector only (the flag is
  `SunAnimator::enableCustomSunDirection`'s). `getLDRColor` 0x140202a70,
  `getLDRScale` 0x140202bb0: HDR on → as is / 1; else by the largest
  channel m: m > 1 → c·(1/m) ("Converting color: …") / m, else c / 1.
* `RaceManager::initLighting` 0x14013a3d0 (first in `initOffline`): with
  race.ini `[LIGHTING]`: SUN_ANGLE, TIME_MULT (≥ 1, else 1), CLOUD_SPEED →
  `new SunAnimator(sim, SUN_ANGLE, timeMult, CLOUD_SPEED)` as a game
  object; `lightingSettings.angle = SUN_ANGLE`; update.
* `TrackAvatar::TrackAvatar` (0x1401c5250): `getDataFolder() +
  "/data/lighting.ini"` when it opens: `[LIGHTING] SUN_PITCH_ANGLE` →
  pitchAngle, `SUN_HEADING_ANGLE` → headingAngle; update. (Magione: 35,
  240.)
* `SunAnimator` (0x88: baseAngle 0x58, cloudSpeed 0x5c, timeMult 0x60 = 1,
  timePassed 0x64, velocityMultiplier 0x68 = TIME_MULT, startTime 0x70,
  skybox 0x78, sim 0x80) — `update(dt)` 0x1401adc10, nothing while
  `sim->pauseMenu` is visible (0x1401adc35: Sim +0x110 → Control +0x150 —
  the in-race PauseMenu; the ESCMenu shown after loading does **not**
  stop it: measured 2026-11-23, the original's angle had moved 0.0442°,
  ~10 s, by a shot 4 s after TIME TO INIT with the ESC menu up — the first
  frame's dt holds the load); outside a replay: `timePassed = dt + timePassed`;
  `cloudOffset = ((timePassed·0.0044)·vel)·cloudSpeed` (0x3b902de0);
  `angle = clamp(((timePassed·0.0044)·vel) + baseAngle)`: above 80 → 80,
  below −80 or a NaN → −80; `gameTime = (dt·timeMult)·1000 + gameTime`;
  `SkyBox::updateCloudsAnimation` (not ported); update. The ctor's
  gameTime from two of the game's clocks — which, not read.
  `getSunDirection(a, b, c)` 0x1401adad0 (for `setSunDirection`, the
  custom direction): not ported.

* **`WeatherGenerator::loadPreset(path, graphics, mult)`** 0x140227260
  (read 2026-11-23, `ghidra_projects/decomp/weathergen.c`): INIReader on
  the weather's weather.ini; not ready → "ERROR: Could not open: %S",
  fogLinear = 1, false. Else, unconditionally: cloudColor = `[CLOUDS]
  COLOR · mult`, cloudCover = `[CLOUDS] COVER`, cloudCutoff = `[CLOUDS]
  CUTOFF`, fogColor = `getFloat3([FOG] COLOR)` · mult per channel,
  fogBlend = `[FOG] BLEND`, fogLinear = `[FOG] DISTANCE` (0 → 1);
  updateLightingSetttings; true. The caller is WeatherManager (acs.md,
  "The weather"), with mult = the weather's colorCurves.ini HDR_OFF_MULT.
* `lightingSettings.lightColor` (+0xc) is not in cbLighting (0x20 is the
  sun interpolated from sunLow/sunHigh): it reaches no shader. The
  original's at a shot was (1, 0.97, 0.92) · 0.598974228 — something
  scales it; who, not found (FindOperand on 0x3f7851ec: only the ctor).

Ported: `GraphicsManager` (render), `app/sun_animator.h`,
`render/weather_generator.h`; the session calls `initLighting`, the
track's lighting.ini, the weather, and the animator each frame.

Measured 2026-11-23 (tools/ac_camera_probe dumps the original's
lightingSettings at a shot; `captures/camshot3`): before the weather, every
colour, the fog, the clouds and sunAngleGamma were ours alone (the
colorCurves.ini of system/cfg, not the weather's); with it all equal but
lightColor (above), the sun angle (the animator's time: 0.02° apart) and
gameTime/cloudOffset (the animator's clock — the ctor's gameTime is not
read). **What the frame shows**: ksPerPixel multiplies the sun by a
shadow factor it samples from the shadow maps (`sample_compare` on t0–t2
through cbShadowMaps); with no shadow pass the factor is 0 — ambient only.
The shadow pass comes next.

### The shadow maps — `CameraShadowMapped` (acs.pdb 0x2a0), read 2026-11-23 (`ghidra_projects/decomp/shadows.c`, `.asm`)

Fields: `Camera` 0x0; `shadowMapSettings` (vector of `ShadowMapSettings`
{nearSplit, farSplit, height}) 0x210; `shadowBias` 0x228; `shadowRT`
(vector of RenderTarget*) 0x230; `shadowMatrices` (vector of mat44f)
0x248; `stableShadowMatrix` 0x260.

* **ctor** 0x14020bdd0: `Camera(name, graphics)`; shadowBias 2e-6 then
  **0.003**; `shadowRT` resized to 3 (nulls), `shadowMatrices` to 3,
  `shadowMapSettings` to 4; each shadow RT = `new RenderTarget(graphics,
  eR32F, size, size, false, true, 1)` — size = `videoSettings.
  shadowMapSize` (+0x34 of VideoSettings), with a depth buffer; the
  settings {0, 1.8 (0x3fe66666)}, {1.8, 20 (0x41a00000)}, {20, 180
  (0x43340000)}, {180, 500 (0x43fa0000)} (heights 0); `setShadowMapBias(
  bias·1.8·0.001, bias·19.2 (0x4191999a)·0.001, bias·160 (0x43200000)·
  0.001)` (0.001 = 0x3a83126f); `system/cfg/lighting.ini` `[LIGHT]` →
  every setting's `height = [LIGHT] LIGHT_HEIGHT`.
* `GraphicsManager::setShadowMapBias(a, b, c)` 0x140204a40: shadowMapSize
  < 2040 → each ×2; < 1020 → ×2 again; cbShadowMap 0xc0 ← (a, b, c).
* `setShadowMapsSplits(s0, s1, s2, s3)` 0x14020d5f0: the settings {0, s0},
  {s0, s1}, {s1, s2}, {s2, s3}; `setShadowMapBias(bias·s0·0.001,
  (s1 − s0)·bias·0.001, (s2 − s1)·bias·0.001)` (who calls it: not read).
* `render(root, dt)` 0x14020cec0: `shadowMapPass` (vtable +0x28), the
  screen's targets back, `renderPass` (vtable +0x30).
* `shadowMapPass(root, dt)` 0x14020d6a0: depth normal, blend opaque; a
  `MaterialFilterSM`; a `CameraMeshFilter(camera, Shadowgen,
  (int)maxLayer)`; for i = 0..2: `beginShadowMapPass(i, ctx, <a matrix of
  the camera's — which, in the disassembly>)`, pvs `Shadows` around
  `root->render`, targets null, `setShadowMapTexture(i, shadowRT[i])`,
  `setShadowMapMatrix(i, shadowMatrices[i])`.
* `beginShadowMapPass(i, ctx, m)` 0x14020c4f0: cull back, depth normal;
  the light direction (graphics lightingSettings.lightDirection,
  normalised); `createShadowMapMatrix(m, a + settings[i].nearSplit, a +
  settings[i].farSplit, dir, settings[i].height, view, proj)` (a: a float
  of the camera's, to read); setProjectionMatrix(proj), setViewMatrix(view);
  `shadowMatrices[i] = XMMatrixMultiply(view, proj)`; the camera's frustum
  ← it; `setShadowMapTexture(i, null)`; `kglSetRenderTargets(null,
  shadowRT[i]'s depth (+0x20))`; viewport over the RT; clear its depth to 1.
* `createShadowMapMatrix(m, near, far, dir, height, view, proj)`
  0x14020c790 (from the disassembly): stableShadowMatrix = m; pos = row 4;
  a perspective — `aspect = (float)width / (float)height` of the video,
  `f = 1/tanf((fov·k)·0.5)`, M11 = f/aspect, M22 = f, `dz = 1/(near −
  far)`, M33 = dz·far, M34 = −1, M43 = (near·far)·dz; the camera's look-at
  `createLookAt(pos, −row3 + pos, row2)`; `BoundingFrustum(
  XMMatrixMultiply(lookAt, persp))` and its `getCorners`. The light: `up =
  row3 − (row3·dir)·dir` (dot `(r.x·d.x + r.y·d.y) + r.z·d.z`), (1, 0, 0)
  when its squared length is 0 or a NaN, normalised; **view =
  createLookAt(pos, pos + dir, up)**. Each corner through the view
  (`((c.x·V1k + c.y·V2k) + c.z·V3k) + V4k`); min x/y start at 9999999
  (0x4b18967f) / 999999 (0x497423f0), max at their negatives (JNC / JBE;
  z's min and max are tracked and unused). **proj** zero but M11 = 2 /
  (maxX − minX), M22 = 2 / (maxY − minY), M33 = −0.001 (0xba83126f), M41 =
  (maxX + minX)/(minX − maxX), M42 likewise, M43 = 0.5, M44 = 1. **`height`
  is not used.**
* `beginShadowMapPass` reads the camera's `matrix` (+0xc, passed by
  shadowMapPass) and `nearPlane` (+0x70): near/far = nearPlane + the
  split's. `setShadowMapsSplits`'s callers are the camera modes
  (CameraModeStart::updateCar, CameraCarManager::update, the drivable,
  on-board, track cameras): without one the ctor's splits stand.
* `GraphicsManager::setShadowMapMatrix(i, m)` 0x140204af0: mᵀ into
  cbShadowMap at 0x00 / 0x40 / 0x80 (i 0, 1, else). `setShadowMapTexture(i,
  rt)` 0x140204bf0: rt → `kglSetTextureRT(6 + i, rt->kidDepth)` and
  cbShadowMap 0xcc = 1/(float)width, return; null → `kglSetTexture(6 + i,
  null)`.
* `BoundingFrustum::getCorners` 0x140228ac0: the NDC corners (−1,−1,0),
  (1,−1,0), (1,1,0), (−1,1,0), the same at z 1, through invViewProj as
  `((M2k·y + M1k·x) + M3k·z) + M4k` (±1 multiplies exact), times 1/w.
* `Shader::useNullPS` (0x94) is written (Shader's ctor, MaterialFilterSM)
  and **read nowhere** (FindOperand `byte ptr […+ 0x94]`).

**Ported** (2026-11-23): `render/shadow_maps.h` (ShadowMaps,
MaterialFilterSM), `getCorners`, the three GraphicsManager setters,
`createLookAt` moved to `core/transform.h`. The session draws the shadow
maps before the main pass; the sun now lights the track and the
buildings' shadows fall across the pit lane. Not checked against acs.exe
bit for bit (the oracle cannot call createShadowMapMatrix: it uses
MSVCP120's `_Orphan_all`, not filled by ode_oracle).
* `MaterialFilterSM(graphics)` 0x140229840: shaders `ksShadowGen`
  (smNormal, `useNullPS = true`), `ksShadowGenAT` (smAlphaTested),
  `ksShadowGenSKIN` (smSkinned, `useNullPS`). `apply(material, ctx)`
  0x140229a00: the material's shader's ilType 1 → smSkinned; blend opaque
  (0xa0 = 0) → smNormal; else the first resource at slot 0 bound as a
  texture, smAlphaTested; setShader; blend opaque; an alpha material's
  CBuffer at slot 4 committed; cull none when `doubleFaceShadow` (0xa8),
  else back.

### The sky — `SkyBox` (acs.pdb 0x80), `ShapeBuilder`, read 2026-11-23 (`ghidra_projects/decomp/skybox.c`, `hemisphere.c`, `spherepos.asm`)

Fields: `mesh` 0x8, `graphics` 0x10, `commonBoundingSphere` 0x18,
`cloudsShader` 0x28, `cubemapSkyShader` 0x30, `skyboxGain` 0x38,
`settings` (CloudSettings: width, height, radius, baseSpeedMult,
numberOfClouds) 0x3c, `cloudTextures` 0x50, `clouds` 0x68.

* `SkyBox(graphics)` 0x14021c790: gain 1; settings {4, 2, 4, 0.01, 100};
  `mesh = ShapeBuilder::buildHemiSphere(10, 12, "SkyBox")`; `make_shared<
  Material>("SKYBOX MATERIAL")`, `setShader("ksSky")`, depth mode 2 (off),
  blend 0; the mesh's noCull (0xe3) 1; `GraphicsManager::compile(mesh)`
  (0x1402026e0: the node's compile, vtable +0x10, with a CompileContext);
  cfg/race.ini `[WEATHER] NAME` → `updateCloudsGeneration` (not read);
  shaders ksClouds, ksSkyCubemap; system/cfg/graphics.ini `[DX11]
  SKYBOX_REFLECTION_GAIN` → gain (1.5 in the install).
* `render(ctx)` 0x14021d0d0: camera not `isCubeMapCamera` → `mesh->render`;
  a cube-map camera: the lighting's colours (ambient, horizon, lightColor,
  sky) × gain, the material's shader swapped for ksSkyCubemap,
  `updateLightingSetttings`, the mesh, everything restored and updated
  again. Then `renderClouds` (0x14021d4b0, not read).
* `ShapeBuilder::buildHemiSphere(radius, n, name)` 0x1402267d0: a Mesh
  "HemiSphere"; `h = (1/n)·360`, `v = (1/n)·180`; for i = −1..n−1, j =
  −1..n/2−1: four vertices `getSpherePos(i·h, j·v)`, `((i+1)·h, j·v)`,
  `((i+1)·h, (j+1)·v)`, `(i·h, (j+1)·v)` (position ·radius, normal the
  point); their uv `(asinf(n.y)·(1/π) + 0.5, (atan2f(n.z, n.x)·(1/π) +
  1)·0.5)`; a seam fix (a |Δuv.y| above 0.1 between vertices 3–4 or 1–2
  from the end → uv.y of 2 and 3 minus 1) and a pole fix (uv.x of 1 and 2
  within 0.001 of 1 → their uv.y = (uv.y[4] + uv.y[3])·0.5);
  `addQuadIndicesToMesh(4q, 4q+1, 4q+2, 4q+3)` (0x1402264d0: a, c, b, a,
  d, c).
* `getSpherePos(a, b)` 0x140226e90: (0, 0, −1) through `createFromAxisAngle(
  (0,1,0), a·k)` (zeros multiplied), axis = p × (0, −1, 0), through
  `createFromAxisAngle(axis, −(b·k))`, normalised (`(y² + x²) + z²`, 0 or a
  NaN skips), each component `floorf(c·1000)·0.001` (the inlined floorf:
  CVTTSS2SI, the sign-bit correction, the value kept when exact or out of
  range).
* The ksSky vertex shader places the dome at `pos + cbCamera[12]` — the
  camera position **setViewMatrix(view, camera)** writes (0xc0; with near
  0xd0, far 0xd4, fov 0xd8). Ours did not pass the camera: fixed
  (renderCamera passes it), and setViewMatrix's inverse is now
  XMMatrixInverse(XMMatrixMultiply(view, proj)) — the stand-in cofactor
  inverse is gone. The pixel shader colours by direction from cbLighting.

Ported: `render/shape_builder.h`, `render/sky_box.h`; the session draws the
sky in renderPass's sky step, and the clouds (below).

**The clouds** (read 2026-11-23, `ghidra_projects/decomp/clouds.c`,
`clouds.asm`; `CloudBillboard` 0x38: `theta_rad` 0x0, `phi_rad` 0x4,
`radius_mt` 0x8, `speedMult` 0xc, `texture` 0x10; `CloudSettings` 0x14:
`cloudWidth`, `cloudHeight`, `cloudRadius`, `baseSpeedMult`,
`numberOfClouds`).

* `updateCloudsGeneration(name)` 0x14021db00: "Update Clouds Generation to
  %ls"; clouds and cloudTextures cleared; `content/weather/<name>/
  weather.ini` with a `[CLOUDS]` section → HEIGHT, WIDTH, RADIUS,
  `numberOfClouds = (int)(NUMBER · ((float)worldDetail · 0.2))`
  (0x1404ada48, CVTTSS2SI), BASE_SPEED_MULT; every file of
  `content/texture/clouds/*.dds` (Path::getFiles: `_wfindfirst`, folders
  skipped) through the store. Per cloud i, K = 3.05185e-5 (0x1404a6860),
  D = 0.017453 (0x1414196dc), each line in the instructions' order:
  `phi = ((((rand·K) − 0.5)·10 + 360/(float)n)·D)·(float)i`; `r2 =
  rand·K`; i + 1; `theta = (((rand·K − 0.5)·5 + 15)·D)·(float)((i+1) % 5)
  + ((r2 − 0.5)·30 + 20)·D`; `radius = (1 − cosf(theta))·4 +
  cloudRadius`; speed 0 when baseSpeedMult is 0, else `(rand·K)·
  baseSpeedMult` clamped (> 1 → 1, < 0.0005 → 0.0005); texture
  `cloudTextures[(uint64)((float)count·(rand·K))]` — no bounds check
  (rand 32767 reads one past the end; ours clamps). Then
  commonBoundingSphere: centre (width/2, height/2, 0), radius the larger
  half. Called by the SkyBox ctor (in Sim::Sim right after `srand`,
  0x140194529, from Documents' race.ini [WEATHER] NAME) and by
  Sim::applyCustomWeather (initOffline, after the cars): log.txt shows the
  line twice. So the main thread's rand passes through 5 draws a cloud
  (4 when baseSpeedMult is 0) twice.
* `updateCloudsAnimation(dt)` 0x14021dad0: `phi = dt·speedMult + phi`;
  SunAnimator::update passes `(dt·velocity)·timeMult` (0x1401add01).
* `renderClouds(ctx)` 0x14021d4b0: with clouds, cull front, depth off,
  alpha blend; per cloud, from `ctx->camera->matrix`: `s = r·sinf(θ)`;
  position = camera + `(cosf(φ)·s, cosf(θ)·r, −(sinf(φ)·s))`; f = position
  − camera normalised by `1/√((y² + x²) + z²)` (UCOMISS/JZ: 0 or NaN
  skips); a = f × (0, −1, 0) with the zeros multiplied (`(fy·0 − fz·−1,
  fz·0 − fx·0, fx·−1 − fy·0)`), normalised the same way; all three 0 →
  `(fy − fz·0, fz·0 − fx, fx·0 − fy·0)`; b = a × f; c = b × f, each
  normalised; the matrix the camera's with rows c, b, −f and the position;
  commonBoundingSphere's centre = the position; the camera's frustum
  intersects it → world matrix, texture 0, `gl.begin(eQuads,
  cloudsShader)`, `color4f(0, −1, 0, 0)`, the quad (∓w/2, ∓h/2, 0) with
  uvs (0,1) (1,1) (1,0) (0,0); end. Nothing restored after.

Ported whole (`render/sky_box.h`; `PassCamera::matrix` added for it).
Measured (`captures/camshot7`): the original's SkyBox read by
tools/ac_camera_probe (`# cloud`, `# cloudTexture`, `# cloudSettings`):
40 clouds (NUMBER 40 at WORLD_DETAIL 5), the textures in name order (ours
sorts by name: the same). Its clouds come from rand seeded by the clock,
so a frame compares only with them: `openasetto --clouds <camera.txt>`
puts the original's in place (φ taken back by speed · the animation time
read from the dump's sun angle). With them, at the same physics step: the
paint 0.33/255 (was 4.6), the rear deck 1.18 (was 5.0) — the reflections'
tint was the clouds.

The cube-map branch (read 2026-11-23 from the decompilation): the whole
`lightingSettings` is kept (the decompilation's 8-byte copies cover the
`.x` of lightColor, horizonHigh, skyHigh, sunHigh and fogColor too) and
restored; scaled are ambientHigh, ambientLow, horizonHigh, horizonLow,
lightColor, skyLow, skyHigh (gain · component); sunLow/sunHigh are not.
The mesh's material shader (+0x20) is swapped, not the material.

## Cube maps — `CubeMap`, `CubeMapRenderer`, `Camera::render` (read 2026-11-23; `ghidra_projects/decomp/cubemap.c`, `cubemap_users.c`, `cubemap_ctor.asm`)

**`CubeMap`** (0x10: vtable, `void* kid` 0x8 — a KGLCubeMap): ctor(size,
format, mips) 0x14022b400 = `kglCreateCubeMap`; dtor 0x14022b440
`kglDestroyCubeMap`; `apply(slot)` 0x14022b480 `kglSetTextureCubeMap`;
`beginFace(face)` 0x14022b490 `kglCubeMapBeginFace`; `endFace` 0x14022b4a0
folded into a bare RET (Ghidra names it `_Wrap_alloc::destroy`);
`generateMips(level)` 0x14022b4b0 `kglCubeMapGenerateMips`.

**`CubeMapRenderer`** (0x3e0): `facesPerFrame` 0x8, `evOnRenderBegin`
0x10, `evOnRenderEnd` 0x28 (Event<int>), `graphics` 0x40, `cameraMatrix[6]`
0x48, `camera` (a Camera) 0x1c8, `currentFace` 0x3d8.

* ctor 0x14021e650: the six matrices zeroed, set to the identity, then rows
  1–3 written (row 3 = the negated view direction, row 1 = normalize(up ×
  row 3) with the length folded to `SQRTSS(1)`), the translation row 0:

  | face | row 1 | row 2 | row 3 |
  |---|---|---|---|
  | 0 | (0, 0, −1) | (0, 1, 0) | (1, −0, −0) |
  | 1 | (0, 0, 1) | (0, 1, 0) | (−1, −0, −0) |
  | 2 | (−1, 0, 0) | (0, 0, −1) | (−0, −1, −0) |
  | 3 | (−1, 0, 0) | (0, 0, 1) | (−0, 1, −0) |
  | 4 | (−1, 0, 0) | (0, 1, 0) | (−0, −0, −1) |
  | 5 | (1, −0, −0) | (0, 1, 0) | (−0, −0, 1) |

  The view looks along −row 3, so face 0 looks down −X and face 1 down +X
  (D3D's +X/−X slices swapped; Y and Z faces as D3D's) — the world is
  right-handed, the cube's slice order left-handed; whatever the shaders
  do with that is theirs. Then `Camera(L"CUBEMAP_RENDERER_CAMERA",
  graphics)`, `isCubeMapCamera = true` (+0x38c), fov 90 (0x42b40000),
  near 0.01 (0x3c23d70a), far 350 (0x43af0000), aspectRatio 1
  (0x3f800000); facesPerFrame 6, currentFace 0. The rest is Camera's ctor:
  clear mode colour and depth, colour (0, 0, 0, 1), depth 1, maxLayer 5,
  lodMultiplier 1.
* `render(cubeMap, root, sceneCamera)` 0x14021edb0: facesPerFrame > 0 →
  evOnRenderBegin(0); `overrideNoMS = true`; sampler PS 0 =
  `samplerLinearSimple`; `clearTextureSlot(10)`; `currentCubeMap = null`;
  facesPerFrame times: `beginFace(currentFace)`, the camera's matrix =
  `cameraMatrix[currentFace]` with M41..M43 from the scene camera's matrix,
  its skyBox the scene camera's, **`Camera::render(root, 0)`** (vtable
  +8), `endFace`, currentFace + 1 (0 after 5); `GPUProfiler::triggerQuery(
  "CUBEMAP")`; `kglSetRenderTargets(null, null)`; `generateMips(−1)`;
  `apply(10)`; `currentCubeMap = cubeMap`; sampler PS 0 = `samplerAniso`;
  the query again; `overrideNoMS = false`; facesPerFrame > 0 →
  evOnRenderEnd(0). With facesPerFrame 0 nothing is drawn, but the cube
  still gets its mips and goes to slot 10 every frame.
* `setCameraNearFarPlanes(near, far)` 0x14021f110: the camera's planes.

**`Camera::render(root, dt)`** 0x14020f160 (Camera's vtable 0x1404eb6a0
slot +8): a CameraMeshFilter(Opaque, (int)maxLayer), a MaterialFilter, a
RenderContext {graphics, filters, camera}; `renderCamera`; the clear by
clearMode; with a skyBox: world identity, depth off, pvs
begin(Classic, none, none), `SkyBox::render`, end, depth normal; pvs
begin(Classic, none, none), `root->render` (vtable +0x18), end. No depth
or cull mode set first, no transparent pass, no shadow maps, no cube map.

**Who calls it**: `CameraForward::render(blurred, unblurred, root, dt)`
0x14021fc40 — after the shadow-map pass (vtable +0x28, query
"SHADOW_MAP"), `CubeMapRenderer::render(cubeMapRenderer, cubeMap,
blurred, this)` when `blurred` is not null; then the screen's targets (or
HDR::begin), `beginMainRenderPass`, renderPass (or renderBlurred),
`endMainRenderPass`, slots 5 and 3 cleared. `Sim::renderScene`
0x14019e570 passes `blurredNode`, `unblurredNode`, `rootNode`. Also
`CameraForwardYebis::render`, the stereo cameras, `Sim::initStaticCubemap`
(acs.md). `CameraForward`'s ctor builds its `CubeMapRenderer` and
`setCubemapSize(512)`; `setCubemapSize(size)` 0x1402201b0 deletes the old
cube and makes `CubeMap(size, 1, 7)`.

**PvsProcessor::doRenderCalls** binds the cube with
`kglSetTextureCubeMap(cubeMap->kid, 10)` when begin got one (and the
materials' own slot-10 textures are then skipped).

Ported: `render/cube_map.h`, `render/cube_map_renderer.h`,
`render::renderSimple` (camera_pass.h), the slot in `PvsProcessor`, the
SkyBox branch; `Camera` moved from gfx to `render/camera.h`. Not ported:
the GPU profiler's queries.

Measured (2026-11-23, `captures/scene_pp_off/`, video.ini SIZE 512,
FACES_PER_FRAME 0, FARPLANE 500): our log's `LOADING MODEL
content/objects3D/cubemap_model.kn5` / `VERSION=5` / `Loading 6 textures`
equal the original's, in the same place (between Sim::Sim and TIME TO
INIT). The car's paint now reflects the static cube (sky above, the
model's grass and trees below), as in the original's frames. From the
original's own camera (tools/ac_camera_probe, `captures/camshot`) the
reflections land where the original's do. The highlights first looked
sharper: they are the sun term, and the lighting was not the weather's;
with the weather ported they match (01-running-the-original.md, "The
scene camera of a shot").

### `PvsProcessor` (acs.pdb 0x9f030) — read 2026-11-23

`rc` 0x0, `renderMode` 0x8 (`Classic` 0, `Default` 1, `Shadows` 2),
`shadowMaps` 0x10, `cubeMap` 0x18, `meshCount` 0x20, then arrays of 4096:
`meshPtrs` 0x28, `flags` (u16) 0x8028, `layers` 0xa028, `bounds` 0xe028,
`lodIns` 0x1e028, `lodOuts` 0x22028, `inPvs` 0x26028, `drawCalls`
(`DrawCall` 0x78: shader, material, blend, cull, depth, vb, ib,
indexCount, hasMatrix, worldMatrix) 0x27028, `drawCallCount` 0x9f028.
Made by `GraphicsManager`'s ctor (`operator new(0x9f030)`). Decompilation
`ghidra_projects/decomp/pvs.c`.

**Nothing in 1.16.4 feeds it.** `submitMesh` is in the type but has no
symbol, and no instruction anywhere writes `meshPtrs`, `flags` or `inPvs`
other than the processor's own stages (FindOperand over the binary for
`0x8028]`, `0x26028]`, `*0x8 + 0x28]`: only `doExclusion`,
`doDistanceAndLod`, `doFrustumCulling`, `doRenderClassic`,
`prepareDrawCallsDefault`). `begin` zeroes `meshCount`, so `end` works on
nothing: every pass draws through `Node::render` / `Mesh::render` and
`CameraMeshFilter`. The rest, for completeness:

* `begin(rc, mode, shadowMaps, cubeMap)` 0x14022a8c0; `end` 0x14022b120:
  `doExclusion`, `doDistanceAndLod`, `doFrustumCulling`; `Default` →
  `prepareDrawCallsDefault` + `doRenderCalls`; `Classic`, `Shadows` →
  `doRenderClassic`.
* `doExclusion` 0x14022aae0: `inPvs` = layer ≤ `meshFilter->maxLayer`
  (+0xc), Shadowgen only with flag 0x2, flag 0x4 only in passes 1–2, no
  0x4 not in Transparent, flag 0x8 unless Shadowgen — the flags read as
  cast shadows / transparent / visible.
* `doDistanceAndLod` 0x14022a970: flag 0x10 skips it (and the frustum);
  `f = fov·0.0125` clamped (a NaN → 1, unlike `isVisible`), **no
  lodMultiplier**; the stored centre; out below lodIN² or above
  max(lodOUT, radius)².
* `doFrustumCulling` 0x14022abc0: `inPvs = camera->frustum.intersect(the
  stored sphere)`.
* `doRenderClassic` 0x14022afe0: material filter; with a parent, world =
  parent's `matrixWS`; VB, IB, commit, draw.
* `prepareDrawCallsDefault` 0x14022b1c0: a call per mesh in; cull = the
  material's, or 1 when `overrideNoMS` and the material's is 0; the
  parent's `matrixWS` transposed.
* `compareDrawCalls` 0x14022a8e0: shader, material, blend, cull, depth,
  vb, ib, then matrix-less first. `doRenderCalls` 0x14022ac80: sort;
  cbCamera, cbLighting, cbShadowMap touched and committed; shadow maps at
  slots 6..; cube map at 10; per call only what changed (shader; the
  material's textures except over those slots, and its CBuffers; blend,
  cull, depth; vb, ib); a matrix into cbPerObject; `kglDrawIndexed`.

Ported whole as `render/pvs_processor.h` (`submit` standing in for the
absent `submitMesh`); `doDistanceAndLod` from the decompilation only.

`CameraShadowMapped::render` (0x14020cec0) is shadow pass, screen targets,
main pass. `shadowMapPass` (0x14020d6a0): depth and blend modes, a
`MaterialFilterSM`, the root rendered through `PvsProcessor` into each
split; `beginShadowMapPass` (0x14020c4f0: cull, depth, projection and view
from the split's matrix), `createShadowMapMatrix` (0x14020c790: look-at
from the sun, the split's frustum corners), `setShadowMapsSplits`
(0x14020d5f0).

The node tree: `Node::render` (0x14020e510) sets the world matrix and
renders each child (vtable +0x18); `Node::visit` (0x14020e610);
`Mesh::render` (vtable; VB, IB, `commitShaderChanges`, the draw);
`SkinnedMesh::render` alike with the bones; `Material::apply`
(0x14020a6e0: blend, cull, depth, textures, shader, `CBuffer::commit`).

### `Material` (acs.pdb 0xb0) — read 2026-11-22

Fields: `name` 0x0, `shader` 0x20, `doubleFace` 0x28, `wireFrame` 0x29,
`graphics` 0x30, `vars` 0x38 (`MaterialVar*`), `resources` 0x50
(`MaterialResource` 0x50 bytes: `slot` 0x0, `texture` 0x8, `name` 0x30),
`cBuffers` 0x68 (`CBuffer`, 0x28 each), `shaderVars` 0x80
(`ShaderVariable*`), `guid` 0x98, `depthMode` 0x9c, `blendMode` 0xa0,
`cullMode` 0xa4, `doubleFaceShadow` 0xa8; static `guidCount`.
`MaterialVar` (0x90): `name`, `fValue` 0x20, `fValue2` 0x24, `fValue3`
0x2c, `fValue4` 0x38, `mValue` 0x48, `var` 0x88.

* Constructor (0x140209970): no shader, depth normal, `eOpaque`,
  `eCullFront`, `doubleFace` false, `guid = guidCount++`. The copy
  constructor (0x140209a40) takes the name, blend mode, double face, the
  shader by name (`GraphicsManager::getShader`), then `createCBuffers`,
  `initShaderVars(true)`, the resources, each var's values
  (`MaterialVar::copyValues`), a new guid, depth mode, `doubleFaceShadow`.
* `setShader(name)` (0x14020b700): the shader by name; when it changed and
  exists, `createCBuffers` and `initShaderVars`.
* `createCBuffers` (0x14020a940): one `CBuffer` per shader constant buffer
  — `CBuffer::init(size, slot)` from the shader's list.
* `initShaderVars(keep)` (0x14020ac30): for each shader variable, the
  material's CBuffer with the variable's buffer slot ("ERROR:
  Material::getBufferFromSlot, Buffer not found! slot:%d" otherwise), a
  `ShaderVariable(name, buffer, offset, size)` on it (`shaderVars`) and a
  `MaterialVar` over that (`vars`); with `keep` the old vars' values copied
  by name. Then the resources from the shader's (name, slot) list; with
  `keep`, every old resource is visited and one with **the same name or
  the same slot** gives its Texture (`kid`, `fileName`) — the last such
  wins (0x14020b14b).
* `apply(ctx)` (0x14020a6e0): blend mode, cull mode; **in the opaque pass
  only** the depth mode; `doubleFace` → cull none; each resource's texture
  at its slot (`GraphicsManager::setTexture`); the shader; every CBuffer
  committed.

### `Node::render`, `Mesh::render`

* `Node::render(ctx)` (0x14020e510): `setWorldMatrix(matrixWS)`, then each
  child whose active byte (+0xd8) is set, through its vtable +0x18.
  `Node::getWorldMatrix` (0x14020e190): `matrix` times the parent's world
  matrix (XMMatrixMultiply, the parent's vtable +0x40) — the cached
  `matrixWS` is what render uses (who refreshes it: not read).
* `Mesh::render(ctx)` (0x1402261a0): needs an IB, a VB and `isRenderable`;
  the mesh filter (vtable +8) may skip it; the material filter (vtable +8)
  applies the material; VB, IB, `commitShaderChanges`, the indexed draw.

### More of the scene graph (read 2026-11-22)

* `WorldMatrixTraverser::traverse` (0x14021abf0; called from
  `Sim::renderScene` 0x14019e5d7): an active node that needs a world matrix
  or has children gets `matrixWS = matrix` (no parent) or
  XMMatrixMultiply(matrix, parent's matrixWS) (CALL 0x140056cf0 at
  0x14021ac79), then its children. **`XMMatrixMultiply`'s grouping**
  (0x140056cf0, disassembly): per row the four packed products summed as
  `(x0·b0 + x2·b2) + (x1·b1 + x3·b3)` — not left to right; `core::mulXM`
  (`core::mul` sums left to right and stays where its callers were
  checked). `Node(name)` sets `needsMatrixWS` 1 (0x14020dc41),
  `Mesh(name)` 0 (0x140225c91): a mesh draws under its parent's world
  matrix (kn5 meshes have no matrix of their own).
* `Mesh::compile` (0x140225f00): warnings for a recompile (which zeroes
  the radius, 0x140225f51), no vertices, a null material, more than
  0xfffa vertices; `VertexBuffer<MeshVertex>` and `IndexBuffer` from the
  vectors; a radius of 0 → `updateBoundingSphere` (0x140226280: the
  centroid, the radius the largest (dy² + dx²) + dz², SQRTSS unless 0);
  the compiled counts. `Mesh::render` ends with `setVB`, `setIB`
  (0x140204cf0, 0x140204650: kglSet*Buffer), `commitShaderChanges`,
  `drawPrimitive(count, 0, 0, vertices)` (0x1402027f0: kglDrawIndexed and
  the stats).
* `MaterialFilter::apply` (0x140219d90) applies a material only when it
  differs from the last; `resetMaterialCache` (0x140219dd0).
  `CameraMeshFilter::isVisible(renderable, world)` (0x140219af0): the
  layer, the pass (Shadowgen only casters; transparent meshes only in
  Transparent and Shadowgen; opaque ones not in Transparent), `isVisible`
  outside Shadowgen, then unless `noCull` the LOD by distance (fov ·
  0.0125 (0x3c4ccccd) clamped to [0, 1], times `lodMultiplier`; against
  lodIN² and max(lodOUT, radius)²; the sphere transformed by the world
  matrix unless `isStatic`) and `BoundingFrustum::intersect`.
* `MaterialVar::set` (0x14005d880) writes the value of the variable's
  type. KN5IO stores each property into the four value fields and calls
  it; a texture mapping's resource is found by name
  (`getResourceIndex` 0x14020aa40, −1 when none) and its texture resolved
  as in "Texture mappings" above.
* **"Buffer not found" — solved (2026-11-22).** The original's log.txt
  never prints `Material::getBufferFromSlot, Buffer not found!`
  (captures/scene_pp_off, 52 models). The first reading of
  `Shader::reflectVars` had a variable for every constant buffer, system
  ones included, so ours printed it for every system variable and fell
  back to writing into the system buffer. The binary makes **no variable
  for a system buffer** (above); with that, ours prints none either
  (lotus_elise_sc, magione), and no material writes into a system buffer.
  It mattered once `MaterialVar`'s ctor wrote its zero (next item): the
  fallback zeroed the camera/lighting buffers and the car drew black.
* `MaterialVar(var)` 0x140209c60: the variable's name; every value 0,
  **`mValue` too** (not the identity); then `ShaderVariable::set` of the
  type's value — the zero is written into the material's buffer. `set`
  0x14005d880, `setFloat` 0x14005d8d0, `setFloat3` 0x1400e03c0 (assign,
  then `set`), `getFloat3` 0x1400ddff0, `copyValues` 0x14020a850 (all five
  values, then `set`). In `initShaderVars(keep)` **every** old var of the
  same name is `copyValues`d — no break, the last wins.
* `Material(const Material*)` 0x140209a40: name, blend mode, doubleFace;
  `getShader(other's shader name)` — when it differs, `createCBuffers`,
  `initShaderVars(true)`; resources copied; `vars[i].copyValues(other's
  vars[i])` by index; `guid = guidCount++`; depth mode,
  doubleFaceShadow. `setTexture(resource, Texture)` 0x14020b740: the first
  resource of that name gets kid and fileName, none → "ERROR:
  Material::setTexture CANT FIND Resource %S for shader %S". `setVar`
  0x14020b870 (vec3f → fValue3), 0x14020b910 (vec4f → fValue4),
  0x14020b9b0 (float → fValue), each then `set`; no var: nothing.
  `resetVars` 0x14020b540: each var's name emptied, the list cleared (the
  vars leak).
* `Node(name)` 0x14020db10: active, identity `matrix` and `matrixWS`,
  `isWSIdentity` 0, `priority` 0, `needsMatrixWS` 1. `Node(const Node&)`
  0x14020d9c0: name, isActive, matrix, isWSIdentity, matrixWS, priority,
  needsMatrixWS — no children, no parent. `compile` 0x14020ddd0: each
  child's (vtable +0x10). `removeChild` 0x14020e4a0: erased (order kept),
  parent null. `findChildrenByName` 0x14020df50: this when the name equals,
  then every child's. `findChildrenByPrefix` 0x14020e050: this when
  `wcsstr(name, prefix) == name`, then every child's. `getWorldMatrix`
  0x14020e190: `matrix`, with a parent `XMMatrixMultiply(matrix,
  parent->getWorldMatrix())` — walks up, does not read `matrixWS`.
  `localToWorld` 0x14020e230: `transform(p, getWorldMatrix(), false)`.
  `worldToLocal` 0x14020e730 / `worldToLocalNormal` 0x14020e8d0: `i =
  XMMatrixInverse(world)`, `((y·i2k + x·i1k) + z·i3k) (+ i4k)`. `visit`
  0x14020e610: `onVisit(this)` true → each child's visit, then
  `onPostVisit(this)` when set. `getActive` 0x1400663c0, `setActive`
  0x1400a44f0, `getParent` 0x14020e180.
* `transform(p, m, divideW)` 0x1400243c0: `x = ((y·M21 + x·M11) + z·M31) +
  M41`, `y`, `z` likewise; with `divideW` each `/ w`, `w = ((x·M14 + y·M24)
  + z·M34) + M44`.
* `XMMatrixInverse` 0x14006c280: DirectXMath's SSE path, 105 packed
  instructions, `1/det` by DIVPS (g_XMOne 0x141417640) — ported as a
  lane-by-lane model of each instruction (`core/xm_inverse.h`).
* `Renderable(name)` 0x14021c260: **`castShadows` true**, `isVisible`
  true, the rest 0. `Mesh(const Mesh&)` 0x140225ab0: Renderable's copy,
  flags, material, isRenderable, vertices, indices; no buffers.
  `Mesh::addChild` 0x140225ee0: "ERROR:  Mesh::addChild is not allowed" and
  `ksGenerateCrash`. `Mesh::getTriangle(i)` 0x140226120: `Triangle(the
  positions of indices 3i, 3i+1, 3i+2)`.
* `Triangle(a, b, c)` 0x14020ba60 (0x40: vtable, points 0x8, plane 0x2c):
  `e1 = a − b`, `e2 = a − c`, each times `1/√((y² + x²) + z²)` unless the
  root is 0 (UCOMISS/JZ); normal `e2 × e1 = (e2.z·e1.y − e2.y·e1.z,
  e2.x·e1.z − e2.z·e1.x, e2.y·e1.x − e2.x·e1.y)` normalised alike; `d =
  −((n.x·a.x + n.y·a.y) + n.z·a.z)`.
* `Model(name)` 0x140217c20; `Model::load(file, graphics, importer)`
  0x140217d30: `fileName = file`; `importer->addTextureFolder(
  Path::getPath(file) + L"/texture")` (vtable +0) **before**
  `importer->load(file)` (vtable +8), whose node (when not null) is added
  as the model's child. Callers: `TrackAvatar::init3D`, `PitStop::PitStop`
  — cars (`CarLodManager::loadLod`), the driver and the crews call
  `KN5IO::load` directly, without the `/texture` folder.

**Measured** (2026-11-22, `tools/frustum_oracle`, op 9, 500 cases each):
`Triangle` (a tenth degenerate), `transform(p, m, true)`,
`Node::worldToLocal` and `worldToLocalNormal` (random and camera
matrices, so `XMMatrixInverse` too), and `setMatrix`'s `invViewProj` —
with the frustum's cases, **4000 of 4000 identical**.

### `BoundingFrustum` (acs.pdb 0xe8), `sphere::transform`, and `isVisible` whole — read 2026-11-22

Layout: vtable; `matViewProj` 0x8; `planes` (`plane4f[6]`: normal vec3, d)
0x48; `invViewProj` 0xa8. Disassembly `ghidra_projects/decomp/frustum.asm`,
`getscale.asm`, `rendercamera.asm`.

* `BoundingFrustum(m)` 0x1402289c0: all zeroed, `setMatrix(m)`.
* `setMatrix(m)` 0x140229290: `matViewProj = m`; `invViewProj =
  XMMatrixInverse(m)` (0x14006c280, `core/xm_inverse.h`; `getCorners`
  0x140228ac0 reads it — the shadows' business); the planes from m's
  columns, "−a" a sign flip (XORPS with 0x1414197a0) then SUBSS:
  0 `(−M13, −M23, −M33, −M43)`; 1 `M·3 − M·4`; 2 `−M·4 − M·1`; 3 `M·1 −
  M·4`; 4 `M·2 − M·4`; 5 `−M·4 − M·2`. Each normalised: `l = (x² + y²) +
  z²`; `l` or `√l` equal to 0 (UCOMISS + JZ: **a NaN too**) → normal
  `(0, 1, 0)`, d 0; else every component and d times `1/√l`. Inside is
  `n·p + d ≤ 0`.
* `intersect(s)` 0x140229220: for the six planes, `((cx·nx + cy·ny) +
  cz·nz) + d > radius` (COMISS/JA) → false; else true.
* `mat44f::getScale` 0x1401f9b80: each of the first three rows' length,
  `(b² + a²) + c²`, 0 when that is 0 or a NaN (UCOMISS + JZ), else SQRTSS.
* `sphere::transform(m)` 0x140218c00: centre `x = ((y·M21 + x·M11) +
  z·M31) + M41`, `y = ((x·M12 + y·M22) + z·M32) + M42`, `z = ((x·M13 +
  y·M23) + z·M33) + M43`; **any scale equal to 1** (or a NaN) keeps the
  radius; else radius × the largest scale.
* `CameraMeshFilter::isVisible(r, world)` 0x140219af0, the rest of it:
  `noCull` or no camera → true. f: `fov·0.0125 > 1` → 1; `≥ 0` → itself;
  else (a NaN too) 0; × `lodMultiplier` (Camera +0x1c0). Not `isStatic`:
  `s = sphere::transform(boundingSphere, world)` (world: the function's
  third argument); `isStatic`: the stored sphere. Unless lodIN and lodOUT
  are both 0 (UCOMISS): `d = ((dy² + dx²) + dz²)·f·f` from the camera's
  M41..M43 (+0x3c) to `s`'s centre; `out = lodOUT > radius ? lodOUT :
  radius` (**the stored radius**); `d < lodIN²` (JC: a NaN too) → false;
  `d > out²` → false. Then `camera->frustum.intersect(s)` (Camera +0xa0).
* `Camera::renderCamera` 0x14020f5d0: `proj` (vtable +0x10); a mirror
  camera's `proj = XMMatrixMultiply(diag(−1, 1, 1, 1), proj)` (the rows at
  0x1404d9690, 0x1404ae820, 0x1404ae830, 0x1404af0a0); `view` (vtable
  +0x18); `setProjectionMatrix`, `setViewMatrix`; `frustum.setMatrix(
  XMMatrixMultiply(view, proj))`. Ported as `render::renderCamera`.
  Other `setMatrix` callers: `CameraShadowMapped::beginShadowMapPass`,
  `renderCameraCustomPerspective`; other `intersect` callers:
  `SkyBox::renderClouds`, `PvsProcessor::doFrustumCulling`,
  `NodeBoundingSphere::render`.

**Measured** (2026-11-22, `tools/frustum_oracle`, acs.exe's own functions
through `ode_oracle.exe --batch`, op 9): 500 cases each of `setMatrix`
(camera and random matrices; matViewProj, planes and, since XMMatrixInverse
was ported, invViewProj), `intersect` (144 true),
`sphere::transform` (a quarter with a unit row) and `getScale` — **2000 of
2000 identical bit for bit**.

### `SkinnedMesh` (acs.pdb 0x188) — read 2026-11-22

Layout: `Renderable` (0x108: `castShadows` 0xe0, `isVisible` 0xe1,
`isTransparent` 0xe2, `noCull` 0xe3, `boundingSphere` 0xe4, `layer` 0xf4,
`lodIN` 0xf8, `lodOUT` 0xfc, `isStatic` 0x100); `vertices` 0x108
(`SkinnedMeshVertex` 0x4c: pos, normal, texCoord, tangent, `weights` vec4
0x2c, `bones` vec4 0x3c); `indices` 0x120; `material` 0x138; `bones` 0x148
(`SkinnedBone` 0x68: `bone` Node* 0x0, `offsetMatrix` 0x8,
`connectionName` 0x48); `vb` 0x160; `ib` 0x168; `bonesBuffer` 0x170;
`bonesStagingBuffer` 0x178 (`mat44f*`); `compiledIndicesCount` 0x180;
`compiledVerticesCount` 0x184. Decompilation `ghidra_projects/decomp/
skinnedmesh.c`, `.asm`.

* `SkinnedMesh(name)` 0x14022bda0: `Renderable(name)`; dword 0x101 at
  0xe0 (`castShadows`, `isVisible` 1; `isTransparent`, `noCull` 0),
  `layer` 0, `needsMatrixWS` 0 (0x14022be7b..8b).
* `addBone(Node*, mat44f)` 0x14022c7a0: `{node, matrix, node->name}`
  pushed.
* `compile(ctx)` 0x14022c910: "WARNING: Skinned Mesh %S is already
  compiled"; "WARNING ZERO VERTICES IN SKINNED MESH %S" + `fflush`; **only
  with indices**: "WARNING: SKINNED MESH %S has NULL material", more than
  0xfffa vertices "WARNING,SKINNED MESH %S HAS %d vertices"; old buffers
  freed; `VertexBuffer<SkinnedMeshVertex>`, `IndexBuffer`;
  `updateBoundingSphere` (always, unlike `Mesh`); `initBonesBuffer(ctx->
  graphics)`; the counts.
* `initBonesBuffer` 0x14022cb30: `new CBuffer(13, bones · 0x40)` and
  `new mat44f[bones]` zeroed.
* `render(ctx)` 0x14022cdc0: `compiledIndicesCount > 2`; the mesh filter
  (vtable +8, with `this`); the material filter; `setVB`, `setIB`,
  `commitShaderChanges`, `updateBonesBuffer`, `drawPrimitive(indices, 0,
  0, vertices)`, then **`Node::render`** (the world matrix and children).
* `updateBonesBuffer` 0x14022ce90: for each bone `staging[i] =
  offsetMatrix · bone->matrixWS` (`XMMatrixMultiply` inlined in the lambda
  at 0x14022b850 — the same grouping), `CBuffer::map(staging, n · 0x40)`,
  `commit`.
* `updateBoundingSphere` 0x14022cf30: from zero, the centroid (sum ·
  (1/count) — the count through `CVTSI2SS` with the 2⁶⁴ correction for a
  negative, 0x14022d051), the radius the largest `(dy² + dx²) + dz²` root
  (0x14022d113..0x14022d13d).

**The bones in KN5IO**: `loadBinaryV2` adds a node to its parent (vtable +8)
**before** reading its children, so a skinned mesh's bones are looked up
with `root->findChildByName(name, true)` in the tree read so far; a miss
is queued (`BoneSolvePair` 0x68: mesh, name, matrix — `bonesToSolve` 0xa8)
and solved after the file by `load` (lambda 0x140214140: "ERROR LATE
SOLVING BONE: %S", `loadSuccess = false`), appended to the bones **after**
the ones found at once. `root` is `load`'s own root (`this->root =`,
0x1402151a0); its first child is the model.

`Node::findChildByName(name, recursive)` 0x14020de40 (vtable +0x28): for
each child in order, an equal name returns it; else with `recursive` the
child's own search — depth first, pre-order.

### The port (2026-11-22): `render/scene.h`, `render/scene_kn5.h`, `tools/scene_probe`

`Material`, `MaterialVar`, `MaterialFilter`, `CameraMeshFilter`, `Node`,
`Mesh`, `traverseWorldMatrices`, and the kn5 → scene build (materials,
nodes, meshes compiled), with `ResourceStore` (`render/resource_store.h`)
and the skin folders, `SkinnedMesh` with its bones, `BoundingFrustum` and
`sphere::transform` (`render/frustum.h`). `scene_probe <install> <kn5> <out.bmp>
[--skin <folder>]... [--pre <kn5>]...` draws one kn5 (opaque pass, then
transparent with depth no-write) from a fixed viewing direction; `--pre`
files go through the same GraphicsManager first (the store's sharing).
**lotus_elise_sc.kn5 draws whole with its own shaders and textures** — 52
materials, 67 textures, 2 skinned meshes (4 bones);
`content/driver/driver_no_HANS.kn5`: 2 skinned meshes, 57 bones, all found
while reading (no late solving), drawn in the bind pose whole. The picture
is dark: the lighting buffer is still zero (stage 4).

Measured against `captures/scene_pp_off/log.txt` (2026-11-22): the
`LOADING MODEL` / `SKINNED TEXTURE` / `Assign texture override` / `ERROR
[…] couldn't set texture` lines of ours equal the original's line for line
for lotus_elise_sc.kn5 then LOD_001.kn5 with `skins/solid_yellow` (the skin
the original picked: `Skin Racing_Green_Stripe not available, selecting
random skin`), and for magione.kn5 with `skins/default`. Before the store's
key and the silent `-1` resource, ours printed 10 errors the original does
not (`leather*.dds`) and LOD_001 alone 54.

### What is to read and port, by stage

Each stage ends on a measure against `captures/scene_pp_off/` (a fixed
camera first, so that one frame of ours and one of the original's are the
same view).

1. **kgl's render targets and depth** (kgl.md "Not ported yet"): screen
   depth, render targets, a depth target sampled (the shadow maps), cube
   maps. Measure: `kgl_probe` cases read back.
2. **The scene graph with materials**: `Node`, `Mesh`, `SkinnedMesh`,
   `Material` (vars, textures, `initShaderVars`, `createCBuffers`), the
   kn5 → node tree (`Model::load`, KN5IO is already ported), `Camera::
   renderCamera` (cbCamera), `GraphicsManager`'s 3D side (`setWorldMatrix`,
   `setVB/IB`, `commitShaderChanges`, depth/cull/blend modes, sysBuffers).
   Measure: one kn5 object drawn with its own shaders, unlit parts checked
   against the original's pixels.
3. **`PvsProcessor`, `CameraMeshFilter`, `MaterialFilter`**: what is drawn
   and in which order (opaque / transparent, LOD, PVS).
4. **The lighting**: `GraphicsManager::loadLightingSettings` (colour
   curves × `HDR_OFF_MULT`), the sun from the time and the weather
   (`WeatherManager`), `sysBuffers`, `getLDRColor`/`getLDRScale`.
5. **The sky** (`SkyBox`, 6 KB) **and the shadows** (`CameraShadowMapped`,
   5 KB), **the cube map** (`CubeMapRenderer` — ported 2026-11-23, "Cube
   maps").
6. **The cars' and the track's own setup in acs**: `CarAvatar` skins and
   material variables, LODs, the driver (`DriverModel`), animations
   (`AnimationPlayer`), the mirror (`VirtualMirrorRenderer`), smoke,
   skid marks, flames — each when the frame shows it.
7. **The camera the shots use**: the start camera (`CameraModeStart`) or a
   fixed one, so the frames compare.

## Animations: `Animation` (`.ksanim`), `AnimationPlayer`, `quatpos` (read 2026-11-23)

**`Animation::load`** (0x140207b30) prints `LOADING ANIMATION: %S` and reads
the file with `std::ifstream` (binary), no checks:

| field | type | note |
|---|---|---|
| version | u32 | printed `VERSION: %d` |
| setCount | i32 | |
| per set: nameLength | i32 | |
| name | `nameLength` bytes | no terminator; `string2wstring` → `AnimationSet::targetName` |
| frameCount | i32 | `frames.resize(frameCount)` |
| frames, version < 2 | frameCount × mat44f (64 B) | each through `quatpos(const mat44f&)` |
| frames, version ≥ 2 | frameCount × quatpos (40 B) | read straight into the vector |

After each set's frames, `isAnimated` is set when any frame's 40 bytes differ
(`memcmp`) from frame 0's. `AnimationSet` (0x40): targetName 0x0,
`vector<quatpos> frames` 0x20, `bool isAnimated` 0x38.

**`quatpos`** (0x28): `XMFLOAT4 quat` 0x0, `vec3f pos` 0x10, `vec3f scale` 0x1c.
`quatpos(const mat44f& m)` (0x140207700): pos = (M41, M42, M43); scale =
`mat44f::getScale(m)` (0x1401f9b80); quat = `XMQuaternionNormalize(
XMQuaternionRotationMatrix(m))` (0x1400c4540 — on the matrix as it is, scale
included), the normalise inlined (0x140207781..0x1402077ce: length² =
`(x² + z²) + (y² + w²)` by SHUFPS 0xee / 0x40 / 0xf0 / 0xaa, SQRTPS,
DIVPS; a lane is 0 where the root is 0, and QNaN 0x141417600 where the
length² equals +inf 0x141417610).

`quatpos::lerp(const quatpos& to, float t)` (0x140208d30): the matrix of
`XMQuaternionSlerpV(this.quat, to.quat, t)` (0x140107300, with
`XMVectorATan2` 0x140107420 and `XMVectorSin` 0x140107790) by
`XMMatrixRotationQuaternion` (inlined), the translation row `(to.pos −
pos)·t + pos` per component, then `mat44f::setScale` (0x140209210) with
`(to.scale − scale)·t + scale`.

**`AnimationPlayer`** (0x28): `vector<AnimationPlayerSet> sets` 0x0,
`timeLength` 0x18 (ctor 2.0), `debug` 0x1c, `loopPosition` 0x20 (0),
`currentPos` 0x24 (ctor −1). `AnimationPlayerSet` (0x68): `Node* target`
0x0, `vector<quatpos> frames` 0x8, `mat44f bakedMatrix` 0x20, `bool
isActive` 0x60.

* ctor `(Animation*, Node* root, AnimationAddingMode)` (0x140208570): for
  each AnimationSet, `root->findChildrenByName(targetName)` (vtable +0x30)
  and, for every node found, when the set `isAnimated` or the mode is
  `eAllNodes`, a set {node, a copy of the frames, bakedMatrix 0, isActive
  true}.
* `setCurrentPos(float pos, bool force)` (0x140209040): nothing without
  sets; p = clamp(pos, 0, 1); when p ≠ currentPos or force: n = the first
  set's frame count; `f = (float)n · p` (n converted through int); f0 =
  (int)f, f1 = f0 + 1, blend = clamp(f − f0, 0, 1); when n − 1 ≤ f0 (as
  unsigned): f0 = f1 = n − 1, blend 0; when p ≤ 0: f0 0, f1 1, blend 0;
  `debug` prints `pp:%f f0:%d f1:%d blend:%f`; then for each set
  (`_For_each`, lambda f147815e at 0x140208390): when isActive, bakedMatrix
  = frames[f0].lerp(frames[f1], blend), and when the target node
  `isActive` (Node 0xd8) its `matrix` (0x8) = bakedMatrix; currentPos = p.
* The clamps, from the disassembly (0x140209068..0x1402091f9): `pos > 1`
  (ordered) → 1, else `!(pos ≥ 0)` → 0 (NaN too); the UCOMISS with
  currentPos counts unordered as equal; `f = (float)n · p`, CVTTSS2SI,
  `frac = f − (float)f0`; the `n − 1 ≤ f0` test is unsigned on
  (long long)f0. The lambda indexes **every** set with set 0's f0 / f1:
  a shorter set (or a one-frame set at p ≤ 0, f1 = 1) reads past its end —
  ours clamps the index there.
* **Ported** (2026-11-23): `render/animation.h` (quatpos, lerp, setScale,
  Animation, AnimationPlayer), `core/xm_quat.h` (XMQuaternionRotationMatrix,
  the normalise, XMQuaternionSlerpV, XMVectorATan2 / ATan / Sin,
  XMMatrixRotationQuaternion — each lane against the disassembly; the
  constants g_XMATanCoefficients0/1 0x1414176c0/b0, g_XMSinCoefficients0/1
  0x1414176e0/d0, ATan2Constants 0x1404c51c0, OneMinusEpsilon 0x1404c4ee0).
  `tools/frustum_oracle` has the cases (`qpm_`, `lrp_`, `ssc_`: quatpos's
  ctor, lerp — which runs SlerpV, ATan2, ATan and Sin — and setScale);
  **identical to acs.exe's own code bit for bit**: 1500 cases of each
  (`frustum_oracle gen captures/xm_oracle 500`, `ode_oracle.exe --batch`,
  `frustum_oracle cmp`: 5500 cases, 0 differ — 2026-11-23).
* `getCurrentPos` (0x140208cc0) = currentPos; `getSetByNode` (0x140208cd0)
  the set targeting a node, null unless active; `activateNodes(Node*)`
  (0x140208b80): every set inactive, then active for the node and its
  subtree (`activateNodesRec` 0x140208c30).

## `SplineStripBuilder` (acs.pdb 0x80) — read 2026-11-23

A strip of quads along points, as a Mesh (`ghidra_projects/decomp/
spline.asm`). Fields: `width` 0x0, `textureStep` 0x4, `lastPoint` 0x8,
`vector<MeshVertex> vertices` 0x18, `vector<u16> indices` 0x30,
`firstPoint` 0x48, `hasFirstVertex` 0x49, `vec3f points[4]` 0x4c,
`currentTexU` 0x7c. **ctor** (0x14021b280): all 0, `width = 1`,
`textureStep = 0.1` (0x3dcccccd).

**`addPoint(p, normal, color, alpha)`** (0x14021b6b0): the first call only
sets `firstPoint = hasFirstVertex = true` and `lastPoint = p`. Later: `d =
p − lastPoint`; `l2 = (dx² + dy²) + dz²`; `u = (l2 == 0 (or NaN) ? 0 :
SQRTSS l2) / textureStep + currentTexU`; `len = SQRTSS l2`; `len ≠ 0` (not
NaN) → `inv = 1/len`, d·inv per coordinate; `side = (nz·dy − ny·dz, nx·dz −
nz·dx, ny·dx − nx·dy)` (cross(d, n)); `points[0] = points[2]`, `points[1] =
points[3]`; `points[2] = ((side·width)·0.5) + p`, `points[3] = p −
((side·width)·0.5)` per coordinate (0.5 0x1414196ec); when `firstPoint`:
`points[0] = points[2]`, `points[1] = points[3]`, `firstPoint = false`.
Six `addVertex` calls: (points[0], uv (0, currentTexU)), (points[2], (0,
u)), (points[1], (1, currentTexU)), (points[1], (1, currentTexU)),
(points[2], (0, u)), (points[3], (1, u)); then `currentTexU = u`; always
`lastPoint = p`.

**`addVertex(pos, color, uv, alpha)`** (0x14021b9f0): a MeshVertex {pos,
**normal = color**, uv, **tangent = (alpha, 0, 0)**} pushed, and its index
`(u16)(count − 1)`.

**`buildMesh`** (0x14021bb20): `new Mesh("NONAME")` (0x1404ec890) with
the vertices and indices copied (not compiled).

Ported: `render/spline_strip_builder.h`.

## `Camera::Camera`, `CameraMirror`, `RenderTarget` (read 2026-11-26)

Disassembly `ghidra_projects/decomp/kglresolve.asm` (the ctor),
`rendertarget.asm`, `mirrors.asm`; decompilation `mirrors.c`. Who uses
them: acs.md "The mirrors".

### `Camera::Camera(name, graphics)` (0x14020ea40)

Every field (acs.pdb 0x210): vtable; `matrix` (+0xc) the identity (1.0 at
+0xc, +0x20, +0x34, +0x48, the rest 0); `name`; `fov` (+0x8) 60
(0x42700000); `nearPlane` (+0x70) 0.1 (0x3dcccccd); `farPlane` (+0x74)
5000 (0x459c4000); `clearMode` (+0x78) 2 = eColorAndDepth;
`axisRenderingMode` (+0x7c) 0; `clearColor` (+0x80) (0, 0, 0, 1)
(0x1404af0a0); `clearDepth` (+0x90) 1.0; `skyBox` (+0x98) null;
`frustum` (+0xa0) `BoundingFrustum()`; `axis3d` (+0x188) null;
`renderTarget` (+0x190) null; `solveTransparentBuffer` (+0x198) true;
`exposure` (+0x19c) 40 (0x42200000), `minExposure` (+0x1a0) 0,
`maxExposure` (+0x1a4) 10000 (0x461c4000); `aspectRatio` (+0x1a8) −1;
`maxLayer` (+0x1ac) 5 (0x40a00000); `dofFactor` (+0x1b0) 0, `dofFocus`
(+0x1b4) 500 (0x43fa0000), `dofRange` (+0x1b8) 10000; `isMirror`,
`renderAudio` (+0x1bc, +0x1bd) false; `lodMultiplier` (+0x1c0) 1.0;
`isCubeMapCamera` (+0x1c4) false; `graphics` (+0x1c8);
`virtualScreenPassOrgMatrix` (+0x1d0) zero.

### `CameraMirror` (acs.pdb 0x218: Camera, `tyreSmoke` +0x210)

* ctor (0x14021bd10): `Camera(name, graphics)`, `tyreSmoke` null (who sets
  it is not established; neither render function reads it).
* **`renderOpaque(root, dt)`** (0x14021bd80): a `CameraMeshFilter(this,
  Opaque, (int)maxLayer)` (CVTTSS2SI +0x1ac), a `MaterialFilter`, a
  `RenderContext {graphics, materialFilter, meshFilter, this}`;
  `renderCamera()`; `clearBuffers()`; with `skyBox` (+0x98): world =
  identity, `pvs->begin(ctx, Classic, null, null)`, `SkyBox::render(ctx)`,
  `pvs->end()`, then `graphics->clearRenderTargetDepth(clearDepth)`
  (+0x90) — **no depth mode set around the sky** (unlike renderPass: the
  depth is cleared after it instead); then `pvs->begin(ctx, Classic, null,
  null)`, `root->render(ctx)` (vtable +0x18), `pvs->end()`. No depth or
  cull mode of its own, no render target set (the caller's).
* **`renderTransparent(root, dt)`** (0x14021bf30): a `CameraMeshFilter(this,
  Transparent, (int)maxLayer)`, a new `MaterialFilter`, the context;
  `setDepthMode(eDepthNoWrite)`; `pvs->begin(ctx, Classic, null, null)`,
  `root->render`, `pvs->end()`; `setDepthMode(eDepthNormal)`. No
  `renderCamera`: the camera's constant buffer is renderOpaque's.

### `RenderTarget` (acs.pdb 0x28)

| offset | field | type |
|---|---|---|
| 0x0 | vtable | (0x1404ec968) |
| 0x8 | `format` | eRenderTargetFormat |
| 0xc | `width` | int |
| 0x10 | `height` | int |
| 0x14 | `hasNullDepth` | bool (false from the ctor; purpose not established) |
| 0x18 | `kidColor` | KGLRenderTarget* |
| 0x20 | `kidDepth` | KGLRenderTarget* |

`eRenderTargetFormat`: 0 eOriginalTarget, 1 eR8G8B8A8, 2 eR16G16B16A16, 3
eR32F, 4 eR32Typeless, 5 eR32Typeless_MS, 6 eR16F, 7 eR16G16B16A16_MS, 8
eR8G8B8A8_MS.

* **ctor(graphics, format, w, h, colour, depth, mips)** (0x14021c030):
  the fields; with `colour`: `kglCreateRenderTarget(w, h, kf, samples,
  mips)`, `kf` and `samples` by format through the jump table at
  0x14021c124 (index format − 1; above 7 → the eR8G8B8A8 case): eR8G8B8A8
  → 0, 1; eR16G16B16A16 → 1, 1; eR32F → 2, 1; eR32Typeless → 4, 1; eR16F →
  3, 1; eR16G16B16A16_MS → 1, `videoSettings.aaSamples`; eR8G8B8A8_MS → 0,
  aaSamples. With `depth`: `kglCreateRenderTargetDepth(width, height, s,
  mips)` with `s` = aaSamples when `format − 5` has no bit above 1
  (5…8) and `format` ≠ eR16F, else 1.
* **`clear()`** (0x14021c1f0): `kglRenderTargetClear(kidColor, (0, 0, 0,
  1), 1.0)` when it has a colour, then the same on `kidDepth` when it has
  a depth.
* dtor (0x14021c150): not read.

Ported: `render/render_target.h`, `render/camera_pass.h`
(`renderMirrorOpaque`, `renderMirrorTransparent`).
