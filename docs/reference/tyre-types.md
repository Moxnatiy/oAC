# Tyre types (acs.pdb)

Generated: `tools/pdb_type.py`. Layout facts only.

### `TyreInputs` (struct, size 0xc = 12, type index 0x74be)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x4 | `float` | `brakeTorque` |
| 0x4 | 0x4 | `float` | `handBrakeTorque` |
| 0x8 | 0x4 | `float` | `electricTorque` |

| method | signature | virtual |
|---|---|---|
| `TyreInputs` | `void ()` |  |

### `TyreData` (struct, size 0x48 = 72, type index 0x74a6)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x4 | `float` | `width` |
| 0x4 | 0x4 | `float` | `radius` |
| 0x8 | 0x4 | `float` | `k` |
| 0xc | 0x4 | `float` | `d` |
| 0x10 | 0x4 | `float` | `angularInertia` |
| 0x14 | 0x4 | `float` | `thermalFrictionK` |
| 0x18 | 0x4 | `float` | `thermalRollingK` |
| 0x1c | 0x4 | `float` | `thermalRollingSurfaceK` |
| 0x20 | 0x4 | `float` | `grainThreshold` |
| 0x24 | 0x4 | `float` | `blisterThreshold` |
| 0x28 | 0x4 | `float` | `grainGamma` |
| 0x2c | 0x4 | `float` | `blisterGamma` |
| 0x30 | 0x4 | `float` | `grainGain` |
| 0x34 | 0x4 | `float` | `blisterGain` |
| 0x38 | 0x4 | `float` | `rimRadius` |
| 0x3c | 0x4 | `float` | `optimumTemp` |
| 0x40 | 0x4 | `float` | `softnessIndex` |
| 0x44 | 0x4 | `float` | `radiusRaiseK` |

| method | signature | virtual |
|---|---|---|
| `TyreData` | `void ()` |  |

### `TyreModelData` (struct, size 0x290 = 656, type index 0x74b4)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x4 | `int` | `version` |
| 0x4 | 0x4 | `float` | `Dy0` |
| 0x8 | 0x4 | `float` | `Dy1` |
| 0xc | 0x4 | `float` | `Dx0` |
| 0x10 | 0x4 | `float` | `Dx1` |
| 0x14 | 0x4 | `float` | `Fz0` |
| 0x18 | 0x4 | `float` | `flexK` |
| 0x1c | 0x4 | `float` | `speedSensitivity` |
| 0x20 | 0x4 | `float` | `relaxationLength` |
| 0x24 | 0x4 | `float` | `rr0` |
| 0x28 | 0x4 | `float` | `rr1` |
| 0x2c | 0x4 | `float` | `rr_sa` |
| 0x30 | 0x4 | `float` | `rr_sr` |
| 0x34 | 0x4 | `float` | `rr_slip` |
| 0x38 | 0x4 | `float` | `camberGain` |
| 0x3c | 0x4 | `float` | `pressureSpringGain` |
| 0x40 | 0x4 | `float` | `pressureFlexGain` |
| 0x44 | 0x4 | `float` | `pressureRRGain` |
| 0x48 | 0x4 | `float` | `pressureGainD` |
| 0x4c | 0x4 | `float` | `idealPressure` |
| 0x50 | 0x4 | `float` | `pressureRef` |
| 0x58 | 0x80 | `Curve` | `wearCurve` |
| 0xd8 | 0x4 | `float` | `dcamber0` |
| 0xdc | 0x4 | `float` | `dcamber1` |
| 0xe0 | 0x80 | `Curve` | `dyLoadCurve` |
| 0x160 | 0x80 | `Curve` | `dxLoadCurve` |
| 0x1e0 | 0x4 | `float` | `lsMultY` |
| 0x1e4 | 0x4 | `float` | `lsExpY` |
| 0x1e8 | 0x4 | `float` | `lsMultX` |
| 0x1ec | 0x4 | `float` | `lsExpX` |
| 0x1f0 | 0x4 | `float` | `maxWearKM` |
| 0x1f4 | 0x4 | `float` | `maxWearMult` |
| 0x1f8 | 0x4 | `float` | `asy` |
| 0x1fc | 0x4 | `float` | `cfXmult` |
| 0x200 | 0x4 | `float` | `brakeDXMod` |
| 0x208 | 0x80 | `Curve` | `dCamberCurve` |
| 0x288 | 0x1 | `bool` | `useSmoothDCamberCurve` |
| 0x28c | 0x4 | `float` | `combinedFactor` |

| method | signature | virtual |
|---|---|---|
| `TyreModelData` | `void (const TyreModelData &)` |  |
| `TyreModelData` | `void ()` |  |
| `~TyreModelData` | `void ()` |  |
| `operator=` | `TyreModelData & (const TyreModelData &)` |  |
| `__vecDelDtor` | `void * (unsigned int)` |  |

### `TyreStatus` (struct, size 0xb8 = 184, type index 0x74b9)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x4 | `float` | `depth` |
| 0x4 | 0x4 | `float` | `load` |
| 0x8 | 0x4 | `float` | `camberRAD` |
| 0xc | 0x4 | `float` | `slipAngleRAD` |
| 0x10 | 0x4 | `float` | `slipRatio` |
| 0x14 | 0x4 | `float` | `angularVelocity` |
| 0x18 | 0x4 | `float` | `Fy` |
| 0x1c | 0x4 | `float` | `Fx` |
| 0x20 | 0x4 | `float` | `Mz` |
| 0x24 | 0x1 | `bool` | `isLocked` |
| 0x28 | 0x4 | `float` | `slipFactor` |
| 0x2c | 0x4 | `float` | `ndSlip` |
| 0x30 | 0x4 | `float` | `distToGround` |
| 0x34 | 0x4 | `float` | `Dy` |
| 0x38 | 0x4 | `float` | `Dx` |
| 0x3c | 0x4 | `float` | `D` |
| 0x40 | 0x4 | `float` | `dirtyLevel` |
| 0x44 | 0x4 | `float` | `rollingResistence` |
| 0x48 | 0x4 | `float` | `thermalInput` |
| 0x4c | 0x4 | `float` | `feedbackTorque` |
| 0x50 | 0x4 | `float` | `loadedRadius` |
| 0x54 | 0x4 | `float` | `effectiveRadius` |
| 0x58 | 0x4 | `float` | `liveRadius` |
| 0x5c | 0x4 | `float` | `pressureStatic` |
| 0x60 | 0x4 | `float` | `pressureDynamic` |
| 0x68 | 0x8 | `double` | `virtualKM` |
| 0x70 | 0xc | `float[3]` | `lastTempIMO` |
| 0x7c | 0x4 | `float` | `peakSA` |
| 0x80 | 0x8 | `double` | `grain` |
| 0x88 | 0x8 | `double` | `blister` |
| 0x90 | 0x4 | `float` | `inflation` |
| 0x98 | 0x8 | `double` | `flatSpot` |
| 0xa0 | 0x4 | `float` | `lastGrain` |
| 0xa4 | 0x4 | `float` | `lastBlister` |
| 0xa8 | 0x4 | `float` | `normalizedSlideX` |
| 0xac | 0x4 | `float` | `normalizedSlideY` |
| 0xb0 | 0x4 | `float` | `finalDY` |
| 0xb4 | 0x4 | `float` | `wearMult` |

| method | signature | virtual |
|---|---|---|
| `TyreStatus` | `void ()` |  |

### `TyreCompoundDef` (struct, size 0x3f0 = 1008, type index 0x74cc)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x4 | `unsigned int` | `index` |
| 0x8 | 0x20 | `std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> >` | `name` |
| 0x28 | 0x20 | `std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> >` | `shortName` |
| 0x48 | 0x290 | `TyreModelData` | `modelData` |
| 0x2d8 | 0x48 | `TyreData` | `data` |
| 0x320 | 0x38 | `BrushSlipProvider` | `slipProvider` |
| 0x358 | 0x4 | `float` | `pressureStatic` |
| 0x35c | 0x14 | `TyrePatchData` | `thermalPatchData` |
| 0x370 | 0x80 | `Curve` | `thermalPerformanceCurve` |

| method | signature | virtual |
|---|---|---|
| `TyreCompoundDef` | `void (const TyreCompoundDef &)` |  |
| `TyreCompoundDef` | `void ()` |  |
| `~TyreCompoundDef` | `void ()` |  |
| `operator=` | `TyreCompoundDef & (const TyreCompoundDef &)` |  |
| `__vecDelDtor` | `void * (unsigned int)` |  |

### `TyreExternalInputs` (struct, size 0x10 = 16, type index 0x76c2)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x1 | `bool` | `isActive` |
| 0x4 | 0x4 | `float` | `load` |
| 0x8 | 0x4 | `float` | `slipAngle` |
| 0xc | 0x4 | `float` | `slipRatio` |

| method | signature | virtual |
|---|---|---|
| `TyreExternalInputs` | `void ()` |  |

### `BrushSlipProvider` (class, size 0x38 = 56, type index 0x747c)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x8 | vtable | *(vfptr)* |
| 0x8 | 0x1c | `BrushTyreModel` | `brushModel` |
| 0x24 | 0x4 | `float` | `asy` |
| 0x28 | 0x4 | `int` | `version` |
| 0x2c | 0x4 | `float` | `maximum` |
| 0x30 | 0x4 | `float` | `maxSlip` |

| method | signature | virtual |
|---|---|---|
| `BrushSlipProvider` | `void (const BrushSlipProvider &)` |  |
| `BrushSlipProvider` | `void (float, float, float)` |  |
| `BrushSlipProvider` | `void ()` |  |
| `~BrushSlipProvider` | `void ()` |  |
| `getSlipForce` | `TyreSlipOutput (const TyreSlipInput &, bool)` | intro virtual @0x0 |
| `setFromMaxSlipAngle` | `void (float)` |  |
| `getMaximum` | `float ()` |  |
| `getMaxSlip` | `float ()` |  |
| `calcMaximum` | `void (float, float *, float *)` |  |
| `recomputeMaximum` | `void ()` |  |
| `init` | `void (float, float, float)` |  |
| `operator=` | `BrushSlipProvider & (const BrushSlipProvider &)` |  |
| `__vecDelDtor` | `void * (unsigned int)` |  |

### `BrushTyreModel` (class, size 0x1c = 28, type index 0x7487)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x1c | `BrushTyreModelData` | `data` |

| method | signature | virtual |
|---|---|---|
| `BrushTyreModel` | `void ()` |  |
| `~BrushTyreModel` | `void ()` |  |
| `solve` | `BrushOutput (float, float, float, float, float)` |  |
| `solveV5` | `BrushOutput (float, float, float)` |  |
| `getCFFromSlipAngle` | `float (float)` |  |
| `__vecDelDtor` | `void * (unsigned int)` |  |

### `SCTM` (class, size 0x1e8 = 488, type index 0x76f1)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x8 | `ITyreModel` | *(base class)* |
| 0x8 | 0x4 | `float` | `lsMultY` |
| 0xc | 0x4 | `float` | `lsExpY` |
| 0x10 | 0x4 | `float` | `lsMultX` |
| 0x14 | 0x4 | `float` | `lsExpX` |
| 0x18 | 0x4 | `float` | `Fz0` |
| 0x1c | 0x4 | `float` | `maxSlip0` |
| 0x20 | 0x4 | `float` | `maxSlip1` |
| 0x24 | 0x4 | `float` | `asy` |
| 0x28 | 0x4 | `float` | `falloffSpeed` |
| 0x2c | 0x4 | `float` | `speedSensitivity` |
| 0x30 | 0x4 | `float` | `camberGain` |
| 0x34 | 0x4 | `float` | `dcamber0` |
| 0x38 | 0x4 | `float` | `dcamber1` |
| 0x3c | 0x4 | `float` | `cfXmult` |
| 0x40 | 0x80 | `Curve` | `dyLoadCurve` |
| 0xc0 | 0x80 | `Curve` | `dxLoadCurve` |
| 0x140 | 0x4 | `float` | `pressureCfGain` |
| 0x144 | 0x4 | `float` | `brakeDXMod` |
| 0x148 | 0x80 | `Curve` | `dCamberCurve` |
| 0x1c8 | 0x1 | `bool` | `useSmoothDCamberCurve` |
| 0x1cc | 0x4 | `float` | `dCamberBlend` |
| 0x1d0 | 0x4 | `float` | `combinedFactor` |
| 0x1d4 | 0x4 | `float` | `dy0` |
| 0x1d8 | 0x4 | `float` | `dx0` |
| 0x1dc | 0x4 | `float` | `pacE` |
| 0x1e0 | 0x4 | `float` | `pacCf` |
| 0x1e4 | 0x4 | `float` | `pacFlex` |

| method | signature | virtual |
|---|---|---|
| `SCTM` | `void (const SCTM &)` |  |
| `SCTM` | `void ()` |  |
| `~SCTM` | `void ()` | virtual |
| `solve` | `TyreModelOutput (const TyreModelInput &)` | virtual |
| `getStaticDY` | `float (float)` |  |
| `getStaticDX` | `float (float)` |  |
| `getPureFY` | `float (const float, const float, const float, const float)` |  |
| `getPureFX` | `float (const float, const float, const float, const float)` |  |
| `operator=` | `SCTM & (const SCTM &)` |  |
| `__local_vftable_ctor_closure` | `void ()` |  |
| `__vecDelDtor` | `void * (unsigned int)` | intro virtual @0x0 |

### `ITyreModel` (class, size 0x8 = 8, type index 0x749d)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x8 | vtable | *(vfptr)* |

| method | signature | virtual |
|---|---|---|
| `~ITyreModel` | `void ()` | intro virtual @0x0 |
| `solve` | `TyreModelOutput (const TyreModelInput &)` | intro pure virtual @0x8 |
| `ITyreModel` | `void (const ITyreModel &)` |  |
| `ITyreModel` | `void ()` |  |
| `operator=` | `ITyreModel & (const ITyreModel &)` |  |
| `__local_vftable_ctor_closure` | `void ()` |  |
| `__vecDelDtor` | `void * (unsigned int)` | intro virtual @0x0 |

### `TyreModelInput` (struct, size 0x30 = 48, type index 0x74a1)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x4 | `float` | `load` |
| 0x4 | 0x4 | `float` | `slipAngleRAD` |
| 0x8 | 0x4 | `float` | `slipRatio` |
| 0xc | 0x4 | `float` | `camberRAD` |
| 0x10 | 0x4 | `float` | `speed` |
| 0x14 | 0x4 | `float` | `u` |
| 0x18 | 0x4 | `int` | `tyreIndex` |
| 0x1c | 0x4 | `float` | `cpLength` |
| 0x20 | 0x4 | `float` | `grain` |
| 0x24 | 0x4 | `float` | `blister` |
| 0x28 | 0x4 | `float` | `pressureRatio` |
| 0x2c | 0x1 | `bool` | `useSimpleModel` |

| method | signature | virtual |
|---|---|---|

### `TyreModelOutput` (struct, size 0x1c = 28, type index 0x749f)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x4 | `float` | `Fy` |
| 0x4 | 0x4 | `float` | `Fx` |
| 0x8 | 0x4 | `float` | `Mz` |
| 0xc | 0x4 | `float` | `trail` |
| 0x10 | 0x4 | `float` | `ndSlip` |
| 0x14 | 0x4 | `float` | `Dy` |
| 0x18 | 0x4 | `float` | `Dx` |

| method | signature | virtual |
|---|---|---|

### `TyreThermalModel` (struct, size 0xe0 = 224, type index 0x75d9)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x4 | `int` | `elements` |
| 0x4 | 0x4 | `int` | `stripes` |
| 0x8 | 0x18 | `std::vector<TyreThermalPatch,std::allocator<TyreThermalPatch> >` | `patches` |
| 0x20 | 0x8 | `double` | `phase` |
| 0x28 | 0x14 | `TyrePatchData` | `patchData` |
| 0x3c | 0x4 | `float` | `coreTemp` |
| 0x40 | 0x80 | `Curve` | `performanceCurve` |
| 0xc0 | 0x1 | `bool` | `isActive` |
| 0xc4 | 0x4 | `float` | `thermalMultD` |
| 0xc8 | 0x4 | `float` | `practicalTemp` |
| 0xcc | 0x4 | `float` | `camberSpreadK` |
| 0xd0 | 0x8 | `Car *` | `car` |
| 0xd8 | 0x4 | `float` | `coreTInput` |

| method | signature | virtual |
|---|---|---|
| `init` | `void (int, int, Car *)` |  |
| `step` | `void (float, float, float)` |  |
| `addThermalInput` | `void (float, float, float)` |  |
| `getCurrentElementIndex` | `int ()` |  |
| `getPatchAt` | `TyreThermalPatch & (int, int)` |  |
| `getCurrentCPTemp` | `float (float)` |  |
| `getCorrectedD` | `float (float, float)` |  |
| `getAvgSurfaceTemp` | `float ()` |  |
| `reset` | `void ()` |  |
| `getIMO` | `void (float *)` |  |
| `setTemperature` | `void (float)` |  |
| `getPracticalTemp` | `float (float)` |  |
| `addThermalCoreInput` | `void (float)` |  |
| `buildTyre` | `void ()` |  |
| `TyreThermalModel` | `void (const TyreThermalModel &)` |  |
| `TyreThermalModel` | `void ()` |  |
| `~TyreThermalModel` | `void ()` |  |
| `operator=` | `TyreThermalModel & (const TyreThermalModel &)` |  |
| `__vecDelDtor` | `void * (unsigned int)` |  |

### `TyreThermalPatch` (struct, size 0x28 = 40, type index 0x7397)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x18 | `std::vector<TyreThermalPatch *,std::allocator<TyreThermalPatch *> >` | `connections` |
| 0x18 | 0x4 | `float` | `T` |
| 0x1c | 0x4 | `float` | `inputT` |
| 0x20 | 0x4 | `int` | `elementIndex` |
| 0x24 | 0x4 | `int` | `stripeIndex` |

| method | signature | virtual |
|---|---|---|
| `TyreThermalPatch` | `void (const TyreThermalPatch &)` |  |
| `TyreThermalPatch` | `void ()` |  |
| `~TyreThermalPatch` | `void ()` |  |
| `operator=` | `TyreThermalPatch & (const TyreThermalPatch &)` |  |
| `__vecDelDtor` | `void * (unsigned int)` |  |

### `SurfaceDef` (struct, size 0xc8 = 200, type index 0x6dca)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x80 | `wchar_t[64]` | `wavString` |
| 0x80 | 0x4 | `float` | `wavPitchSpeed` |
| 0x88 | 0x8 | `void *` | `userPointer` |
| 0x90 | 0x4 | `float` | `gripMod` |
| 0x94 | 0x4 | `int` | `sectorID` |
| 0x98 | 0x4 | `float` | `dirtAdditiveK` |
| 0x9c | 0x4 | `unsigned int` | `collisionCategory` |
| 0xa0 | 0x1 | `bool` | `isValidTrack` |
| 0xa4 | 0x4 | `float` | `blackFlagTime` |
| 0xa8 | 0x4 | `float` | `sinHeight` |
| 0xac | 0x4 | `float` | `sinLength` |
| 0xb0 | 0x1 | `bool` | `isPitlane` |
| 0xb4 | 0x4 | `float` | `damping` |
| 0xb8 | 0x4 | `float` | `granularity` |
| 0xbc | 0x4 | `float` | `vibrationGain` |
| 0xc0 | 0x4 | `float` | `vibrationLength` |

| method | signature | virtual |
|---|---|---|
| `SurfaceDef` | `void (const SurfaceDef &)` |  |
| `SurfaceDef` | `void ()` |  |

