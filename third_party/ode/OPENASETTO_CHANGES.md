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
| `_dSafeNormalize3` (`ode/src/odemath.cpp`) | 0x14034b410 | `a[i] /= aa[idx]` three times → one `1/aa[idx]` (DIVSS) and three MULSS | the respawn diff (03-car-at-rest.md, eleventh pass): the tyres' contact normals differed by one ulp at step 0, identical after |
| `_dSolveL1` (`ode/src/fastlsolve.c`), the loop over the rows past the last multiple of 4 | 0x140390db0..0x140390f0d | per 12-element block, unless the two arrays overlap within it, elements 0–3 and 4–7 into two 4-lane accumulators (MULPS/ADDPS), 8–11 into the scalar sum in order; after the blocks the lanes folded `(s2 + s0) + (s3 + s1)` (`s = v + w`) and added to the scalar sum; the left-over elements in order | the scan below; changes our run from step 3 on |

| `dSin`, `dCos`, `dAcos`, `dAtan2` (`include/ode/common.h`) | `dxStepBody` 0x140353860 calls MSVCR120's `sinf`/`cosf` for the finite rotation every body uses | the platform's `sinf`/`cosf`/`acosf`/`atan2f` → `oac_crt_sinf`, `oac_crt_cosf`, `oac_crt_acosf` (src/core/src/msvcrt_math.cpp, msvcr120's bits) and `oac_musl_atan2f`; `oac_ode` links `oac_crt` and `oac_musl` | the lap case (06-driven-case.md, fourth pass): `dWorldStep` at step 9635 gave a wheel body's `q` and `R` 1–4 ulp off acs.exe's (θ = \|ω\|·h/2 past the series' 1e-4); identical after |

### Found, not changed yet

* The box–trimesh collider (`collision_trimesh_box.cpp`,
  `sTrimeshBoxColliderData::_cldClipping` 0x140387a40): on the lap case's
  step 25157 (`captures/lap_case/collide3/c_25157_61.case`, op 10) acs.exe's
  13th contact has depth 7.4505806e-09 where ours has −0. The depth loop
  itself (0x140388700..0x14038875b: `(x·n0 + y·n1) + z·n2`, clamped to 0,
  negated) is upstream's; the clipped points differ — the planes,
  `_dSafeNormalize3`, `_cldClipPolyToPlane` (0x140387880) are still to be
  read against the binary. All 74 other box–curb cases of steps
  25140–25162 are identical.

* `_dLDLTRemove` (0x14034c420): the loop `t[i] = L[i] / d[i]` is vectorised
  with `RCPPS` and one Newton–Raphson step, `L · (2r − r·r·d)` (0x14034c6b0..
  0x14034c708), 8 at a time; the tail divides with DIVSS. Not IEEE division.
  Reached only when the LCP drops a row (bounded rows: contacts, limits) —
  not in the cases measured so far. To port with the loop's exact split.

### Audited against the binary, same arithmetic as upstream

(Commuted operands of a single `+` or `*` are exact and not listed.)
`dBodyGetRelPointPos`, `dBodyAddForceAtPos`, `_dSafeNormalize4`,
`dNormalize4`, `dQfromR`, `dOrthogonalizeR`, `dBodySetRotation` (the same
calls), `dMultiply0_333` (FUN_14034fcd0), stage 0's bodies (one DIVSS:
`dRecip(h)`; the gyroscopic part works on `avel`), stage 2a (`rhs *= 1/h`
vectorised by a broadcast scalar — exact), stage 2b (`Adiag`, `JinvM`,
`rhs_tmp`), `MultiplyAdd2_p8r` (FUN_14034f990, the six-term sum in order),
`dxJointDBall::getInfo2`'s calls, stage 3 (FUN_140352100: the constraint
forces through `Multiply1_8q1`/`MultiplyAdd1_8q1` FUN_14034f4d0/FUN_14034f720
— one accumulator per component, unrolled by 4, in order — and the velocity
update), `dxStepBody` (0x140353860; the no-axis finite rotation, `sinc` with
0.16666667f), `dQMultiply0`, `dRfromQ`, `dxJointFixed::getInfo2` with
`setFixedOrientation` (0x14034e5a0). **No FMA** in any of the 23 step-path
functions disassembled (`ghidra_projects/decomp/odestep/`).

How they were found: every function on the path disassembled
(`DisassembleByName`, the stage functions by their FUN_ address from
`dxStepIsland`'s calls), then scanned for DIVSS/SQRTSS counts against the
source, packed arithmetic (MULPS/ADDPS/SUBPS: a vectorised loop, possibly
reassociated), RCPPS/RSQRTPS (approximations). Not audited yet: stage 2c's
`MultiplySub0_p81` (FUN_14034fa50), `_dFactorLDLT` and its helpers
(FUN_140399190, FUN_140398fc0 — scalar, no packed arithmetic, order not
read), `_dSolveL1T`, the 4-row blocks of `_dSolveL1`, `dSolveLCP`'s general
path (`dLCP::*`), the colliders, and the order in which bodies and joints
are created (it orders the LCP's rows, and so the factorisation's rounding).

The first step after a respawn still differs (03-car-at-rest.md, eleventh
pass) after all of the above: what is left is either in this list or on
Kunos's side (the joints' anchors and target lengths).

## Confirmed against acs.exe's own code (tools/ode_oracle)

`ode_oracle.exe` runs acs.exe's functions in the CrossOver bottle on cases
captured from our run (CLAUDE.md, "Tools"). On the first step after a respawn
of lotus_elise_sc at magione (`captures/oracle/respawn_step0*`):

* `dSolveLCP` (op 2: n 26, nub 21) — x and every array it leaves behind are
  **identical bit for bit** to ours;
* the whole `dWorldStep` (op 3: 6 bodies, 21 joints rebuilt in creation order
  with acs.exe's own `dBodyCreate`/`dJointCreate*`) — every body's position,
  rotation, quaternion and velocities after the step **identical bit for
  bit**. A one-ulp change of one force in the case makes them differ (1–4
  ulp), so the comparison sees single bits.

So for joints-only islands (DBall + fixed, no contacts) our ODE computes what
acs.exe's does. Contacts, `_dLDLTRemove`'s RCPPS path and the colliders are
not covered by these cases yet.

Upstream behaviour worth knowing (unchanged, the same in acs.exe): the
stepper's `nub` counts fully unbounded **joints**, not rows (step.cpp stage 0,
`mix_start − unb_start`), so with multi-row joints (the fixed joint's 6)
`dSolveLCP` runs the general Dantzig path even when every row is unbounded.

## Added: the instrument hook `dOpenAsettoSetLcpHook`

`include/ode/openasetto.h`, `ode/src/lcp.cpp`: a callback at the entry of
`dSolveLCP` with n, nskip, nub, A, b, lo, hi, findex — for capturing oracle
cases. NULL by default; it computes nothing.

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
