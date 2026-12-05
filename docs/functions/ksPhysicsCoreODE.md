# `ksPhysicsCoreODE` — the wrapper over ODE

Addresses: acs.exe 1.16.4 (docs/research/00-install.md). Decompilation:
`ghidra_projects/decomp/physicscore.c`, `nearcb.c`.

## ODE: version and configuration

* **Version 0.13.1** — the binary keeps a source path of the library it was
  built from: `d:\dev\dev_pc_master_race\ode-0.13.1\ode\src\threading_fake_sync.h`
  (`strings acs.exe`). The 90 object files of `ode_single.lib` in acs.pdb's
  module list (joints including `dball`, `dhinge`, `transmission`; OPCODE and
  Ice; OU's `customization`, `malloc`, `threadlocalstorage`) are a subset of
  0.13.1's sources.
* **Configuration** — `dGetConfiguration()` (printed by `PhysicsCore::PhysicsCore`
  as `ODE BUILD FLAGS: %s`): `ODE ODE_EXT_no_debug ODE_EXT_trimesh ODE_EXT_opcode
  ODE_OPC_16bit_indices ODE_OPC_new_collider ODE_EXT_mt_collisions
  ODE_EXT_threading ODE_single_precision`. Each token is one define in ODE's
  `ode.cpp`; `ODE_THR_builtin_impl` is absent, so the built-in threading
  implementation is off.
* Vendored as `third_party/ode` (odedevs/ode tag 0.13.1, commit
  `8d855267385a1df061edff19e66aabffacc2259f`), built by
  `third_party/ode/CMakeLists.txt` with exactly these defines;
  `tests/test_ode.cpp` checks our build's `dGetConfiguration()` string against
  the original's.
* Not checked yet: whether Kunos changed ODE's sources (compare our build's
  functions against acs.exe's, function by function, when a diff points there).

## `PhysicsCore` (PhysicsCore.obj, size 0xa8)

| offset | type | name |
|---|---|---|
| 0x0 | `IPhysicsCore` | base (vfptr) |
| 0x8 | `dxWorld *` | `id` |
| 0x10 | `dxSpace *` | `spaceStatic` |
| 0x18 | `dxSpace *` | `spaceDynamic` |
| 0x20 | `CoreCPUTimes` | `coreCPUTimes` (solverTime, collisionTime doubles; contactPoints, narrowPhaseTests ints) |
| 0x38 | `dxJointGroup *` | `contactGroup` |
| 0x40 | `dxJointGroup *` | `contactGroupDynamic` |
| 0x48 | `dxJointGroup *` | `currentContactGroup` |
| 0x50 | `dxGeom *` | `ray` |
| 0x58 | `ICollisionCallback *` | `collisionCallback` |
| 0x60 | `int` | `noCollisionCounter` |
| 0x68 | `std::map<unsigned, dxSpace*>` | `staticSubSpaces` |
| 0x78 | `std::map<unsigned, dxSpace*>` | `dynamicSubSpaces` |
| 0x88 | `dxThreadingImplementation *` | `threading` |
| 0x90 | `dxThreadingThreadPool *` | `pool` |
| 0x98 | `double` | `totRayTime` |
| 0xa0 | `unsigned int` | `currentFrame` |

`IPhysicsCore` vtable: +0x0 `resetCollisions`, +0x8 `initMultithreading`,
**+0x10 `step(float)`**, +0x18 `createRigidBody`, +0x20 `release`, +0x28
`createDistanceJoint`, +0x30 `createBumpJoint`, +0x38 `createCollisionMesh`,
+0x40 `rayCast`, +0x48 `setCollisionCallback`, +0x50/+0x58
`reseatDistanceJointLocal/Length`, +0x60 `setRigidBodyIterations`, +0x68
`createSliderJoint`, +0x70 `setSliderAxis`, +0x78 `createBallJoint`, +0x80
`createFixedJoint`, +0x88 `createRayCaster`, **+0x90 `getCoreCPUTimes`**, +0x98
`setNoCollisionSteps`, +0xa0 dtor. Methods: ctor 0x1402cba80, `collisionStep`
0x1402cbf90, `step` 0x1402cd690, `onCollision` 0x1402ccda0, `nearCallback`
0x1402ccc70 (a free function), `initMultithreading` 0x1402ccc60 (only
`dAllocateODEDataForThread(~0)`).

### `PhysicsCore::PhysicsCore` (0x1402cba80)

In order: zero the CPU times, `noCollisionCounter`, maps, `totRayTime`,
`currentFrame`, `collisionCallback`; `dInitODE2(0)`;
`dAllocateODEDataForThread(0xffffffff)`; print the configuration;
`id = dWorldCreate()`;

| call | value | source |
|---|---|---|
| `dWorldSetGravity(id, 0, g, 0)` | **g = -9.806f** | `__real@c11ce560` |
| `contactGroup = dJointGroupCreate(0)`, `contactGroupDynamic = dJointGroupCreate(0)`; `currentContactGroup = contactGroup` | | |
| `dWorldSetERP` | 0.3f | `__real@3e99999a` |
| `dWorldSetCFM` | 1e-7f | `__real@33d6bf95` |
| `dWorldSetContactMaxCorrectingVel` | 3.0f | `__real@40400000` |
| `dWorldSetContactSurfaceLayer` | 0 | immediate |
| `spaceStatic = dSimpleSpaceCreate(0)`, `spaceDynamic = dSimpleSpaceCreate(0)` | simple spaces | |
| `ray = dCreateRay(0, 100.0f)`; `dGeomRaySetFirstContact(ray, 1)`; `dGeomRaySetBackfaceCull(ray, 1)` | | `__real@42c80000` |
| `dWorldSetDamping(id, 0, 0)` | no damping | |
| `dGeomSetCategoryBits(?, 0x30)` | the decompiler shows `this->id` (the world) as the geom — what it really is: **not established** (check the disassembly) | |

### `PhysicsCore::step(float dt)` (0x1402cd690)

```
if noCollisionCounter == 0: collisionStep(dt)
else:                       noCollisionCounter -= 1
dWorldStep(id, dt)                 // the big-matrix stepper, not dWorldQuickStep
rayCollideTestCount = 0; geomCollideTestCount = 0
```

### `collisionStep` (0x1402cbf90) — alternating halves

`contactPoints = 0; broadTestCount = 0;` then by the parity of `currentFrame`:

* **even**: `dJointGroupEmpty(contactGroup)`; `currentContactGroup =
  contactGroup`; `dSpaceCollide(spaceDynamic, this, nearCallback)` — dynamic
  against dynamic;
* **odd**: `dJointGroupEmpty(contactGroupDynamic)`; `currentContactGroup =
  contactGroupDynamic`; `dSpaceCollide2(spaceDynamic, spaceStatic, this,
  nearCallback)` — dynamic against static.

`currentFrame += 1`; `narrowPhaseTests = geomCollideTestCount`. So each kind of
contact is found every other step, and **each group's contact joints stay in
the world for two `dWorldStep`s** (a group is emptied only on its own parity).
(The group names look swapped against what they hold — that is the code.)

### `nearCallback(data, g1, g2)` (0x1402ccc70)

* a space on either side → `broadTestCount++`, `dSpaceCollide2(g1, g2, data,
  nearCallback)`;
* category/collide bits: no contact unless `(cat1 & col2) && (cat2 & col1)`;
* `geomCollideTestCount++`;
* max contacts: **4** if both geoms have a body, else **32** (0x20);
  `dCollide(g1, g2, max, contacts, sizeof(dContactGeom) = 0x40)`;
* any contacts → `PhysicsCore::onCollision`.

### `onCollision(contacts, n, g1, g2)` (0x1402ccda0)

`contactPoints += n`. For each contact a `dContact` with `geom` copied and
`surface` (dSurfaceParameters, acs.pdb: mode, mu, mu2, rho, rho2, rhoN, bounce,
bounce_vel, soft_erp, soft_cfm, motion1/2/N, slip1/2):

| case | mode | mu | bounce | soft_erp | soft_cfm |
|---|---|---|---|---|---|
| default | 0x7014 (Approx1 \| SoftCFM \| Bounce) | 0.25 | 0.01 | — | 1e-4 |
| a box (`dGeomGetClass == 1`) against a trimesh (class 8) | 0x701c (+ SoftERP) | 0.1 | 0 | 0.71428573 | 0.00095238094 |

**Fields the code never writes**: the `dContact` lives on the stack (`local_c8`
= `surface.mode`) and only `mode`, `mu`, `bounce`, `soft_cfm` (+ `soft_erp` for
box–trimesh) and `geom` are stored. `mu2`, `rho*`, **`bounce_vel`** (offset
0x1c, `local_ac`), `motion*`, `slip*` and `fdir1` keep whatever the stack held.
With `dContactBounce` in both modes, ODE reads `bounce_vel` (the minimum
approach speed for a bounce) — so the original bounces depending on stack
garbage. Our code zero-initialises them (bounce_vel = 0 → every approach
bounces); whether that matches is a measurement to make, not something to
guess. The other stale fields are unused for these mode bits.

Box–trimesh only: the contact normal is taken into the box's body frame
(`dBodyVectorFromWorld`); **if its y < 0.9 no contact joint is made at all**
(0.9f `__real@3f666666`). No body on either geom: prints `Warning, box
collision with no body attached` and still makes the joint.

The joint: `dJointCreateContact(id, currentContactGroup, &contact)`,
`dJointAttach(joint, body(g1), body(g2))`. Then, if a `collisionCallback` is
set (+0x58; `setCollisionCallback` 0x1402cd590, IPhysicsCore +0x48 — the
PhysicsEngine ctor passes itself), it is called (ICollisionCallback +8,
the call at 0x1402cd011) once **per contact joint made** (a box–trimesh
contact dropped by the 0.9 test calls nothing) with, in order (from the
disassembly, 0x1402ccf31–0x1402cd011): `dBodyGetData(dGeomGetBody(g1))`
(null when g1 has no body), `dGeomGetData(g1)`, `dBodyGetData(dGeomGetBody(
g2))`, `dGeomGetData(g2)`, the contact's **normal** (dContactGeom +0x10),
its **position** (+0x0), both by value as vec3f, and its **depth** (+0x20).
The body data is the `RigidBodyODE` (its ctor's `dBodySetData`); the geom
data an `ICollisionObject` — `RBCollisionMesh` on a body's mesh collider,
`CollisionMeshODE` on a static mesh; a body's box collider has none (null).

### `ICollisionObject` and its two classes

Vtable (acs.pdb): +0x0 `release`, +0x8 `setUserPointer`, +0x10
`getUserPointer`, +0x18 `getGroup`, +0x20 `getMask`, +0x28 the deleting
dtor.

| class | size | fields | `getGroup` |
|---|---|---|---|
| `RBCollisionMesh` (a body's mesh collider) | 0x20 | `group` 0x8, `mask` 0xc (unsigned long), `body` 0x10 (RigidBodyODE*), `userPointer` 0x18 | 0x1402ce420: `group` — the category addMeshCollider was given |
| `CollisionMeshODE` (a static mesh, the track's) | 0x30 | `trimeshData` 0x8, `trimesh` 0x10, `lvertices` 0x18, `lindices` 0x20, `userPointer` 0x28 | 0x1402ced70: `dGeomGetCategoryBits(trimesh)` (`mov rcx,[rcx+0x10]; jmp`) |

Constants: 0.25 `0x3e800000`, 0.01 `0x3c23d70a`, 1e-4 `0x38d1b717`, 0.1
`0x3dcccccd`, 0.71428573 `0x3f36db6e`, 0.00095238094 `0x3a79a934` (immediates
written into the struct).

## `RigidBodyODE` (RigidBodyODE.obj) — `IRigidBody` over a `dBody`

`IRigidBody` vtable (acs.pdb): +0x0 `setMassExplicitInertia`, +0x8 `isEnabled`,
+0x10 `setEnabled`, +0x18 `setAutoDisable`, +0x20 `removeCollisionObjects`,
+0x28 `getMass`, +0x30 `release`, +0x38 `setMassBox`, +0x40 `getLocalInertia`,
+0x48 `getWorldMatrix`, +0x50/+0x58 `localToWorld`/`worldToLocal`, +0x60/+0x68
`…Normal`, +0x70 `stop`, +0x78 `getVelocity`, +0x80 `setVelocity`, +0x88
`setAngularVelocity`, +0x90 `setPosition`, +0x98 `setRotation`, +0xa0
`getPosition`, +0xa8 `getAngularVelocity`, +0xb0 `getLocalAngularVelocity`,
+0xb8 `getLocalVelocity`, +0xc0 `setBoxColliderMask`, +0xc8 `addBoxCollider`,
+0xd0 `addSphereCollider`, +0xd8 `addLocalForce`, +0xe0 `addLocalTorque`, +0xe8
`addLocalForceAtPos`, +0xf0 `addLocalForceAtLocalPos`, +0xf8
`addForceAtLocalPos`, +0x100 `getLocalPointVelocity`, +0x108
`getPointVelocity`, +0x110 `addForceAtPos`, +0x118 `addTorque`, +0x120
`addMeshCollider`, +0x128…+0x140 mesh collide bits, +0x148 dtor.

| method | address | ODE calls |
|---|---|---|
| ctor | 0x1402cd800 | `dBodyCreate(world)`; **`dBodySetFiniteRotationMode(b, 1)`, `dBodySetFiniteRotationAxis(b, 0, 0, 0)`**; linear and angular damping 0; `dBodySetData(b, this)` |
| `setMassBox(m, lx, ly, lz)` | 0x1402ce890 | `dMassSetZero`; `dMassSetBoxTotal(m, lx, ly, lz)`; `dBodySetMass` |
| `setMassExplicitInertia(m, a, b, c)` | 0x1402ce910 | `dMassSetZero` twice; `mass = m`; **`I[0] = a, I[4] = b, I[8] = c`** (byte offsets 0x14, 0x24, 0x34 from the disassembly — the first column, not the diagonal); `dBodySetMass` |
| `getLocalInertia` | 0x1402ce480 | `dBodyGetMass`; returns `I[0], I[5], I[10]` (the diagonal) |
| `getMass` | 0x1402ce570 | `dBodyGetMass(...).mass` |
| `stop` | 0x1402cead0 | linear vel, angular vel, force, torque all set to 0 (the float argument is unused) |
| `setPosition` | 0x1402ce9e0 | `dBodySetPosition` |
| `setRotation(mat44f)` | 0x1402cea00 | `dRSetIdentity`, then `R[0..2] = M11, M21, M31`, `R[4..6] = M12, M22, M32`, `R[8..10] = M13, M23, M33` — the transpose of the row-vector matrix; `dBodySetRotation` |
| `getWorldMatrix` | 0x1402ce6c0 | the transpose back (`M11 = R[0], M12 = R[4], M13 = R[8]…`), `M41..43` = `dBodyGetPosition` |
| `getVelocity` | 0x1402ce680 | `dBodyGetRelPointVel(b, 0, 0, 0)` (not `dBodyGetLinearVel`) |
| `getLocalPointVelocity(p)` | 0x1402ce4e0 | `dBodyGetRelPointVel` |
| `addForceAtLocalPos(f, p)` | 0x1402cdee0 | `dBodyAddForceAtRelPos` |
| `addLocalForceAtLocalPos(f, p)` | 0x1402cdfc0 | `dBodyAddRelForceAtRelPos` |
| `addLocalTorque(t)` | 0x1402ce060 | `dBodyAddRelTorque` |
| `setEnabled(b)` | 0x1402ce870 | false: `dBodyDisable`; true: `dBodyEnable` inlined (clear the disabled flag, reload the auto-disable counters) |
| `setAutoDisable(b)` | 0x1402ce840 | `dBodySetAutoDisableFlag(b, b ? 1 : 0)` |
| `addBoxCollider(pos, size, category, collide, subspace)` | 0x1402cddb0 | `dCreateBox(PhysicsCore::getDynamicSubSpace(sub), size)`, `dGeomSetBody`, `dGeomSetOffsetPosition(pos)`, `dGeomSetRotation(geom, dBodyGetRotation(b))`, pushed to `geoms`, `dGeomSetCollideBits(collide)`, `dGeomSetCategoryBits(category)`; returns the geom (ported) |
| `addMeshCollider(verts, nVerts, indices, nIndices, matrix, category, collide, subspace)` | 0x1402ce080 | a `BodyCollisionMesh` {copies of verts (×3 floats) and u16 indices, geom}; `dGeomTriMeshDataCreate`, `dGeomTriMeshDataBuildSingle(data, verts, 12, nVerts, indices, nIndices, 6)`, `dCreateTriMesh(0, data)`, `dSpaceAdd(getDynamicSubSpace(sub))`, `dGeomSetBody`, `dGeomSetData(new RBCollisionMesh {category, collide, this})`, `dRSetIdentity` + the 3×3 (row i of the matrix → column i of R), `dGeomSetOffsetRotation`, `dGeomSetOffsetPosition(row 4)`, `dGeomSetCollideBits`, `dGeomSetCategoryBits`, kept in `collisionMeshes` (ported, the RBCollisionMesh data since 2026-12-05) |
| `setBoxColliderMask(geom, collide)` | 0x1402ce860 | `dGeomSetCollideBits` |

`PhysicsCore::getDynamicSubSpace(index)` (0x1402cc920): 0 → `spaceDynamic`;
else the map's space, or a new `dSimpleSpaceCreate(spaceDynamic)` with
`CREATING DYNAMIC SUBSPACE AT INDEX:%d` (ported). `getStaticSubSpace` is the
same over `spaceStatic`.

### `setMassExplicitInertia` writes the inertia into a column

With `I[0], I[4], I[8]` set and the rest zero, `dBodySetMass`'s
`dInvertPDMatrix` fails (Cholesky on a singular matrix) and ODE falls back to
**`invI = identity`**: the body turns as if every moment of inertia were
1 kg·m². Measured on our ODE 0.13.1 build: torque (1, 2, 3) for one 3 ms
`dWorldStep` gives angular velocity (0.003, 0.006, 0.009); the same body with
the inertia on the diagonal gives (2e-6, 3e-6, 1.125e-5). It is reached only
through a car.ini `[EXPLICIT_INERTIA]` section (ksPhysicsAC.md), which no car
of the install has. Reproduced as is, not fixed.
