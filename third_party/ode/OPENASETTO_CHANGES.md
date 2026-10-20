# OpenAsetto's changes to ODE 0.13.1

Upstream: odedevs/ode tag 0.13.1, commit `8d855267385a1df061edff19e66aabffacc2259f`.
Added: `CMakeLists.txt` (the build), this file.

## Why the sources are changed at all

acs.exe's ODE is not upstream compiled with strict floating point: its
`dMassSetBoxTotal` multiplies by the float reciprocal of 12 where the source
divides by 12 — an MSVC `/fp:fast`-style rewrite (the same shows in Kunos's own
code, e.g. `* 0.33333334f` in `CubicSpline::computeCoefficients`). So the
binary's arithmetic, not upstream's, is the reference (CLAUDE.md rule 14), and
where a function of ours is shown to differ, its source is changed here to
compute what the binary computes — with the address it was read from.

Each change is found by a measurement first (a value of ours differing from the
original's), then confirmed in the original's disassembly.

| function | acs.exe | change | found by |
|---|---|---|---|
| `dMassSetBoxTotal` (`ode/src/mass.cpp`) | 0x140346bc0; constant 0.083333336f at 0x1404c6510 | `total_mass / 12.0` → `(sum) * (total_mass * 0.083333336f)`, the binary's MULSS order | `LOCAL INERTIA` in log.txt: 974.122742 1087.072754 315.423370 (lotus_elise_sc) vs upstream's 974.122620 1087.072632 315.423340 |

Not audited yet: every other ODE function on the physics path (`dWorldStep`
and its LCP solver, the colliders, `dBodyAddForce*`, the rotation update).
Divisions by constants are the first thing to look for in each.

## Build: the trimesh switches on the command line

`dTriIndex` (`include/ode/common.h`) is `duint16` only when
`dTRIMESH_16BIT_INDICES` is set, and upstream sets it only in the generated
`config.h`. OPCODE's sources reach `dTriIndex` through
`Ice/IceIndexedTriangle.h` → `ode/common.h` and never include `config.h`, so
with the 16-bit option they compile with 32-bit indices while ODE's trimesh
code passes them 16-bit ones. Found by a crash: `AABBTreeOfTrianglesBuilder::ComputeGlobalBox`
read a vertex 32 MB past a 45-vertex mesh built with stride 6 (the stride
acs.exe passes, `ODE_OPC_16bit_indices` in its `dGetConfiguration`). Our
`CMakeLists.txt` defines `dTRIMESH_ENABLED=1 dTRIMESH_OPCODE=1
dTRIMESH_16BIT_INDICES=1` publicly, so every translation unit agrees; the
sources are unchanged.

## Added: `dJointSetDBallDistance`

acs.exe's ODE exports a function upstream 0.13.1 lacks:
`dJointSetDBallDistance` (0x140342800) is `MOVSS [RCX + 0xb0], XMM1; RET` — a
store to the joint's +0xb0 (acs.pdb has no complete `dxJointDBall` type;
+0xb0 is the field `dJointGetDBallDistance` returns — `targetDistance`). Kunos's
`PhysicsCore::reseatDistanceJointLocal` (0x1402cd480) calls it after moving a
link's anchors, so the link keeps its length (the toe-out of
`Suspension::setSteerLengthOffset`). Declared in `include/ode/objects.h`,
defined in `ode/src/joints/dball.cpp`. The anchor setters and
`updateTargetDistance` in the binary match upstream's.
