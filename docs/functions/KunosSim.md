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

### The install against this reader

1089 kn5 files, all with magic `sc6969`; versions 6 (1024), 5 (64), 4 (1);
DLC keys: 0 in 528 files, eleven non-zero keys in the rest (where the game gets
the keys it registers with `addDLCKey` — not established).
