# Prior art

Third-party work kept in `reference/` (not in git) for comparison. It is a
source of **hints**: every fact taken from it is checked against `acs.exe` or the
game's data before it reaches `src/` (CLAUDE.md rule 4). No code is copied from
any of it into `src/`.

| repository | commit | licence | what it has | how we may use it |
|---|---|---|---|---|
| [gro-ove/actools](https://github.com/gro-ove/actools) (Content Manager) | `e5e5c94b8dee7511def0b670bfd5dbb233831c11` | **Ms-PL** (`LICENSE.txt`) — weak copyleft; source must stay under Ms-PL, so not mixable into MIT `src/` | kn5 reader/writer, `data.acd` reader, ini/lut readers, ksanim, AI spline, car/track data | hints for where to look in the binary; layouts verified against `KN5IO` etc. |
| [mdjarv/assettocorsasharedmemory](https://github.com/mdjarv/assettocorsasharedmemory) | `dc39bfacf0a70e415eaefdfc4743780e12b9f2f4` | MIT | C# structs of the `acpmf_*` pages | a cross-check of the layouts acs.pdb gives `SharedMemoryWriter` |
| [Wine](https://gitlab.winehq.org/wine/wine) (`reference/wine`, sparse: `dlls/msvcrt`) | `840a939ee526137639665ff5f587224d6a36403f` (2026-10-19; upstream, not CrossOver 26.3's exact tree) | **LGPL-2.1-or-later** (`LICENSE`, `COPYING.LIB`) — not mixable into MIT `src/` | `msvcrt/math.c`: Wine's msvcr120 math, which equals Microsoft's msvcr120.dll bit for bit on every input measured (03-car-at-rest.md, nineteenth pass) | allowed by the maintainer 2026-10-22 **only as a hint for `asinf`, `acosf`, `sinf`, `cosf`, `log`**; our code is written from the behaviour and verified with `crt_probe`, nothing copied |
| d3dx11_43.dll's public symbols (`reference/d3dx11_43/d3dx11_43.pdb`, from Microsoft's symbol server, GUID `1f487bfe-a43a-4346-90cd-88365cd75c44` age 1, downloaded 2026-11-22 with the maintainer's permission) | — | **Microsoft's, proprietary** (the DLL is the DirectX End-User Runtime the game installs into the bottle; the PDB carries public symbol names only) | the names of the DLL's functions | the DLL is a library acs.exe calls (rule 15): its texture loading is measured (`tools/d3dx_probe`) and its mip filter and BC encoder read only to know their behaviour; our code is written from that behaviour and checked with `tex_cmp`, nothing copied |
| [RaduMC/kn5-converter](https://github.com/RaduMC/kn5-converter) | `79c126a07d8307d8477a99a1df241d1434838dc3` | **none** (no licence file: all rights reserved) | a C# kn5 → obj/fbx converter | hints only |

## Dependencies (code that is built into OpenAsetto)

| library | version | licence | where | why this version |
|---|---|---|---|---|
| musl libc's `src/math` | 1.2.5 (`musl-1.2.5.tar.gz` from musl.libc.org, sha256 `a9a118bbe84d8764da0ea0d28b3ab3fae8477fc7e4085d90102b8596fc7c75e4`; unpacked in `reference/musl`) | **MIT** (`COPYRIGHT`) | the functions that match the bottle go to `third_party/musl` | the original is measured in the CrossOver bottle, whose msvcr120.dll is Wine's builtin; Wine's math is believed to come from musl — each function is checked with `tools/crt_probe` before it is used (decided by the maintainer 2026-10-22: the bottle's math is the reference) |
| ODE (odedevs/ode) | 0.13.1, commit `8d855267385a1df061edff19e66aabffacc2259f` | dual BSD / LGPL — used under the **BSD** licence (`third_party/ode/LICENSE-BSD.TXT`), compatible with MIT | `third_party/ode`, changes listed in `OPENASETTO_CHANGES.md` | acs.exe is built against 0.13.1 (a source path in the binary; docs/functions/ksPhysicsCoreODE.md) |
| FMOD Studio API (Firelight Technologies) | **1.08.12** (build 80229: the FileVersion of the install's `fmod64.dll` / `fmodstudio64.dll`; `Studio::System::create(…, 0x10812)` in acs.exe) | **FMOD EULA, proprietary** — not redistributable by us, not in git | **user-supplied** (rule 15a): the maintainer downloads the API from fmod.com (an account and the EULA); `openasetto --fmod <dir>` opens `libfmod` + `libfmodstudio` at run time (`src/audio/src/fmod_api.cpp`, the C API by name; no FMOD header in `src/`). On Windows the install's own `fmod64.dll` + `fmodstudio64.dll` are the original's | the banks are 1.08's (decided by the maintainer 2026-12-05: FMOD's runtime, not a bank reader of ours). 1.08 has no arm64 macOS build; on macOS the dependency is **FMOD Engine 2.x** (the maintainer, 2026-12-05; 2.03's layouts), the nearest available, which loads older banks — the eight calls whose C API changed go through adapters (ksAudioFMOD.md, "FMOD 2.x"). Measured with 2.03.15 (FMOD Engine for macOS, universal x86_64 + arm64, signed by Firelight's Developer ID). FMOD's example DSP plugins `fmod_distance_filter.cpp` and `fmod_gain.cpp`, which acs.exe compiles in, are built from the same user-supplied SDK (`-DOAC_FMOD_SDK=<dir>`, into `build/<preset>/fmod_plugins`), never copied into the repository |

Searched (2026-10-21, `gh search repos`): `kn5`, `data.acd assetto`,
`assetto corsa physics`, `acpmf_physics`, `ksanim`, `assetto corsa shared memory`,
`AcTools`, `assetto corsa tyre model`, `assetto corsa ai spline`,
`assetto corsa server`. No open reimplementation of the engine or its physics was
found. Also seen, not cloned: SeizureSaladd/Kn5Decrypt (GPL-3.0),
IOBYTE/kn5toac (GPL-2.0), compujuckel/AssettoServer (AGPL-3.0),
JustaPenguin/assetto-server-manager (MIT).
