# Prior art

Third-party work kept in `reference/` (not in git) for comparison. It is a
source of **hints**: every fact taken from it is checked against `acs.exe` or the
game's data before it reaches `src/` (CLAUDE.md rule 4). No code is copied from
any of it into `src/`.

| repository | commit | licence | what it has | how we may use it |
|---|---|---|---|---|
| [gro-ove/actools](https://github.com/gro-ove/actools) (Content Manager) | `e5e5c94b8dee7511def0b670bfd5dbb233831c11` | **Ms-PL** (`LICENSE.txt`) — weak copyleft; source must stay under Ms-PL, so not mixable into MIT `src/` | kn5 reader/writer, `data.acd` reader, ini/lut readers, ksanim, AI spline, car/track data | hints for where to look in the binary; layouts verified against `KN5IO` etc. |
| [mdjarv/assettocorsasharedmemory](https://github.com/mdjarv/assettocorsasharedmemory) | `dc39bfacf0a70e415eaefdfc4743780e12b9f2f4` | MIT | C# structs of the `acpmf_*` pages | a cross-check of the layouts acs.pdb gives `SharedMemoryWriter` |
| [RaduMC/kn5-converter](https://github.com/RaduMC/kn5-converter) | `79c126a07d8307d8477a99a1df241d1434838dc3` | **none** (no licence file: all rights reserved) | a C# kn5 → obj/fbx converter | hints only |

Searched (2026-10-21, `gh search repos`): `kn5`, `data.acd assetto`,
`assetto corsa physics`, `acpmf_physics`, `ksanim`, `assetto corsa shared memory`,
`AcTools`, `assetto corsa tyre model`, `assetto corsa ai spline`,
`assetto corsa server`. No open reimplementation of the engine or its physics was
found. Also seen, not cloned: SeizureSaladd/Kn5Decrypt (GPL-3.0),
IOBYTE/kn5toac (GPL-2.0), compujuckel/AssettoServer (AGPL-3.0),
JustaPenguin/assetto-server-manager (MIT).
