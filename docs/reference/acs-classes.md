# Physics classes in acs.pdb

Generated: `tools/pdb_type.py "Game Files/acs.pdb" <Class> --methods` for every object file of ksPhysicsAC.lib, ksTyreModel.lib and ksPhysicsCoreODE.lib (see acs-source-tree.txt). Facts about the data layout (rule 8); behaviour is not here.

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

### `ABS` (struct, size 0xa8 = 168, type index 0x984d)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x1 | `bool` | `isPresent` |
| 0x1 | 0x1 | `bool` | `isActive` |
| 0x4 | 0x4 | `float` | `slipRatioLimit` |
| 0x8 | 0x4 | `float` | `frequency` |
| 0xc | 0x4 | `int` | `channels` |
| 0x10 | 0x8 | `Car *` | `car` |
| 0x18 | 0x4 | `float` | `timeAccumulator` |
| 0x20 | 0x80 | `Curve` | `valueCurve` |
| 0xa0 | 0x4 | `unsigned int` | `currentMode` |
| 0xa4 | 0x4 | `float` | `currentValue` |

| method | signature | virtual |
|---|---|---|
| `~ABS` | `void ()` |  |
| `init` | `void (Car *)` |  |
| `step` | `void (float)` |  |
| `cycleMode` | `void (int)` |  |
| `getCurrentMode` | `std::pair<unsigned int,unsigned int> ()` |  |
| `isInAction` | `bool ()` |  |
| `ABS` | `void (const ABS &)` |  |
| `ABS` | `void ()` |  |
| `operator=` | `ABS & (const ABS &)` |  |
| `__vecDelDtor` | `void * (unsigned int)` |  |

### `ActiveActuator` (class, size 0x18 = 24, type index 0x1d1b2)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x4 | `float` | `targetTravel` |
| 0x4 | 0x14 | `PIDController` | `pid` |

| method | signature | virtual |
|---|---|---|
| `ActiveActuator` | `void ()` |  |
| `~ActiveActuator` | `void ()` |  |
| `eval` | `float (float, float)` |  |
| `setPID` | `void (float, float, float)` |  |
| `__vecDelDtor` | `void * (unsigned int)` |  |

### `AIDriverDrag` (class, size 0x118 = 280, type index 0x190f6)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x18 | `ICarControlsProvider` | *(base class)* |
| 0x18 | 0x4 | `float` | `push` |
| 0x20 | 0x70 | `InterpolatingSpline` | `spline` |
| 0x90 | 0x8 | `Car *` | `car` |
| 0x98 | 0x14 | `PIDController` | `pidSteer` |
| 0xac | 0x14 | `PIDController` | `pidBrake` |
| 0xc0 | 0x14 | `PIDController` | `pidGas` |
| 0xd4 | 0x4 | `float` | `steerSignal` |
| 0xd8 | 0x4 | `float` | `gasSignal` |
| 0xdc | 0x4 | `float` | `brakeSignal` |
| 0xe0 | 0x4 | `int` | `changeUpRPM` |
| 0xe4 | 0x4 | `int` | `changeDnRPM` |
| 0xe8 | 0x4 | `float` | `steerGain` |
| 0xec | 0x4 | `float` | `steerMinLookahead` |
| 0xf0 | 0x4 | `float` | `gasBrakeLookahead` |
| 0xf8 | 0x8 | `double` | `startTime` |
| 0x100 | 0x4 | `float` | `normalizedSplinePosition` |
| 0x104 | 0x4 | `float` | `targetOffset` |
| 0x108 | 0x4 | `float` | `oldSteer` |
| 0x10c | 0x4 | `float` | `understeerSteerCorrection` |
| 0x110 | 0x4 | `const float` | `maxPush` |
| 0x114 | 0x4 | `float` | `slipRatioLimit` |

| method | signature | virtual |
|---|---|---|
| `AIDriverDrag` | `void (const AIDriverDrag &)` |  |
| `AIDriverDrag` | `void (Car *)` |  |
| `~AIDriverDrag` | `void ()` | virtual |
| `acquireControls` | `void (CarControls *, float, CarControlsInput *)` | virtual |
| `getAction` | `bool (DriverActions)` | virtual |
| `sendFF` | `void (float, float, float)` | virtual |
| `getName` | `const char * ()` | virtual |
| `getFFGlobalGain` | `float ()` | virtual |
| `setStartTime` | `void (double)` | intro virtual @0x60 |
| `isDeviceConnected` | `bool ()` | virtual |
| `timeToStart` | `float ()` |  |
| `stepGasBrakeStart` | `void ()` |  |
| `stepGears` | `void (float, CarControls *)` |  |
| `stepSteer` | `void (float)` |  |
| `stepGasBrake` | `void (float)` |  |
| `getSteerAtDistance` | `float (float)` |  |
| `__vecDelDtor` | `void * (unsigned int)` | intro virtual @0x0 |

### `DRSManager` (class, size 0x38 = 56, type index 0x12e76)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x18 | `std::vector<DRSDetection,std::allocator<DRSDetection> >` | `detections` |
| 0x18 | 0x8 | `PhysicsEngine &` | `engine` |
| 0x20 | 0x18 | `std::vector<DRSZone,std::allocator<DRSZone> >` | `zones` |

| method | signature | virtual |
|---|---|---|
| `DRSManager` | `void (const DRSManager &)` |  |
| `DRSManager` | `void (PhysicsEngine &)` |  |
| `~DRSManager` | `void ()` |  |
| `step` | `void (float)` |  |
| `setZones` | `void (std::vector<DRSZone,std::allocator<DRSZone> > &)` |  |
| `isDRSAvailable` | `bool (const Car &)` |  |
| `hasDRSZones` | `bool ()` |  |
| `wasRaceSwitchedOn` | `bool (const Car &)` |  |
| `isZoneAvailable` | `bool (const Car &, int)` |  |
| `__vecDelDtor` | `void * (unsigned int)` |  |

### `DynamicController` (class, size 0x28 = 40, type index 0x7236)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x8 | `Car *` | `car` |
| 0x8 | 0x18 | `std::vector<DynamicControllerStage,std::allocator<DynamicControllerStage> >` | `stages` |
| 0x20 | 0x1 | `bool` | `ready` |

| method | signature | virtual |
|---|---|---|
| `DynamicController` | `void (const DynamicController &)` |  |
| `DynamicController` | `void ()` |  |
| `DynamicController` | `void (Car *, const std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> > &)` |  |
| `~DynamicController` | `void ()` |  |
| `eval` | `float ()` |  |
| `getOversteerFactor` | `float (Car *)` | static |
| `getRearSpeedRatio` | `float (Car *)` | static |
| `getInput` | `float (DynamicControllerInput)` |  |
| `isReady` | `bool ()` |  |
| `operator=` | `DynamicController & (const DynamicController &)` |  |
| `__vecDelDtor` | `void * (unsigned int)` |  |

### `Engine` (struct, size 0x3e8 = 1000, type index 0x78d8)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x8 | vtable | *(vfptr)* |
| 0x8 | 0x128 | `acEngineData` | `data` |
| 0x130 | 0x18 | `EngineStatus` | `status` |
| 0x148 | 0x4 | `float` | `coastTorqueMultiplier` |
| 0x14c | 0x4 | `float` | `limiterMultiplier` |
| 0x150 | 0x4 | `float` | `fuelPressure` |
| 0x154 | 0x4 | `float` | `bov` |
| 0x158 | 0x18 | `std::vector<Turbo,std::allocator<Turbo> >` | `turbos` |
| 0x170 | 0x1 | `bool` | `isEngineStallEnabled` |
| 0x174 | 0x4 | `float` | `starterTorque` |
| 0x178 | 0x4 | `float` | `rpmDamageThreshold` |
| 0x17c | 0x4 | `float` | `restrictor` |
| 0x180 | 0x28 | `PushToPass` | `p2p` |
| 0x1a8 | 0x18 | `std::vector<ITorqueGenerator *,std::allocator<ITorqueGenerator *> >` | `torqueGenerators` |
| 0x1c0 | 0x18 | `std::vector<ICoastGenerator *,std::allocator<ICoastGenerator *> >` | `coastGenerators` |
| 0x1d8 | 0x1 | `bool` | `turboAdjustableFromCockpit` |
| 0x1dc | 0x10 | `SACEngineInput` | `lastInput` |
| 0x1ec | 0x4 | `int` | `defaultEngineLimiter` |
| 0x1f0 | 0x4 | `float` | `inertia` |
| 0x1f4 | 0x4 | `int` | `limiterOn` |
| 0x1f8 | 0x4 | `float` | `electronicOverride` |
| 0x1fc | 0x4 | `float` | `maxPowerW_Dynamic` |
| 0x200 | 0x4 | `float` | `maxPowerW` |
| 0x204 | 0x4 | `float` | `maxTorqueNM` |
| 0x208 | 0x4 | `float` | `maxPowerRPM` |
| 0x20c | 0x4 | `float` | `maxTorqueRPM` |
| 0x210 | 0x8 | `PhysicsEngine *` | `physicsEngine` |
| 0x218 | 0x80 | `Curve` | `throttleResponseCurve` |
| 0x298 | 0x80 | `Curve` | `throttleResponseCurveMax` |
| 0x318 | 0x4 | `float` | `throttleResponseCurveMaxRef` |
| 0x31c | 0x4 | `float` | `gasUsage` |
| 0x320 | 0x8 | `double` | `lifeLeft` |
| 0x328 | 0x4 | `float` | `turboBoostDamageThreshold` |
| 0x32c | 0x4 | `float` | `turboBoostDamageK` |
| 0x330 | 0x4 | `float` | `rpmDamageK` |
| 0x334 | 0x4 | `float` | `bovThreshold` |
| 0x338 | 0x8 | `Car *` | `car` |
| 0x340 | 0x18 | `std::vector<TurboDynamicController,std::allocator<TurboDynamicController> >` | `turboControllers` |
| 0x358 | 0x4 | `float` | `gasCoastOffset` |
| 0x360 | 0x80 | `Curve` | `gasCoastOffsetCurve` |
| 0x3e0 | 0x4 | `int` | `coastSettingsDefaultIndex` |
| 0x3e4 | 0x4 | `int` | `coastEntryRpm` |

| method | signature | virtual |
|---|---|---|
| `Engine` | `void (const Engine &)` |  |
| `Engine` | `void ()` |  |
| `~Engine` | `void ()` |  |
| `init` | `bool (const char *)` | intro virtual @0x0 |
| `init` | `void (Car *)` |  |
| `addTorqueGenerator` | `void (ITorqueGenerator *)` |  |
| `addCoastGenerator` | `void (ICoastGenerator *)` |  |
| `setTurboBoostLevel` | `void (float)` |  |
| `getTurboBoostLevel` | `float ()` |  |
| `step` | `void (SACEngineInput &, float)` |  |
| `getLimiterRPM` | `int ()` | intro virtual @0x8 |
| `isLimiterOn` | `bool ()` | intro virtual @0x10 |
| `getAngularInertia` | `float ()` |  |
| `setElectronicOverride` | `void (float)` |  |
| `getElectronicOverride` | `float ()` |  |
| `getMaxPowerW` | `float ()` |  |
| `getMaxTorqueNM` | `float ()` |  |
| `getMaxPowerRPM` | `float ()` |  |
| `getMaxTorqueRPM` | `float ()` |  |
| `getTorqueAtRPM` | `float (float, float)` |  |
| `getDefaultEngineLimiter` | `int ()` |  |
| `reset` | `void ()` |  |
| `getGasUsage` | `float ()` |  |
| `getLifeLeft` | `float ()` |  |
| `setLifeLeft` | `void (float)` |  |
| `isTurboAdjustableFromCockpit` | `bool ()` |  |
| `getMaxTurboBoost` | `float (bool)` |  |
| `getSafeTurboLevel` | `float ()` |  |
| `blowUp` | `void ()` |  |
| `getThrottleResponseGas` | `float (const float, const float)` |  |
| `getCoastSettingsCount` | `int ()` |  |
| `setCoastSettings` | `void (int)` |  |
| `getCoastSettingsIndex` | `int ()` |  |
| `hasTurboControllers` | `bool ()` |  |
| `stepP2P` | `void (float)` |  |
| `loadINI` | `void ()` |  |
| `precalculatePowerAndTorque` | `void ()` |  |
| `stepTurbos` | `void ()` |  |
| `loadCoastSettings` | `CoastSettings (INIReader &, const std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> > &)` |  |
| `operator=` | `Engine & (const Engine &)` |  |
| `__vecDelDtor` | `void * (unsigned int)` |  |

### `AeroMap` (struct, size 0x70 = 112, type index 0x9939)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x4 | `float` | `referenceArea` |
| 0x4 | 0x4 | `float` | `CD` |
| 0x8 | 0x4 | `float` | `CL` |
| 0xc | 0x4 | `float` | `frontShare` |
| 0x10 | 0x4 | `float` | `CDX` |
| 0x14 | 0x4 | `float` | `CDY` |
| 0x18 | 0x4 | `float` | `CDA` |
| 0x20 | 0x8 | `IRigidBody *` | `carBody` |
| 0x28 | 0x4 | `float` | `dynamicCD` |
| 0x2c | 0x4 | `float` | `dynamicCL` |
| 0x30 | 0x4 | `float` | `airDensity` |
| 0x38 | 0x18 | `std::vector<Wing,std::allocator<Wing> >` | `wings` |
| 0x50 | 0xc | `vec3f` | `frontApplicationPoint` |
| 0x5c | 0xc | `vec3f` | `rearApplicationPoint` |
| 0x68 | 0x8 | `Car *` | `car` |

| method | signature | virtual |
|---|---|---|
| `~AeroMap` | `void ()` |  |
| `init` | `void (Car *, const vec3f &, const vec3f &, std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> >)` |  |
| `step` | `void (float)` |  |
| `getWingStatus` | `std::vector<WingState,std::allocator<WingState> > ()` |  |
| `getCurrentLiftKG` | `float ()` |  |
| `getCurrentDragKG` | `float ()` |  |
| `addDrag` | `void (const vec3f &)` |  |
| `addLift` | `void (const vec3f &)` |  |
| `loadINI` | `void (const std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> > &)` |  |
| `AeroMap` | `void (const AeroMap &)` |  |
| `AeroMap` | `void ()` |  |
| `operator=` | `AeroMap & (const AeroMap &)` |  |
| `__vecDelDtor` | `void * (unsigned int)` |  |

### `AIDriver` (class, size 0x3e8 = 1000, type index 0x181c9)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x18 | `ICarControlsProvider` | *(base class)* |
| 0x18 | 0x4 | `const float` | `STRAIGHT_RADIUS` |
| 0x1c | 0x4 | `float` | `aggression` |
| 0x20 | 0x4 | `float` | `steerMinLookahead` |
| 0x24 | 0x4 | `float` | `gasBrakeLookahead` |
| 0x28 | 0x4 | `float` | `basePush` |
| 0x2c | 0x18 | `AIBrakePointData` | `brakePoint` |
| 0x44 | 0xc | `vec3f` | `steerTarget` |
| 0x50 | 0x14 | `PIDController` | `pidSteer` |
| 0x64 | 0x4 | `float` | `steerGain` |
| 0x68 | 0x4 | `SplineSelection` | `splineSelection` |
| 0x6c | 0x4 | `float` | `brakeHintBase` |
| 0x70 | 0x4 | `float` | `brakeHintLive` |
| 0x74 | 0x4 | `float` | `changeUpRPM` |
| 0x78 | 0x4 | `float` | `changeDnPerc` |
| 0x7c | 0x1 | `bool` | `requestPitStop` |
| 0x80 | 0x4 | `float` | `nextCarModifier` |
| 0x88 | 0x30 | `HumanizeData` | `humanize` |
| 0xb8 | 0x4 | `float` | `distToNextCorner` |
| 0xbc | 0x4 | `float` | `aeroHint` |
| 0xc0 | 0x4 | `float` | `tyresHint` |
| 0xc4 | 0x4 | `float` | `understeerFactor` |
| 0xc8 | 0x4 | `float` | `prjDNRPM` |
| 0xd0 | 0x8 | `double` | `timeToStart` |
| 0xd8 | 0x4 | `float` | `kerbModifier` |
| 0xdc | 0x4 | `float` | `outsideOffset` |
| 0xe0 | 0x4 | `float` | `mongolinoMaxGas` |
| 0xe4 | 0x50 | `float[20]` | `genome` |
| 0x134 | 0x1 | `bool` | `useMagicForces` |
| 0x138 | 0x4 | `float` | `understeerHint` |
| 0x13c | 0x4 | `float` | `liveOffset` |
| 0x140 | 0x4 | `float` | `offsetDistFromCorner` |
| 0x144 | 0x4 | `float` | `ultraGrip` |
| 0x148 | 0x8 | `double` | `lastGearUPChangeTime` |
| 0x150 | 0x8 | `double` | `lastGearDNChangeTime` |
| 0x158 | 0x1 | `bool` | `isChangingUp` |
| 0x159 | 0x1 | `bool` | `isRetiring` |
| 0x160 | 0x18 | `AISinOffsetData` | `sinOffsetData` |
| 0x178 | 0x8 | `double` | `reactionTime` |
| 0x180 | 0x4 | `float` | `oldSteer` |
| 0x184 | 0x4 | `float` | `targetSpeed` |
| 0x188 | 0x4 | `unsigned int` | `startTime` |
| 0x190 | 0x8 | `double` | `avgSpeed` |
| 0x198 | 0x4 | `float` | `requestedLane` |
| 0x19c | 0x4 | `float` | `dynamicPush` |
| 0x1a0 | 0x4 | `int` | `stepCount` |
| 0x1a4 | 0x4 | `int` | `freqCounter` |
| 0x1a8 | 0x8 | `Car *` | `car` |
| 0x1b0 | 0x1 | `bool` | `isReactingSlow` |
| 0x1b4 | 0x8 | `AITurboStrategy` | `turbo` |
| 0x1c0 | 0x18 | `RaceEngineer` | `engineer` |
| 0x1d8 | 0x4 | `float` | `autoBrakeAdjust` |
| 0x1dc | 0x1 | `bool` | `isSteeringToPit` |
| 0x1e0 | 0x4 | `float` | `dangerPush` |
| 0x1e4 | 0x4 | `float` | `wingVariation` |
| 0x1e8 | 0x18 | `std::vector<AIKersArea,std::allocator<AIKersArea> >` | `kersAreas` |
| 0x200 | 0x4 | `float` | `kersAccum` |
| 0x204 | 0x4 | `float` | `tyreStopMinValue` |
| 0x208 | 0x10 | `float[4]` | `tyreStopMinValueVKM` |
| 0x218 | 0x8 | `AISplineRecorder *` | `aiSplineRecorder` |
| 0x220 | 0x8 | `AISpline *` | `currentSpline` |
| 0x228 | 0x4 | `float` | `gasRequest` |
| 0x22c | 0x4 | `float` | `brakeRequest` |
| 0x230 | 0x4 | `float` | `steerRequest` |
| 0x234 | 0x1 | `bool` | `pitLaneStartFlag` |
| 0x238 | 0x4 | `float` | `currentOffset` |
| 0x23c | 0x4 | `float` | `desiredOffset` |
| 0x240 | 0x54 | `AISplinePayload` | `currentPayload` |
| 0x294 | 0x4 | `int` | `lapsToComplete` |
| 0x298 | 0x8 | `double` | `timeToStartRevvingAtStart` |
| 0x2a0 | 0x1 | `bool` | `raceStartFlag` |
| 0x2a4 | 0x4 | `int` | `runLapCounter` |
| 0x2a8 | 0x18 | `std::vector<AIOpponentData,std::allocator<AIOpponentData> >` | `opponentData` |
| 0x2c0 | 0x18 | `std::vector<AIBrakeObstacle,std::allocator<AIBrakeObstacle> >` | `brakeObstacles` |
| 0x2d8 | 0x4 | `float` | `gasApexDelay` |
| 0x2dc | 0x4 | `int` | `preferredCompound` |
| 0x2e0 | 0x1 | `bool` | `hasChoosenTyres` |
| 0x2e8 | 0x28 | `AIBrakeProfiler` | `brakeProfiler` |
| 0x310 | 0x4 | `float` | `accidentStopCounter` |
| 0x318 | 0x10 | `std::map<std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> >,TyreCompoundStrategy,std::less<std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> > >,std::allocator<std::pair<std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> > const ,TyreCompoundStrategy> > >` | `tyreStrategies` |
| 0x328 | 0x20 | `SessionInfo` | `currentSessionInfo` |
| 0x348 | 0x4 | `float` | `locNpos` |
| 0x34c | 0x4 | `int` | `currentPitLineIndex` |
| 0x350 | 0x4 | `float` | `splineTargetSpeed` |
| 0x354 | 0x4 | `float` | `oversteerTCMult` |
| 0x358 | 0x8 | `float[2]` | `minForwardSides` |
| 0x360 | 0x1 | `bool` | `isEngaged` |
| 0x364 | 0x18 | `AIVariation` | `aiVariation` |
| 0x37c | 0x4 | `float` | `engagedPush` |
| 0x380 | 0x1 | `bool` | `useAbs` |
| 0x388 | 0x40 | `AISetup` | `aiSetup` |
| 0x3c8 | 0x8 | `double` | `lastDRSActivationTime` |
| 0x3d0 | 0x10 | `float[4]` | `smoothLoads` |
| 0x3e0 | 0x4 | `float` | `aggressionHint` |
| 0x3e4 | 0x4 | `float` | `targetSteerFinal` |

| method | signature | virtual |
|---|---|---|
| `AIDriver` | `void (const AIDriver &)` |  |
| `AIDriver` | `void (Car *)` |  |
| `~AIDriver` | `void ()` | virtual |
| `acquireControls` | `void (CarControls *, float, CarControlsInput *)` | virtual |
| `sendFF` | `void (float, float, float)` | virtual |
| `getName` | `const char * ()` | virtual |
| `getBrakeTargetSpeed` | `float ()` |  |
| `getTargetSpeed` | `float ()` |  |
| `getCurrentOffset` | `float ()` |  |
| `getFFGlobalGain` | `float ()` | virtual |
| `getAction` | `bool (DriverActions)` | virtual |
| `getOutsideOffset` | `float ()` |  |
| `getChangeDownRPM` | `int ()` |  |
| `getLateralPush` | `float ()` |  |
| `getSteerRequest` | `float ()` |  |
| `setUltraGrip` | `void (float)` |  |
| `getUltraGrip` | `float ()` |  |
| `isDeviceConnected` | `bool ()` | virtual |
| `getLiveOffset` | `float ()` |  |
| `getOffsetDistFromCorner` | `float ()` |  |
| `getGenomeAtNSP` | `float (float)` |  |
| `initSetup` | `void ()` |  |
| `stepTurbo` | `void (float)` |  |
| `onNewSession` | `void (SessionInfo)` |  |
| `getDistanceToNextCorner` | `float (float)` |  |
| `getLateralOffsetFromSpline` | `float (AISpline *)` |  |
| `stepSteer` | `void (float)` |  |
| `stepGasBrake` | `void (float)` |  |
| `getSteerAtDistance` | `float (float, AISpline *, AISplinePayload *, float)` |  |
| `stepGears` | `void (float, CarControls *)` |  |
| `getLABraking` | `float ()` |  |
| `stepHelpingHand` | `void ()` |  |
| `updateCurrentSplinePos` | `void ()` |  |
| `stepGasBrakeStart` | `void ()` |  |
| `stepCarsAwareness2` | `void (float)` |  |
| `stepDRS` | `void (CarControls *, float)` |  |
| `getLookAhead` | `float (const float, const float)` |  |
| `stepSinOffset` | `void (float)` |  |
| `stepSuperhuman` | `void (CarControls *, float)` |  |
| `onLapCompleted` | `void (const OnLapCompletedEvent &)` |  |
| `stepSplineSelection` | `void (float)` |  |
| `hasSectionStartedWithReaction` | `bool ()` |  |
| `selectTimeStartTime` | `void ()` |  |
| `stepPitLaneMode` | `void (float)` |  |
| `generatePitlaneWait` | `void ()` |  |
| `stepHumanizer` | `void (float)` |  |
| `getPushedSpeed` | `float (float, float)` |  |
| `getPushedSpeed` | `float (float)` |  |
| `sideToOffset` | `float (float)` |  |
| `getTimeToCollision` | `float (Car *, float)` |  |
| `setCurrentLane` | `void (float)` |  |
| `isLaneAvailableToAttackCar` | `bool (float, Car *)` |  |
| `getDistanceToApex` | `float (float, float)` |  |
| `updateTyres` | `void ()` |  |
| `getCornerRadiusHint` | `float (float, float, float, float)` |  |
| `findTyreForQualify` | `int ()` |  |
| `initTyreStrategies` | `void ()` |  |
| `generatePitStopStrategy` | `void (int)` |  |
| `getEngagedDesiredOffset` | `float (float, float, float, float *, float, float, float, float)` |  |
| `getClosestFollowingCarTTI` | `float ()` |  |
| `calcMinForwardSides` | `void (float)` |  |
| `stepPushVariations` | `void (float)` |  |
| `stepSetup` | `void (float)` |  |
| `stepP2P` | `void (float)` |  |
| `stepKers` | `void (CarControls *, float)` |  |
| `__vecDelDtor` | `void * (unsigned int)` | intro virtual @0x0 |

### `AISpline` (class, size 0xe0 = 224, type index 0xdc53)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x8 | vtable | *(vfptr)* |
| 0x8 | 0x4 | `unsigned int` | `lapTime` |
| 0x10 | 0x20 | `std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> >` | `filename` |
| 0x30 | 0x4 | `int` | `version` |
| 0x38 | 0x18 | `std::vector<AIStraightData,std::allocator<AIStraightData> >` | `straights` |
| 0x50 | 0x70 | `InterpolatingSpline` | `spline` |
| 0xc0 | 0x18 | `std::vector<AISplinePayload,std::allocator<AISplinePayload> >` | `payloads` |
| 0xd8 | 0x4 | `float` | `straightFactor` |

| method | signature | virtual |
|---|---|---|
| `AISpline` | `void (const AISpline &)` |  |
| `AISpline` | `void ()` |  |
| `~AISpline` | `void ()` | intro virtual @0x0 |
| `getBaseSpline` | `InterpolatingSpline & ()` |  |
| `addPoint` | `void (const vec3f &, const AISplinePayload &)` |  |
| `pointsCount` | `unsigned int ()` |  |
| `getLastPoint` | `vec3f ()` |  |
| `clear` | `void ()` |  |
| `nextPoint` | `vec3f (const vec3f &, float, int &)` |  |
| `nextPoint` | `vec3f (const unsigned int, float)` |  |
| `payloadAtSplineIndex` | `AISplinePayload (const unsigned int)` |  |
| `payloadAtPosition` | `AISplinePayload (float)` |  |
| `setPayloadAtSplineIndex` | `void (const unsigned int, AISplinePayload)` |  |
| `save` | `void (std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> >)` |  |
| `load` | `void (const std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> > &)` |  |
| `loadFast` | `void (const std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> > &)` |  |
| `buildSides` | `void (IRayTrackCollisionProvider *)` |  |
| `calculateRadius` | `void (int)` |  |
| `closeSmooth` | `void ()` |  |
| `adjustPayloadEndpoint` | `void (const int)` |  |
| `printPayloads` | `void ()` |  |
| `buildGrid` | `void ()` |  |
| `getPayloadsCount` | `unsigned int ()` |  |
| `cleanSpline` | `void ()` |  |
| `calculateNormals` | `void (IRayTrackCollisionProvider *)` |  |
| `getLanePoint` | `vec3f (float, float)` |  |
| `getPointWithOffset` | `vec3f (float, float, float)` |  |
| `getPointWithOffset` | `vec3f (float, float, float, const AISplinePayload &)` |  |
| `getCornerRadiusAt` | `float (float, float, float, float)` |  |
| `getCornerRadiusAtLane` | `float (float, float, float)` |  |
| `getSlimPayloadAt` | `void (float, AISplineSlimPayload &)` |  |
| `getDistToCornerFwd` | `float (float, float, float)` |  |
| `getDistToCornerRev` | `float (float, float, float)` |  |
| `initPitlane` | `void (IRayTrackCollisionProvider *)` |  |
| `isRadiusOpening` | `bool (float, float)` |  |
| `getSidesAtPos` | `void (float, float *, bool)` |  |
| `getStraightFactor` | `float ()` |  |
| `isInStraight` | `int (float)` |  |
| `loadVersion6` | `void (std::basic_ifstream<char,std::char_traits<char> > &)` |  |
| `loadVersion7` | `void (std::basic_ifstream<char,std::char_traits<char> > &)` |  |
| `getPayloadIndices` | `void (float, unsigned int *, unsigned int *, float *)` |  |
| `initStraights` | `void (float)` |  |
| `getStraightDataFromIndex` | `bool (int, AIStraightData &, float)` |  |
| `operator=` | `AISpline & (const AISpline &)` |  |
| `__local_vftable_ctor_closure` | `void ()` |  |
| `__vecDelDtor` | `void * (unsigned int)` | intro virtual @0x0 |

### `AISplineRecorder` (class, size 0x448 = 1096, type index 0x128ec)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x8 | vtable | *(vfptr)* |
| 0x8 | 0x1 | `bool` | `isActive` |
| 0x10 | 0xe0 | `AISpline` | `splineCurrent` |
| 0xf0 | 0xe0 | `AISpline` | `bestLapSpline` |
| 0x1d0 | 0xe0 | `AISpline` | `pitLaneSpline` |
| 0x2b0 | 0x70 | `InterpolatingSpline` | `leftSpline` |
| 0x320 | 0x70 | `InterpolatingSpline` | `rightSpline` |
| 0x390 | 0x8 | `PhysicsEngine *` | `physicsEngine` |
| 0x398 | 0x4 | `float` | `recordingStep` |
| 0x39c | 0x1 | `bool` | `isSaveNeeded` |
| 0x3a0 | 0x8 | `Track &` | `track` |
| 0x3a8 | 0x8 | `Car *` | `car` |
| 0x3b0 | 0x1 | `bool` | `isRecordingPitlane` |
| 0x3b8 | 0x28 | `ThreadMutex` | `mutex` |
| 0x3e0 | 0x4 | `float` | `pitLaneSplineAttachPoint` |
| 0x3e8 | 0x18 | `std::vector<AISplineHint,std::allocator<AISplineHint> >` | `hints` |
| 0x400 | 0x18 | `std::vector<AISplineHint,std::allocator<AISplineHint> >` | `hintsBrake` |
| 0x418 | 0x18 | `std::vector<AISplineDanger,std::allocator<AISplineDanger> >` | `hintsDanger` |
| 0x430 | 0x18 | `std::vector<AISplineHint,std::allocator<AISplineHint> >` | `hintsMaxSpeed` |

| method | signature | virtual |
|---|---|---|
| `AISplineRecorder` | `void (const AISplineRecorder &)` |  |
| `AISplineRecorder` | `void (PhysicsEngine *, Track &)` |  |
| `~AISplineRecorder` | `void ()` | intro virtual @0x0 |
| `step` | `void (float)` |  |
| `getBestLapSpline` | `AISpline * ()` |  |
| `getPitLaneSpline` | `AISpline * ()` |  |
| `getLeftSpline` | `const InterpolatingSpline & ()` |  |
| `getRightSpline` | `const InterpolatingSpline & ()` |  |
| `save` | `void (bool)` |  |
| `beginPitLaneSpline` | `void ()` |  |
| `endPitLaneSpline` | `void ()` |  |
| `startRecording` | `void ()` |  |
| `getPitLaneSplineAttachPoint` | `float ()` |  |
| `onLapCompleted` | `void (const OnLapCompletedEvent &)` |  |
| `getHintAtSplinePos` | `float (float)` |  |
| `getBrakeHintAtSplinePos` | `float (float)` |  |
| `getDangerAtSplinePos` | `bool (float, float *, float *)` |  |
| `getMaxSpeedHintAtSplinePos` | `float (float)` |  |
| `computeAdditionalPayloadInfo` | `void (AISpline &)` |  |
| `load` | `void ()` |  |
| `loadPitLaneSpline` | `void ()` |  |
| `recomputeSidesFromCsv` | `void ()` |  |
| `loadSideSpline` | `void (InterpolatingSpline &, std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> >)` |  |
| `loadHints` | `void ()` |  |
| `__vecDelDtor` | `void * (unsigned int)` | intro virtual @0x0 |

### `AntirollBar` (struct, size 0x48 = 72, type index 0x9b13)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x8 | `IRigidBody *` | `carBody` |
| 0x8 | 0x10 | `ISuspension *[2]` | `hubs` |
| 0x18 | 0x28 | `DynamicController` | `ctrl` |
| 0x40 | 0x4 | `float` | `k` |

| method | signature | virtual |
|---|---|---|
| `~AntirollBar` | `void ()` |  |
| `init` | `void (IRigidBody *, ISuspension * *)` |  |
| `step` | `void (float)` |  |
| `AntirollBar` | `void (const AntirollBar &)` |  |
| `AntirollBar` | `void ()` |  |
| `operator=` | `AntirollBar & (const AntirollBar &)` |  |
| `__vecDelDtor` | `void * (unsigned int)` |  |

### `AutoBlip` (struct, size 0xa8 = 168, type index 0x9aea)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x1 | `bool` | `isActive` |
| 0x8 | 0x8 | `Car *` | `car` |
| 0x10 | 0x80 | `Curve` | `blipProfile` |
| 0x90 | 0x8 | `double` | `blipStartTime` |
| 0x98 | 0x1 | `bool` | `isElectronic` |
| 0xa0 | 0x8 | `double` | `blipPerformTime` |

| method | signature | virtual |
|---|---|---|
| `~AutoBlip` | `void ()` |  |
| `init` | `void (Car *)` |  |
| `step` | `void (float)` |  |
| `loadINI` | `void (std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> >)` |  |
| `AutoBlip` | `void (const AutoBlip &)` |  |
| `AutoBlip` | `void ()` |  |
| `operator=` | `AutoBlip & (const AutoBlip &)` |  |
| `__vecDelDtor` | `void * (unsigned int)` |  |

### `Autoclutch` (struct, size 0x1a8 = 424, type index 0x6d50)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x4 | `float` | `rpmMin` |
| 0x4 | 0x4 | `float` | `rpmMax` |
| 0x8 | 0x4 | `float` | `clutchSpeed` |
| 0xc | 0x1 | `bool` | `useAutoOnStart` |
| 0xd | 0x1 | `bool` | `useAutoOnChange` |
| 0xe | 0x1 | `bool` | `isForced` |
| 0x10 | 0x8 | `Car *` | `car` |
| 0x18 | 0x88 | `ClutchSequence` | `clutchSequence` |
| 0xa0 | 0x80 | `Curve` | `upshiftProfile` |
| 0x120 | 0x80 | `Curve` | `downshiftProfile` |
| 0x1a0 | 0x4 | `float` | `clutchValueSignal` |

| method | signature | virtual |
|---|---|---|
| `~Autoclutch` | `void ()` |  |
| `init` | `void (Car *)` |  |
| `step` | `void (float)` |  |
| `onGearRequest` | `void (const OnGearRequestEvent &)` |  |
| `isInChangeSequence` | `bool ()` |  |
| `setDownshiftProfile` | `void (Curve &)` |  |
| `getDownshiftSequenceDuration` | `float ()` |  |
| `stepSequence` | `void (float)` |  |
| `loadINI` | `void (std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> >)` |  |
| `Autoclutch` | `void (const Autoclutch &)` |  |
| `Autoclutch` | `void ()` |  |
| `operator=` | `Autoclutch & (const Autoclutch &)` |  |
| `__vecDelDtor` | `void * (unsigned int)` |  |

### `AutoShifter` (struct, size 0x28 = 40, type index 0x9af2)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x1 | `bool` | `isActive` |
| 0x4 | 0x4 | `int` | `changeUpRpm` |
| 0x8 | 0x4 | `int` | `changeDnRpm` |
| 0xc | 0x4 | `float` | `slipThreshold` |
| 0x10 | 0x8 | `Car *` | `car` |
| 0x18 | 0x1 | `bool` | `butGearUp` |
| 0x19 | 0x1 | `bool` | `butGearDn` |
| 0x1c | 0x4 | `float` | `gasCutoff` |
| 0x20 | 0x4 | `float` | `gasCutoffTime` |

| method | signature | virtual |
|---|---|---|
| `~AutoShifter` | `void ()` |  |
| `init` | `void (Car *)` |  |
| `step` | `void (float)` |  |
| `loadINI` | `void ()` |  |
| `AutoShifter` | `void ()` |  |
| `__vecDelDtor` | `void * (unsigned int)` |  |

### `BrakeSystem` (struct, size 0x3f0 = 1008, type index 0x7324)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x4 | `float` | `frontBias` |
| 0x4 | 0x4 | `float` | `brakePowerMultiplier` |
| 0x8 | 0x4 | `float` | `electronicOverride` |
| 0xc | 0x4 | `float` | `handBrakeTorque` |
| 0x10 | 0x4 | `float` | `ebbInstant` |
| 0x18 | 0x240 | `BrakeDisc[4]` | `discs` |
| 0x258 | 0x4 | `float` | `limitDown` |
| 0x25c | 0x4 | `float` | `limitUp` |
| 0x260 | 0x4 | `float` | `rearCorrectionTorque` |
| 0x268 | 0x8 | `Car *` | `car` |
| 0x270 | 0x4 | `float` | `brakePower` |
| 0x274 | 0x4 | `float` | `biasOverride` |
| 0x278 | 0x1 | `bool` | `hasCockpitBias` |
| 0x27c | 0x4 | `float` | `biasStep` |
| 0x280 | 0x4 | `EBBMode` | `ebbMode` |
| 0x284 | 0x4 | `float` | `ebbFrontMultiplier` |
| 0x288 | 0x30 | `SteerBrake` | `steerBrake` |
| 0x2b8 | 0x1 | `bool` | `hasBrakeTempsData` |
| 0x2c0 | 0x108 | `std::basic_ofstream<char,std::char_traits<char> >` | `tempRunFile` |
| 0x3c8 | 0x28 | `DynamicController` | `ebbController` |

| method | signature | virtual |
|---|---|---|
| `init` | `void (Car *)` |  |
| `step` | `void (float)` |  |
| `getBrakePower` | `float ()` |  |
| `setFrontBias` | `void (float)` |  |
| `setManualFrontBias` | `void (int)` |  |
| `getFrontBias` | `float ()` |  |
| `reset` | `void ()` |  |
| `isUsingEBB` | `bool ()` |  |
| `activateTempRunFile` | `void (bool)` |  |
| `loadINI` | `void (std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> >)` |  |
| `stepTemps` | `void (float)` |  |
| `saveTempsRunFame` | `void ()` |  |
| `BrakeSystem` | `void (const BrakeSystem &)` |  |
| `BrakeSystem` | `void ()` |  |
| `~BrakeSystem` | `void ()` |  |
| `operator=` | `BrakeSystem & (const BrakeSystem &)` |  |
| `__vecDelDtor` | `void * (unsigned int)` |  |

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

### `Car` (class, size 0x3ea0 = 16032, type index 0x9203)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x8 | vtable | *(vfptr)* |
| 0x8 | 0x4 | `float` | `finalSteerAngleSignal` |
| 0xc | 0x4 | `float` | `powerClassIndex` |
| 0x10 | 0x18 | `Event<OnStepCompleteEvent>` | `evOnStepComplete` |
| 0x28 | 0x18 | `Event<OnControlsProviderChanged>` | `evOnControlsProviderChanged` |
| 0x40 | 0x18 | `Event<OnLapCompletedEvent>` | `evOnLapCompleted` |
| 0x58 | 0x18 | `Event<OnSectorSplitEvent>` | `evOnSectorSplit` |
| 0x70 | 0x18 | `Event<vec3f>` | `evOnForcedPositionCompleted` |
| 0x88 | 0x18 | `Event<std::pair<int,int> >` | `evOnTyreCompoundChanged` |
| 0xa0 | 0x18 | `Event<OnCollisionEvent>` | `evOnCollisionEvent` |
| 0xb8 | 0x18 | `Event<double>` | `evOnJumpStartEvent` |
| 0xd0 | 0x18 | `Event<std::pair<int,int> >` | `evOnPush2Pass` |
| 0xe8 | 0x4 | `float` | `carHalfWidth` |
| 0xec | 0x4 | `float` | `userFFGain` |
| 0xf0 | 0x1 | `bool` | `isRetired` |
| 0xf8 | 0x18 | `std::vector<std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> >,std::allocator<std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> > > >` | `tyreCompounds` |
| 0x110 | 0x8 | `void *` | `tag` |
| 0x118 | 0x8 | `IRigidBody *` | `body` |
| 0x120 | 0x8 | `IRigidBody *` | `fuelTankBody` |
| 0x128 | 0x8 | `IRigidBody *` | `rigidAxle` |
| 0x130 | 0x8 | `IJoint *` | `fuelTankJoint` |
| 0x138 | 0x8 | `PhysicsEngine *` | `ksPhysics` |
| 0x140 | 0x34 | `CarControls` | `controls` |
| 0x174 | 0x4 | `float` | `steerLock` |
| 0x178 | 0x4 | `float` | `steerRatio` |
| 0x17c | 0x4 | `float` | `steerLinearRatio` |
| 0x180 | 0x20 | `std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> >` | `unixName` |
| 0x1a0 | 0x20 | `std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> >` | `configName` |
| 0x1c0 | 0x20 | `std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> >` | `carDataPath` |
| 0x1e0 | 0x4 | `float` | `mass` |
| 0x1e4 | 0x4 | `float` | `ffMult` |
| 0x1e8 | 0xc | `vec3f` | `accG` |
| 0x1f8 | 0x98 | `TimeTransponder` | `transponder` |
| 0x290 | 0x80 | `CarColliderManager` | `colliderManager` |
| 0x310 | 0x648 | `Drivetrain` | `drivetrain` |
| 0x958 | 0xa8 | `ABS` | `abs` |
| 0xa00 | 0xa8 | `TractionControl` | `tractionControl` |
| 0xaa8 | 0x10 | `SpeedLimiter` | `speedLimiter` |
| 0xab8 | 0x70 | `AeroMap` | `aeroMap` |
| 0xb28 | 0x2160 | `Tyre[4]` | `tyres` |
| 0x2c88 | 0x18 | `std::vector<ISuspension *,std::allocator<ISuspension *> >` | `suspensions` |
| 0x2ca0 | 0x3f0 | `BrakeSystem` | `brakeSystem` |
| 0x3090 | 0x1a8 | `Autoclutch` | `autoClutch` |
| 0x3238 | 0x4 | `unsigned int` | `physicsGUID` |
| 0x3240 | 0x100 | `Telemetry` | `telemetry` |
| 0x3340 | 0xa8 | `AutoBlip` | `autoBlip` |
| 0x33e8 | 0x28 | `AutoShifter` | `autoShift` |
| 0x3410 | 0x18 | `GearChanger` | `gearChanger` |
| 0x3428 | 0x38 | `EDL` | `edl` |
| 0x3460 | 0x90 | `AntirollBar[2]` | `antirollBars` |
| 0x34f0 | 0x18 | `StabilityControl` | `stabilityControl` |
| 0x3508 | 0x8 | `double` | `lastCollisionTime` |
| 0x3510 | 0x50 | `DriftModeComponent` | `driftMode` |
| 0x3560 | 0x70 | `PerformanceMeter` | `performanceMeter` |
| 0x35d0 | 0x50 | `SetupManager` | `setupManager` |
| 0x3620 | 0x20 | `std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> >` | `screenName` |
| 0x3640 | 0x30 | `DRS` | `drs` |
| 0x3670 | 0xf8 | `Kers` | `kers` |
| 0x3768 | 0x2b0 | `ERS` | `ers` |
| 0x3a18 | 0x20 | `LapInvalidator` | `lapInvalidator` |
| 0x3a38 | 0x48 | `PenaltyManager` | `penaltyManager` |
| 0x3a80 | 0x1 | `bool` | `isGearboxLocked` |
| 0x3a81 | 0x1 | `bool` | `isGentleStopping` |
| 0x3a88 | 0x8 | `double` | `penaltyPerfTarget` |
| 0x3a90 | 0x40 | `mat44f` | `pitPosition` |
| 0x3ad0 | 0x28 | `SplineLocatorData` | `splineLocatorData` |
| 0x3af8 | 0x48 | `FuelLapEvaluator` | `fuelLapEvaluator` |
| 0x3b40 | 0xb0 | `HeaveSpring[2]` | `heaveSprings` |
| 0x3bf0 | 0x40 | `SteeringSystem` | `steeringSystem` |
| 0x3c30 | 0x8 | `double` | `lastCollisionWithCarTime` |
| 0x3c38 | 0x4 | `SuspensionType` | `suspensionTypeF` |
| 0x3c3c | 0x4 | `SuspensionType` | `suspensionTypeR` |
| 0x3c40 | 0x4 | `float` | `axleTorqueReaction` |
| 0x3c44 | 0x4 | `float` | `lastGyroFF` |
| 0x3c48 | 0x4 | `float` | `lastFF` |
| 0x3c4c | 0x4 | `float` | `lastPureMZFF` |
| 0x3c50 | 0x20 | `ThermalObject` | `water` |
| 0x3c70 | 0x4 | `float` | `steerAssist` |
| 0x3c74 | 0x1 | `bool` | `isRequestingPitStop` |
| 0x3c78 | 0x4 | `int` | `aiLapsToComplete` |
| 0x3c7c | 0x1 | `bool` | `lightsOn` |
| 0x3c80 | 0x28 | `CarCollisionBounds` | `bounds` |
| 0x3ca8 | 0x68 | `SlipStream` | `slipStream` |
| 0x3d10 | 0x4 | `TorqueModeEX` | `torqueModeEx` |
| 0x3d14 | 0x1 | `bool` | `isControlsLocked` |
| 0x3d18 | 0x8 | `double` | `lockControlsTime` |
| 0x3d20 | 0x1 | `bool` | `blackFlagged` |
| 0x3d28 | 0x8 | `double` | `penaltyTimeAccumulator` |
| 0x3d30 | 0x8 | `double` | `penaltyTime` |
| 0x3d38 | 0x4 | `float` | `expectedFuelPerLap` |
| 0x3d3c | 0x40 | `mat44f` | `meshColliderBodyMatrix` |
| 0x3d80 | 0x8 | `ICarControlsProvider *` | `controlsProvider` |
| 0x3d88 | 0xc | `vec3f` | `lastVelocity` |
| 0x3d94 | 0x4 | `int` | `sleepingFrames` |
| 0x3d98 | 0x4 | `float` | `mzCurrent` |
| 0x3d9c | 0xc | `vec3f` | `bodyInertia` |
| 0x3da8 | 0xc | `vec3f` | `explicitInertia` |
| 0x3db8 | 0x8 | `double` | `fuel` |
| 0x3dc0 | 0x8 | `double` | `fuelConsumptionK` |
| 0x3dc8 | 0x8 | `double` | `maxFuel` |
| 0x3dd0 | 0x4 | `float` | `requestedFuel` |
| 0x3dd8 | 0x8 | `double` | `lastBodyMassUpdateTime` |
| 0x3de0 | 0x14 | `float[5]` | `damageZoneLevel` |
| 0x3df4 | 0x18 | `vec3f[2]` | `ridePickupPoint` |
| 0x3e0c | 0xc | `vec3f` | `fuelTankPos` |
| 0x3e18 | 0x4 | `float` | `vibrationPhase` |
| 0x3e1c | 0x4 | `float` | `slipVibrationPhase` |
| 0x3e20 | 0x4 | `float` | `flatSpotPhase` |
| 0x3e24 | 0x4 | `float` | `slipStreamEffectGain` |
| 0x3e28 | 0x4 | `int` | `framesToSleep` |
| 0x3e2c | 0x1 | `bool` | `disableMinSpeedPenaltyClear` |
| 0x3e30 | 0x4 | `float` | `ballastKG` |
| 0x3e34 | 0x4 | `float` | `lastSteerPosition` |
| 0x3e38 | 0x30 | `SplineLocator` | `splineLocator` |
| 0x3e68 | 0x1 | `bool` | `isCollisionOffForPits` |
| 0x3e6c | 0x14 | `PitStopTimings` | `pitTimings` |
| 0x3e80 | 0xc | `vec3f` | `gridPosition` |
| 0x3e8c | 0x1 | `bool` | `hasGridPosition` |
| 0x3e8d | 0x1 | `bool` | `lastLigthSwitchState` |
| 0x3e90 | 0x4 | `PhysicsValueCache` | `valueCache` |
| 0x3e94 | 0x4 | `float` | `fuelKG` |
| 0x3e98 | 0x1 | `bool` | `externalControl` |

| method | signature | virtual |
|---|---|---|
| `Car` | `void (const Car &)` |  |
| `Car` | `void (PhysicsEngine *, const std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> > &, const std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> > &)` |  |
| `~Car` | `void ()` | intro virtual @0x0 |
| `stepPreCacheValues` | `void (float)` |  |
| `setBlackFlag` | `void (bool, PenaltyDescription)` |  |
| `setSimplePhysics` | `void (bool)` |  |
| `setFuelForLaps` | `int (int, float)` |  |
| `getFuelPerLap` | `float ()` |  |
| `getBackDistanceFromCar` | `float (Car *)` |  |
| `getForwardDistanceFromCar` | `float (Car *)` |  |
| `isInPitLane` | `bool ()` |  |
| `getRidePickupPoint` | `vec3f (int)` |  |
| `getFuel` | `double ()` |  |
| `forceFuel` | `void (double)` |  |
| `setHeadlights` | `void (bool)` |  |
| `getMaxFuel` | `double ()` |  |
| `isInPits` | `bool ()` |  |
| `setDamageLevel` | `void (float, int)` |  |
| `setDamageLevel` | `void (float)` |  |
| `resetSuspensionDamageLevel` | `void ()` |  |
| `setEngineLifeleft` | `void (float)` |  |
| `onCollisionCallBack` | `void (void *, void *, void *, void *, vec3f, vec3f, float)` |  |
| `reset` | `void ()` |  |
| `getTyreThermalState` | `void (int, TyreThermalState *)` |  |
| `isSleeping` | `bool ()` |  |
| `step` | `void (float)` |  |
| `postStep` | `void (float)` |  |
| `getPhysicsState` | `void (CarPhysicsState &)` |  |
| `getAIState` | `void (AIState *)` |  |
| `setControllerProvider` | `void (ICarControlsProvider *)` |  |
| `setExternalControl` | `void (bool)` |  |
| `getSpeed` | `Speed ()` |  |
| `getCGHeight` | `float ()` |  |
| `getVelocity` | `vec3f ()` |  |
| `getLocalVelocity` | `vec3f ()` |  |
| `getSteerFF` | `float ()` |  |
| `getLocalAngularVelocity` | `vec3f ()` |  |
| `getControlsProvider` | `ICarControlsProvider * ()` |  |
| `getTotalMass` | `float (bool)` |  |
| `getTyreMatrix` | `mat44f (int)` |  |
| `getSuspensionMatrix` | `mat44f (unsigned int)` |  |
| `getGroundPlane` | `plane4f ()` |  |
| `getWingState` | `void (std::vector<WingState,std::allocator<WingState> > &)` |  |
| `getDamageLevel` | `float (unsigned int)` |  |
| `forcePosition` | `void (const vec3f &, bool)` |  |
| `forceRotation` | `void (const vec3f &)` |  |
| `getRequestedFuel` | `float ()` |  |
| `setRequestedFuel` | `void (float, bool)` |  |
| `initColliderMesh` | `void (Mesh *, mat44f &)` |  |
| `getColliderBodyMatrix` | `mat44f ()` |  |
| `getFuelConsumptionK` | `float ()` |  |
| `computeRideHeight` | `float (int, const plane4f &)` |  |
| `setSlipStreamEffects` | `void (float, float)` |  |
| `getFrontWheelAngle` | `float ()` |  |
| `addPenalty` | `void (double)` |  |
| `clearPenalty` | `void ()` |  |
| `isMinSpeedPenaltyClearDisabled` | `bool ()` |  |
| `getPenaltyTime` | `double ()` |  |
| `isBlackFlagged` | `bool ()` |  |
| `lockControlsFor` | `void (double)` |  |
| `lockControlsUntil` | `void (double, double)` |  |
| `lockControls` | `void (bool)` |  |
| `getControlsLocked` | `bool ()` |  |
| `getBallastKG` | `float ()` |  |
| `setBallastKG` | `void (float)` |  |
| `getRestrictor` | `float ()` |  |
| `setRestrictor` | `void (float)` |  |
| `activateP2P` | `void ()` |  |
| `setP2Pactivations` | `void (int)` |  |
| `getConfigPath` | `std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> > (const std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> > &)` |  |
| `getPitstopTime` | `PitStopTime (float, bool, bool, bool, bool, bool)` |  |
| `getWheelSterAngleDEG` | `float (int)` |  |
| `getFinalFF` | `float ()` |  |
| `setGridPosition` | `void (const vec3f &)` |  |
| `getPitStopTiming` | `const PitStopTimings ()` |  |
| `getEngagement` | `void (const float, float *, float *)` |  |
| `resetSplineLocator` | `void ()` |  |
| `getTotalKM` | `float ()` |  |
| `getGroundWindVector` | `vec3f ()` |  |
| `pollControls` | `void (float)` |  |
| `initControls` | `void ()` |  |
| `initCarData` | `void ()` |  |
| `initCarDataPath` | `void ()` |  |
| `buildARBS` | `void ()` |  |
| `initAeroMap` | `void ()` |  |
| `calcBodyMass` | `float ()` |  |
| `updateBodyMass` | `void ()` |  |
| `updateAirPressure` | `void ()` |  |
| `initHeaveSprings` | `void ()` |  |
| `onTyresStepCompleted` | `void ()` |  |
| `onNewSession` | `void (const SessionInfo &)` |  |
| `stepThermalObjects` | `void (float)` |  |
| `stepComponents` | `void (float)` |  |
| `updateColliderStatus` | `void (float)` |  |
| `initPitstopTimings` | `void ()` |  |
| `stepJumpStart` | `void (float)` |  |
| `operator=` | `Car & (const Car &)` |  |
| `__vecDelDtor` | `void * (unsigned int)` | intro virtual @0x0 |

### `CarColliderManager` (struct, size 0x80 = 128, type index 0x7ee3)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x1 | `bool` | `isLive` |
| 0x8 | 0x18 | `std::vector<CarCollisionBox,std::allocator<CarCollisionBox> >` | `boxes` |
| 0x20 | 0x30 | `FileChangeObserver` | `observer` |
| 0x50 | 0x20 | `std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> >` | `carModel` |
| 0x70 | 0x8 | `IRigidBody *` | `carBody` |
| 0x78 | 0x8 | `Car *` | `car` |

| method | signature | virtual |
|---|---|---|
| `CarColliderManager` | `void (const CarColliderManager &)` |  |
| `CarColliderManager` | `void ()` |  |
| `~CarColliderManager` | `void ()` |  |
| `init` | `void (Car *)` |  |
| `addBox` | `void (CarCollisionBox &, bool)` |  |
| `getBoxesCount` | `int ()` |  |
| `getBox` | `CarCollisionBox (int)` |  |
| `adjustBox` | `void (int, const CarCollisionBox &)` |  |
| `step` | `void (float)` |  |
| `loadINI` | `void ()` |  |
| `operator=` | `CarColliderManager & (const CarColliderManager &)` |  |
| `__vecDelDtor` | `void * (unsigned int)` |  |

### `Damper` (class, size 0x18 = 24, type index 0x7388)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x4 | `float` | `reboundSlow` |
| 0x4 | 0x4 | `float` | `reboundFast` |
| 0x8 | 0x4 | `float` | `bumpSlow` |
| 0xc | 0x4 | `float` | `bumpFast` |
| 0x10 | 0x4 | `float` | `fastThresholdBump` |
| 0x14 | 0x4 | `float` | `fastThresholdRebound` |

| method | signature | virtual |
|---|---|---|
| `Damper` | `void ()` |  |
| `~Damper` | `void ()` |  |
| `getForce` | `float (float)` |  |
| `__vecDelDtor` | `void * (unsigned int)` |  |

### `DriftModeComponent` (struct, size 0x50 = 80, type index 0x8129)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x8 | `Car *` | `car` |
| 0x8 | 0x4 | `float` | `driftStraightTimer` |
| 0x10 | 0x8 | `double` | `points` |
| 0x18 | 0x8 | `double` | `instantDrift` |
| 0x20 | 0x8 | `double` | `currentSpeedMultiplier` |
| 0x28 | 0x8 | `double` | `currentDriftAngle` |
| 0x30 | 0x4 | `int` | `comboCounter` |
| 0x34 | 0x4 | `int` | `lastDriftDirection` |
| 0x38 | 0x1 | `bool` | `extremeDrifting` |
| 0x39 | 0x1 | `bool` | `drifting` |
| 0x3a | 0x1 | `bool` | `invalid` |
| 0x3c | 0x14 | `float[5]` | `oldDamageZones` |

| method | signature | virtual |
|---|---|---|
| `~DriftModeComponent` | `void ()` |  |
| `getPoints` | `double ()` |  |
| `getInstantPoints` | `double ()` |  |
| `isExtremeDrifting` | `bool ()` |  |
| `isValid` | `bool ()` |  |
| `getCurrentSpeedMult` | `double ()` |  |
| `getCurrentDriftAngle` | `double ()` |  |
| `getComboCounter` | `int ()` |  |
| `init` | `void (Car *)` |  |
| `step` | `void (float)` |  |
| `checkExtremeDrifting` | `bool ()` |  |
| `hasCarBeenDamaged` | `bool ()` |  |
| `validateDrift` | `void ()` |  |
| `DriftModeComponent` | `void ()` |  |
| `__vecDelDtor` | `void * (unsigned int)` |  |

### `Drivetrain` (struct, size 0x648 = 1608, type index 0x7cbf)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x1 | `bool` | `isGearGrinding` |
| 0x4 | 0x4 | `float` | `finalRatio` |
| 0x8 | 0x18 | `GearElement` | `engine` |
| 0x20 | 0x18 | `GearElement` | `drive` |
| 0x38 | 0x18 | `GearElement` | `outShaftL` |
| 0x50 | 0x18 | `GearElement` | `outShaftR` |
| 0x68 | 0x18 | `GearElement` | `outShaftLF` |
| 0x80 | 0x18 | `GearElement` | `outShaftRF` |
| 0x98 | 0x18 | `std::vector<SGearRatio,std::allocator<SGearRatio> >` | `gears` |
| 0xb0 | 0x8 | `double` | `rootVelocity` |
| 0xb8 | 0x1 | `bool` | `clutchOpenState` |
| 0xc0 | 0x8 | `double` | `ratio` |
| 0xc8 | 0x4 | `float` | `diffPowerRamp` |
| 0xcc | 0x4 | `float` | `diffCoastRamp` |
| 0xd0 | 0x4 | `float` | `diffPreLoad` |
| 0xd4 | 0x4 | `DifferentialType` | `diffType` |
| 0xd8 | 0x8 | `double` | `cutOff` |
| 0xe0 | 0x3e8 | `Engine` | `acEngine` |
| 0x4c8 | 0x1 | `bool` | `isShifterSupported` |
| 0x4d0 | 0x8 | `double` | `clutchMaxTorque` |
| 0x4d8 | 0x4 | `float` | `totalTorque` |
| 0x4dc | 0x4 | `float` | `awdFrontShare` |
| 0x4e0 | 0x10 | `DifferentialSetting` | `awdFrontDiff` |
| 0x4f0 | 0x10 | `DifferentialSetting` | `awdRearDiff` |
| 0x500 | 0x10 | `DifferentialSetting` | `awdCenterDiff` |
| 0x510 | 0xc | `DownshiftProtection` | `downshiftProtection` |
| 0x520 | 0x18 | `AWD2Data` | `awd2` |
| 0x538 | 0x4 | `float` | `currentClutchTorque` |
| 0x540 | 0x20 | `std::function<void __cdecl(void)>` | `downshiftProtectionFunction` |
| 0x560 | 0x18 | `Event<OnGearRequestEvent>` | `evOnGearRequest` |
| 0x578 | 0x8 | `Car *` | `car` |
| 0x580 | 0x4 | `TractionType` | `tractionType` |
| 0x584 | 0x4 | `int` | `currentGear` |
| 0x588 | 0x8 | `double` | `lastRatio` |
| 0x590 | 0x8 | `Tyre *` | `tyreLeft` |
| 0x598 | 0x8 | `Tyre *` | `tyreRight` |
| 0x5a0 | 0x20 | `GearRequestStatus` | `gearRequest` |
| 0x5c0 | 0x8 | `double` | `gearUpTime` |
| 0x5c8 | 0x8 | `double` | `gearDnTime` |
| 0x5d0 | 0x8 | `double` | `autoCutOffTime` |
| 0x5d8 | 0x8 | `double` | `validShiftRPMWindow` |
| 0x5e0 | 0x8 | `double` | `controlsWindowGain` |
| 0x5e8 | 0x18 | `std::vector<ITorqueGenerator *,std::allocator<ITorqueGenerator *> >` | `wheelTorqueGenerators` |
| 0x600 | 0x8 | `double` | `damageRpmWindow` |
| 0x608 | 0x8 | `double` | `orgRpmWindow` |
| 0x610 | 0x10 | `int[4]` | `lockCounter` |
| 0x620 | 0x20 | `DrivetrainControllers` | `controllers` |
| 0x640 | 0x4 | `float` | `clutchInertia` |
| 0x644 | 0x4 | `float` | `locClutch` |

| method | signature | virtual |
|---|---|---|
| `~Drivetrain` | `void ()` |  |
| `init` | `void (Car *)` |  |
| `reset` | `void ()` |  |
| `addGear` | `void (std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> >, double)` |  |
| `step` | `void (float)` |  |
| `hasDynamicControllers` | `bool ()` |  |
| `getCurrentGear` | `SGearRatio ()` |  |
| `setCurrentGear` | `void (int, bool)` |  |
| `gearUp` | `bool ()` |  |
| `gearDown` | `bool ()` |  |
| `getCurrentGearIndex` | `int ()` |  |
| `isChangingGear` | `bool ()` |  |
| `getTractionType` | `TractionType ()` |  |
| `getEngineRPM` | `float ()` |  |
| `getDrivetrainSpeed` | `float ()` |  |
| `setGearRatio` | `void (int, float)` |  |
| `hasAutoCutoff` | `bool ()` |  |
| `forceAutoCutoffTime` | `void (double)` |  |
| `addWheelTorqueGenerator` | `void (ITorqueGenerator *)` |  |
| `getRpmWindowStatus` | `float ()` |  |
| `getGearUpTime` | `double ()` |  |
| `getGearDnTime` | `double ()` |  |
| `projectRPMAtDownshift` | `float ()` |  |
| `getInertiaFromEngine` | `double ()` |  |
| `getInertiaFromWheels` | `double ()` |  |
| `updateElementsStatus` | `void (float)` |  |
| `stepEngine` | `void (float)` |  |
| `reallignSpeeds` | `void (float)` |  |
| `stepClutch` | `void (float)` |  |
| `stepGearRequests` | `void (float)` |  |
| `loadINI` | `void (const std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> > &)` |  |
| `isGearboxLocked` | `bool ()` |  |
| `accelerateDrivetrainBlock` | `void (double, bool)` |  |
| `accelerateFromWheels` | `void (double)` |  |
| `setDrivenTyres` | `void (Tyre *, Tyre *)` |  |
| `step2WD` | `void (float)` |  |
| `step4WD` | `void (float)` |  |
| `step4WD_new` | `void (float)` |  |
| `initControllers` | `void ()` |  |
| `stepControllers` | `void (float)` |  |
| `getClutchTorque` | `double ()` |  |
| `Drivetrain` | `void (const Drivetrain &)` |  |
| `Drivetrain` | `void ()` |  |
| `operator=` | `Drivetrain & (const Drivetrain &)` |  |
| `__vecDelDtor` | `void * (unsigned int)` |  |

### `DRS` (struct, size 0x30 = 48, type index 0x9cd6)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x1 | `bool` | `isPresent` |
| 0x1 | 0x1 | `bool` | `isActive` |
| 0x2 | 0x1 | `bool` | `isAvailable` |
| 0x3 | 0x1 | `bool` | `ignoreZones` |
| 0x8 | 0x18 | `std::vector<DRSWingConnection,std::allocator<DRSWingConnection> >` | `wings` |
| 0x20 | 0x8 | `Car *` | `car` |
| 0x28 | 0x1 | `bool` | `lastState` |
| 0x2c | 0x4 | `float` | `limitG` |

| method | signature | virtual |
|---|---|---|
| `~DRS` | `void ()` |  |
| `init` | `void (Car *)` |  |
| `step` | `void (float)` |  |
| `DRS` | `void (const DRS &)` |  |
| `DRS` | `void ()` |  |
| `operator=` | `DRS & (const DRS &)` |  |
| `__vecDelDtor` | `void * (unsigned int)` |  |

### `DynamicWingController` (struct, size 0xb0 = 176, type index 0x6d81)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x4 | `float` | `outputAngle` |
| 0x4 | 0x4 | `float` | `upLimit` |
| 0x8 | 0x4 | `float` | `downLimit` |
| 0xc | 0x4 | `DynamicWingController::eCombinatorMode` | `combinatorMode` |
| 0x10 | 0x4 | `DynamicWingController::eInputVar` | `inputVar` |
| 0x18 | 0x80 | `Curve` | `lut` |
| 0x98 | 0x4 | `float` | `filter` |
| 0xa0 | 0x8 | `const CarPhysicsState *` | `state` |
| 0xa8 | 0x8 | `Car *` | `car` |

| method | signature | virtual |
|---|---|---|
| `DynamicWingController` | `void (const DynamicWingController &)` |  |
| `DynamicWingController` | `void (const CarPhysicsState *, const std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> > &, INIReader &, const std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> > &)` |  |
| `DynamicWingController` | `void (Car *, INIReader &, const std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> > &)` |  |
| `~DynamicWingController` | `void ()` |  |
| `step` | `void ()` |  |
| `getInput` | `float ()` |  |
| `initCommon` | `void (const std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> > &, INIReader &, const std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> > &)` |  |
| `operator=` | `DynamicWingController & (const DynamicWingController &)` |  |
| `__vecDelDtor` | `void * (unsigned int)` |  |

Nested types: `eInputVar`, `eCombinatorMode`

### `EDL` (struct, size 0x38 = 56, type index 0x9b02)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x1 | `bool` | `isPresent` |
| 0x1 | 0x1 | `bool` | `isActive` |
| 0x4 | 0x4 | `float` | `wheelSpeedGainPower` |
| 0x8 | 0x4 | `float` | `wheelSpeedGainCoast` |
| 0xc | 0x4 | `float` | `deadZonePower` |
| 0x10 | 0x4 | `float` | `deadZoneCoast` |
| 0x14 | 0x4 | `float` | `brakeTorquePower` |
| 0x18 | 0x4 | `float` | `brakeTorqueCoast` |
| 0x1c | 0x4 | `float` | `outLevel` |
| 0x20 | 0x4 | `float` | `outBrakeTorque` |
| 0x24 | 0x4 | `float` | `speedDiff` |
| 0x28 | 0x8 | `Car *` | `car` |
| 0x30 | 0x4 | `int` | `leftTyreIndex` |
| 0x34 | 0x4 | `int` | `rightTyreIndex` |

| method | signature | virtual |
|---|---|---|
| `~EDL` | `void ()` |  |
| `step` | `void (float)` |  |
| `init` | `void (Car *)` |  |
| `EDL` | `void ()` |  |
| `__vecDelDtor` | `void * (unsigned int)` |  |

### `ERS` (class, size 0x2b0 = 688, type index 0x90bf)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x8 | `ITorqueGenerator` | *(base class)* |
| 0x8 | 0x8 | `ICoastGenerator` | *(base class)* |
| 0x10 | 0x1 | `bool` | `present` |
| 0x14 | 0x4 | `float` | `kineticRecovery` |
| 0x18 | 0x8 | `ERSStatus` | `status` |
| 0x20 | 0x1 | `bool` | `isHeatCharginBattery` |
| 0x28 | 0x18 | `std::vector<ERSPowerController,std::allocator<ERSPowerController> >` | `ersPowerControllers` |
| 0x40 | 0x18 | `std::vector<ERSPowerController,std::allocator<ERSPowerController> >` | `ersPowerControllersFront` |
| 0x58 | 0x4 | `int` | `defaultPowerControllerIndex` |
| 0x5c | 0x1 | `bool` | `isCharging` |
| 0x5d | 0x3 | `ERSCockpitControls` | `cockpitControls` |
| 0x60 | 0x8 | `Car *` | `car` |
| 0x68 | 0x8 | `double` | `chargeK` |
| 0x70 | 0x8 | `double` | `dischargeK` |
| 0x78 | 0x8 | `double` | `dischargeKFront` |
| 0x80 | 0x1 | `bool` | `hasButtonOverride` |
| 0x88 | 0x80 | `Curve` | `torqueLUT` |
| 0x108 | 0x80 | `Curve` | `coastLUT` |
| 0x188 | 0x28 | `DynamicController` | `controller` |
| 0x1b0 | 0x28 | `DynamicController` | `controllerFront` |
| 0x1d8 | 0x8 | `double` | `charge` |
| 0x1e0 | 0x4 | `float` | `maxJ` |
| 0x1e4 | 0x4 | `float` | `currentJ` |
| 0x1e8 | 0x4 | `float` | `input` |
| 0x1f0 | 0x8 | `double` | `heatChargeK` |
| 0x1f8 | 0x4 | `float` | `heatTorque` |
| 0x1fc | 0x4 | `float` | `rearCorrectionTorque` |
| 0x200 | 0x28 | `DynamicController` | `frontController` |
| 0x228 | 0x80 | `Curve` | `frontTorqueLUT` |
| 0x2a8 | 0x4 | `float` | `frontTorqueVectoringBias` |

| method | signature | virtual |
|---|---|---|
| `ERS` | `void (const ERS &)` |  |
| `ERS` | `void ()` |  |
| `~ERS` | `void ()` | virtual |
| `init` | `void (Car *)` |  |
| `step` | `void (float)` |  |
| `getOutputTorque` | `float ()` | virtual |
| `getCoastTorque` | `float ()` | virtual |
| `reset` | `void ()` |  |
| `getCharge` | `float ()` |  |
| `getInput` | `float ()` |  |
| `getCurrentJ` | `float ()` |  |
| `getMaxJ` | `float ()` |  |
| `setPowerController` | `void (int)` |  |
| `operator=` | `ERS & (const ERS &)` |  |
| `__local_vftable_ctor_closure` | `void ()` |  |
| `__vecDelDtor` | `void * (unsigned int)` | intro virtual @0x0 |

### `FFPostProcessor` (class, size 0x90 = 144, type index 0x19659)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x1 | `bool` | `enabled` |
| 0x4 | 0x4 | `float` | `gamma` |
| 0x8 | 0x4 | `FFPostProcessType` | `type` |
| 0x10 | 0x80 | `Curve` | `lut` |

| method | signature | virtual |
|---|---|---|
| `FFPostProcessor` | `void (const FFPostProcessor &)` |  |
| `FFPostProcessor` | `void ()` |  |
| `~FFPostProcessor` | `void ()` |  |
| `getProcessedFF` | `float (float)` |  |
| `operator=` | `FFPostProcessor & (const FFPostProcessor &)` |  |
| `__vecDelDtor` | `void * (unsigned int)` |  |

### `FuelLapEvaluator` (struct, size 0x48 = 72, type index 0x90a9)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x8 | `Car *` | `car` |
| 0x8 | 0x4 | `int` | `lapCount` |
| 0x10 | 0x8 | `double` | `lapStartFuel` |
| 0x18 | 0x8 | `double` | `fuelPerLap` |
| 0x20 | 0x8 | `double` | `totalM` |
| 0x28 | 0x8 | `double` | `totalLiters` |
| 0x30 | 0x8 | `double` | `startFuel` |
| 0x38 | 0x8 | `double` | `oldFuelPerLap` |
| 0x40 | 0x1 | `bool` | `ignoreLap` |

| method | signature | virtual |
|---|---|---|
| `~FuelLapEvaluator` | `void ()` |  |
| `getFuelLaps` | `float ()` |  |
| `setIgnoreLap` | `void (bool)` |  |
| `init` | `void (Car *)` |  |
| `getFuelPerLap` | `float ()` |  |
| `getKmPerLiter` | `float ()` |  |
| `getTotalKM` | `float ()` |  |
| `step` | `void (float)` |  |
| `FuelLapEvaluator` | `void ()` |  |
| `__vecDelDtor` | `void * (unsigned int)` |  |

### `GearChanger` (struct, size 0x18 = 24, type index 0x9afa)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x1 | `bool` | `wasGearUpTriggered` |
| 0x1 | 0x1 | `bool` | `wasGearDnTriggered` |
| 0x8 | 0x8 | `Car *` | `car` |
| 0x10 | 0x1 | `bool` | `lastGearUp` |
| 0x11 | 0x1 | `bool` | `lastGearDn` |

| method | signature | virtual |
|---|---|---|
| `~GearChanger` | `void ()` |  |
| `init` | `void (Car *)` |  |
| `step` | `void (float)` |  |
| `GearChanger` | `void ()` |  |
| `__vecDelDtor` | `void * (unsigned int)` |  |

### `HeaveSpring` (struct, size 0x58 = 88, type index 0x9ce6)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x1 | `bool` | `isPresent` |
| 0x4 | 0x4 | `float` | `rodLength` |
| 0x8 | 0x4 | `HeaveSpringStatus` | `status` |
| 0xc | 0x4 | `float` | `k` |
| 0x10 | 0x4 | `float` | `progressiveK` |
| 0x14 | 0x4 | `float` | `packerRange` |
| 0x18 | 0x4 | `float` | `bumpStopRate` |
| 0x1c | 0x4 | `float` | `bumpStopUp` |
| 0x20 | 0x4 | `float` | `bumpStopDn` |
| 0x24 | 0x18 | `Damper` | `damper` |
| 0x3c | 0x1 | `bool` | `isFront` |
| 0x40 | 0x10 | `Suspension *[2]` | `suspensions` |
| 0x50 | 0x8 | `Car *` | `car` |

| method | signature | virtual |
|---|---|---|
| `~HeaveSpring` | `void ()` |  |
| `init` | `void (Car *, Suspension *, Suspension *, bool)` |  |
| `step` | `void (float)` |  |
| `initData` | `void ()` |  |
| `HeaveSpring` | `void ()` |  |
| `__vecDelDtor` | `void * (unsigned int)` |  |

### `Kers` (class, size 0xf8 = 248, type index 0x7c75)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x8 | `ITorqueGenerator` | *(base class)* |
| 0x8 | 0x4 | `KersAttachment` | `attachment` |
| 0x10 | 0x8 | `Car *` | `car` |
| 0x18 | 0x1 | `bool` | `present` |
| 0x1c | 0x4 | `float` | `input` |
| 0x20 | 0x4 | `float` | `brakeForMaxCharge` |
| 0x24 | 0x4 | `float` | `charge` |
| 0x28 | 0x4 | `float` | `chargeK` |
| 0x2c | 0x4 | `float` | `dischargeK` |
| 0x30 | 0x4 | `float` | `angularVelocity` |
| 0x34 | 0x4 | `float` | `negativeInputChargeK` |
| 0x38 | 0x1 | `bool` | `hasButtonOverride` |
| 0x3c | 0x4 | `float` | `currentJ` |
| 0x40 | 0x4 | `float` | `maxJ` |
| 0x48 | 0x80 | `Curve` | `torqueLUT` |
| 0xc8 | 0x28 | `DynamicController` | `controller` |
| 0xf0 | 0x1 | `bool` | `hasController` |

| method | signature | virtual |
|---|---|---|
| `~Kers` | `void ()` | virtual |
| `init` | `void (Car *)` |  |
| `step` | `void (float)` |  |
| `getOutputTorque` | `float ()` | virtual |
| `getInput` | `float ()` |  |
| `isPresent` | `bool ()` |  |
| `getCharge` | `float ()` |  |
| `reset` | `void ()` |  |
| `getCurrentJ` | `float ()` |  |
| `getMaxJ` | `float ()` |  |
| `getDischargeTimeS` | `float ()` |  |
| `Kers` | `void (const Kers &)` |  |
| `Kers` | `void ()` |  |
| `operator=` | `Kers & (const Kers &)` |  |
| `__local_vftable_ctor_closure` | `void ()` |  |
| `__vecDelDtor` | `void * (unsigned int)` | intro virtual @0x0 |

### `LapInvalidator` (struct, size 0x20 = 32, type index 0x8139)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x8 | `double` | `collisionSafeTime` |
| 0x8 | 0x8 | `Car *` | `car` |
| 0x10 | 0x4 | `int` | `currentTyresOut` |
| 0x14 | 0x1 | `bool` | `isInPenaltyZone` |
| 0x18 | 0x4 | `float` | `lastBlackFlagTime` |

| method | signature | virtual |
|---|---|---|
| `~LapInvalidator` | `void ()` |  |
| `init` | `void (Car *)` |  |
| `getCurrentTyresOut` | `int ()` |  |
| `step` | `void (float)` |  |
| `onEnterPenaltyZone` | `void (int, float)` |  |
| `onInPenaltyZone` | `void (int, float)` |  |
| `LapInvalidator` | `void ()` |  |
| `__vecDelDtor` | `void * (unsigned int)` |  |

### `PenaltyManager` (struct, size 0x48 = 72, type index 0x8dbe)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x18 | `Event<OnPenaltyEvent>` | `evOnPenalty` |
| 0x18 | 0x8 | `Car *` | `car` |
| 0x20 | 0x4 | `PenaltyType` | `pendingPenaltyType` |
| 0x24 | 0x1 | `bool` | `isServingPitPenalty` |
| 0x25 | 0x1 | `bool` | `rearmPitPenalty` |
| 0x26 | 0x2 | `short` | `pitPenaltyLaps` |
| 0x28 | 0x18 | `std::vector<PenaltyRecord,std::allocator<PenaltyRecord> >` | `penaltyRecords` |
| 0x40 | 0x4 | `unsigned int` | `penaltySecs` |
| 0x44 | 0x4 | `float` | `inPitMeterCounter` |

| method | signature | virtual |
|---|---|---|
| `~PenaltyManager` | `void ()` |  |
| `init` | `void (Car *)` |  |
| `step` | `void (float)` |  |
| `reset` | `void ()` |  |
| `hasPenalty` | `bool ()` |  |
| `addPenalty` | `void (PenaltyType, unsigned int, PenaltyDescription)` |  |
| `getPenaltyRecords` | `const std::vector<PenaltyRecord,std::allocator<PenaltyRecord> > ()` |  |
| `resetPenalty` | `void ()` |  |
| `checkBlackFlag` | `bool ()` |  |
| `addJumpStartPenalty` | `void ()` |  |
| `getIsServingPitPenalty` | `bool ()` |  |
| `setRearmPitPenalty` | `void (bool)` |  |
| `getPitPenaltyLaps` | `short ()` |  |
| `decreasePitPenaltyLaps` | `void (bool)` |  |
| `PenaltyManager` | `void (const PenaltyManager &)` |  |
| `PenaltyManager` | `void ()` |  |
| `operator=` | `PenaltyManager & (const PenaltyManager &)` |  |
| `__vecDelDtor` | `void * (unsigned int)` |  |

### `PerformanceMeter` (struct, size 0x70 = 112, type index 0x9bfc)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x1 | `bool` | `isEnabled` |
| 0x8 | 0x8 | `Car *` | `car` |
| 0x10 | 0x18 | `std::vector<PerformancePair,std::allocator<PerformancePair> >` | `currentLap` |
| 0x28 | 0x18 | `std::vector<PerformancePair,std::allocator<PerformancePair> >` | `bestLap` |
| 0x40 | 0x8 | `double` | `bestLapTime` |
| 0x48 | 0x4 | `int` | `lastLapIndex` |
| 0x50 | 0x8 | `double` | `currentDistance` |
| 0x58 | 0x8 | `double` | `lastRecordedDistance` |
| 0x60 | 0x8 | `double` | `currentDiff` |
| 0x68 | 0x4 | `float` | `currentSpeedDiffMS` |

| method | signature | virtual |
|---|---|---|
| `~PerformanceMeter` | `void ()` |  |
| `init` | `void (Car *)` |  |
| `step` | `void (float)` |  |
| `getCurrentSplit` | `PerformanceSplit ()` |  |
| `hasData` | `bool ()` |  |
| `reset` | `void ()` |  |
| `PerformanceMeter` | `void (const PerformanceMeter &)` |  |
| `PerformanceMeter` | `void ()` |  |
| `operator=` | `PerformanceMeter & (const PerformanceMeter &)` |  |
| `__vecDelDtor` | `void * (unsigned int)` |  |

### `PhysicsEngine` (class, size 0x278 = 632, type index 0x7b8b)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x8 | `ICollisionCallback` | *(base class)* |
| 0x8 | 0x18 | `std::vector<Car *,std::allocator<Car *> >` | `cars` |
| 0x20 | 0x8 | `double` | `physicsTime` |
| 0x28 | 0x1 | `bool` | `validated` |
| 0x30 | 0x28 | `Concurrency::concurrent_queue<ACPhysicsEvent,std::allocator<ACPhysicsEvent> >` | `eventQueue` |
| 0x58 | 0x18 | `Event<OnFlagEvent>` | `evOnFlagEvent` |
| 0x70 | 0x18 | `Event<double>` | `evOnStepCompleted` |
| 0x88 | 0x18 | `Event<double>` | `evOnPreStep` |
| 0xa0 | 0x18 | `Event<SessionInfo>` | `evOnNewSessionPhysics` |
| 0xb8 | 0x1 | `bool` | `allowTyreBlankets` |
| 0xc0 | 0x8 | `double` | `lockGearboxAtStartTimeMS` |
| 0xc8 | 0x4 | `float` | `fuelConsumptionRate` |
| 0xcc | 0x4 | `float` | `tyreConsumptionRate` |
| 0xd0 | 0x4 | `int` | `allowedTyresOut` |
| 0xd4 | 0x4 | `PenaltyMode` | `penaltyMode` |
| 0xd8 | 0x8 | `PenaltyRules` | `penaltyRules` |
| 0xe0 | 0x18 | `std::vector<SlipStream *,std::allocator<SlipStream *> >` | `slipStreams` |
| 0xf8 | 0x8 | `double` | `gameTime` |
| 0x100 | 0x4 | `float` | `ambientTemperature` |
| 0x104 | 0x4 | `float` | `roadTemperature` |
| 0x108 | 0x4 | `float` | `mechanicalDamageRate` |
| 0x110 | 0x28 | `PhysicsCPUTimes` | `physicsCPUTimes` |
| 0x138 | 0x4 | `const float` | `flatSpotFFGain` |
| 0x13c | 0x8 | `SteerMzLowSpeedReduction` | `mzLowSpeedReduction` |
| 0x144 | 0x1 | `bool` | `isEngineStallEnabled` |
| 0x148 | 0x4 | `float` | `gyroWheelGain` |
| 0x14c | 0x4 | `float` | `spinTorqueGain` |
| static | 0x1 | `bool` | `isTestMode` |
| static | 0x1 | `bool` | `autoDrive` |
| static | 0x4 | `TestMode` | `testMode` |
| 0x150 | 0x4 | `float` | `damperMinValue` |
| 0x154 | 0x4 | `float` | `damperGain` |
| 0x158 | 0x14 | `Wind` | `wind` |
| 0x170 | 0x20 | `SessionInfo` | `sessionInfo` |
| 0x190 | 0x8 | `IPhysicsCore *` | `core` |
| 0x198 | 0x8 | `Track *` | `track` |
| 0x1a0 | 0x8 | `IDebugVisualizer *` | `debugVisualizer` |
| 0x1a8 | 0x4 | `unsigned int` | `stepCounter` |
| 0x1b0 | 0x18 | `std::vector<ICarPhysicsStateProvider *,std::allocator<ICarPhysicsStateProvider *> >` | `additionalPhysicsProviders` |
| 0x1c8 | 0x18 | `std::vector<std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> >,std::allocator<std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> > > >` | `legalTyreList` |
| 0x1e0 | 0x8 | `std::unique_ptr<ThreadPool,std::default_delete<ThreadPool> >` | `pool` |
| 0x1e8 | 0x90 | `DynamicTempData` | `dynamicTemp` |

| method | signature | virtual |
|---|---|---|
| `PhysicsEngine` | `void (const PhysicsEngine &)` |  |
| `PhysicsEngine` | `void ()` |  |
| `~PhysicsEngine` | `void ()` | virtual |
| `setWind` | `void (Speed, float)` |  |
| `setCurrentSessionStartTime` | `void (double)` |  |
| `getCurrentSession` | `SessionInfo ()` |  |
| `getTrack` | `Track * ()` |  |
| `setTrack` | `void (Track *)` |  |
| `removeCar` | `void (Car *)` |  |
| `step` | `void (float, double, double)` |  |
| `stepPaused` | `void ()` |  |
| `getCore` | `IPhysicsCore * ()` |  |
| `onCollisionCallBack` | `void (void *, void *, void *, void *, vec3f, vec3f, float)` | virtual |
| `hasSessionStarted` | `bool (double)` |  |
| `addDebugLine` | `void (const DebugLine &, int)` |  |
| `addDebugString` | `void (DebugString &, int)` |  |
| `setDebugVisualizer` | `void (IDebugVisualizer *)` |  |
| `getOddTimeOffset` | `double ()` |  |
| `addAdditionalPhysicsProvider` | `void (ICarPhysicsStateProvider *)` |  |
| `setSessionInfo` | `void (const SessionInfo &)` |  |
| `setSessionStartTimeMS` | `void (const double)` |  |
| `addLegalTyre` | `void (const std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> > &)` |  |
| `isTyreLegal` | `bool (const std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> > &)` |  |
| `getAirDensity` | `float ()` |  |
| `writeTestResult` | `void (const std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> > &)` |  |
| `getPhysicsStates` | `void (std::vector<CarPhysicsState,std::allocator<CarPhysicsState> > &, std::vector<std::vector<WingState,std::allocator<WingState> >,std::allocator<std::vector<WingState,std::allocator<WingState> > > > &)` |  |
| `setDynamicTempData` | `void (DynamicTempData &)` |  |
| `validate` | `void ()` |  |
| `loadConfiguration` | `void ()` |  |
| `initLowSpeedFF` | `void ()` |  |
| `stepTemperatureCurve` | `void ()` |  |
| `stepWind` | `void (float)` |  |
| `operator=` | `PhysicsEngine & (const PhysicsEngine &)` |  |
| `__local_vftable_ctor_closure` | `void ()` |  |
| `__vecDelDtor` | `void * (unsigned int)` | intro virtual @0x0 |

### `PhysicsObject` (class, size 0x20 = 32, type index 0x1161e)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x8 | vtable | *(vfptr)* |
| 0x8 | 0x8 | `PhysicsEngine &` | `physicsEngine` |
| 0x10 | 0x8 | `IRigidBody *` | `body` |
| 0x18 | 0x8 | `BufferedChannel<mat44f> &` | `chOut` |

| method | signature | virtual |
|---|---|---|
| `PhysicsObject` | `void (const PhysicsObject &)` |  |
| `PhysicsObject` | `void (PhysicsEngine &, PhysicsObjectDesc &, BufferedChannel<mat44f> &)` |  |
| `~PhysicsObject` | `void ()` | intro virtual @0x0 |
| `getWorldMatrix` | `mat44f ()` |  |
| `setWorldMatrix` | `void (const mat44f &)` |  |
| `__vecDelDtor` | `void * (unsigned int)` | intro virtual @0x0 |

### `RaceEngineer` (class, size 0x18 = 24, type index 0x7867)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x8 | vtable | *(vfptr)* |
| 0x8 | 0x8 | `Car *` | `car` |
| 0x10 | 0x4 | `float` | `fuelPerLapEvaluated` |
| static | 0x8 | `std::unique_ptr<AISpline,std::default_delete<AISpline> >` | `trackSpline` |

| method | signature | virtual |
|---|---|---|
| `RaceEngineer` | `void (const RaceEngineer &)` |  |
| `RaceEngineer` | `void (Car *)` |  |
| `~RaceEngineer` | `void ()` | intro virtual @0x0 |
| `getCompoundDY` | `float (const TyreCompoundDef &, float)` | static |
| `projectCarForwardForceAtGas` | `float (const float)` |  |
| `getAccelerationProfile` | `AccelerationProfile ()` |  |
| `getCar` | `Car * ()` |  |
| `getBetaRAD` | `float ()` |  |
| `getUndersteerFactor` | `float ()` |  |
| `getFrontCasterRAD` | `float ()` |  |
| `getCasterRAD` | `float (ISuspension *)` |  |
| `getToeInRAD` | `void (float *)` |  |
| `getFrontNaturalFrequencyHZ` | `float ()` |  |
| `getRearNaturalFrequencyHZ` | `float ()` |  |
| `getNaturalFrequencyHZ` | `float (float, float)` |  |
| `getWeightDistribution` | `float ()` |  |
| `getDampingRatio` | `float (float, float, float)` |  |
| `getFrontDampingRatio` | `std::tuple<float,float> ()` |  |
| `getRearDampingRatio` | `std::tuple<float,float> ()` |  |
| `evalLateralGrip` | `float (float, float, float, float *, float)` |  |
| `getPointGroundHeight` | `float (const vec3f &)` |  |
| `getPointFrontShare` | `float (vec3f &)` |  |
| `projectWingLift` | `float (Wing *, float)` |  |
| `projectWingDrag` | `float (Wing *, float)` |  |
| `projectWingsLift` | `float (float)` |  |
| `projectWingsDrag` | `float (float)` |  |
| `getIdealGear` | `int (float, int)` |  |
| `getLookAheadBraking` | `float (float)` |  |
| `getTorqueToGripRatio` | `float ()` |  |
| `getLeftDrivenTyre` | `Tyre * ()` |  |
| `getRightDrivenTyre` | `Tyre * ()` |  |
| `getFrontTrack` | `float ()` |  |
| `getRearTrack` | `float ()` |  |
| `getDynamicIndex` | `float ()` |  |
| `getTractionMaxSlipRatio` | `float ()` |  |
| `getOptimalBrake` | `float ()` |  |
| `getDrivingTyresSlip` | `float ()` |  |
| `getMaxBrakingForce` | `float ()` |  |
| `getBaseCarHeight` | `float ()` |  |
| `getMaxSpeedFromGear` | `Speed (unsigned int)` |  |
| `evalAvailableBrake` | `float (float, float, float)` |  |
| `evalFrontRideHeight` | `float ()` |  |
| `evalRearRideHeight` | `float ()` |  |
| `evalRideHeight` | `float (int)` |  |
| `projectFrontWeight` | `float (float)` |  |
| `getFrontWheelbase` | `float ()` |  |
| `evaluateFuelPerLapFromTrackSpline` | `float ()` |  |
| `findTyreCompound` | `int (FindTyreCompoundLogic)` |  |
| `evalTyreLoad` | `WheelValues (float, float, float)` |  |
| `getWheelbase` | `float ()` |  |
| `getKPI_RAD` | `KPI (int)` |  |
| `getCurrentLateralGrip` | `float (const float, const float *)` |  |
| `shouldChangeUp` | `bool ()` |  |
| `getAntiSquat` | `float ()` |  |
| `evalLateralGFromLoads` | `float (const float, const float, const float, const float *)` |  |
| `operator=` | `RaceEngineer & (const RaceEngineer &)` |  |
| `__vecDelDtor` | `void * (unsigned int)` | intro virtual @0x0 |

### `SetupItem` (class, size 0x88 = 136, type index 0x7fec)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x8 | vtable | *(vfptr)* |
| 0x8 | 0x20 | `std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> >` | `name` |
| 0x28 | 0x8 | `float &` | `connectedFloat` |
| 0x30 | 0x20 | `std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> >` | `units` |
| 0x50 | 0x4 | `float` | `multiplier` |
| 0x54 | 0x4 | `float` | `newValue` |
| 0x58 | 0x1 | `bool` | `attached` |
| 0x60 | 0x20 | `std::function<void __cdecl(SetupItem *)>` | `onValueChanged` |
| 0x80 | 0x4 | `float` | `labelMultiplier` |

| method | signature | virtual |
|---|---|---|
| `SetupItem` | `void (const SetupItem &)` |  |
| `SetupItem` | `void (std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> >, float &, std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> >, bool, float, float)` |  |
| `~SetupItem` | `void ()` | intro virtual @0x0 |
| `__vecDelDtor` | `void * (unsigned int)` | intro virtual @0x0 |

### `SetupManager` (struct, size 0x50 = 80, type index 0x7fc1)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x18 | `std::vector<SetupItem,std::allocator<SetupItem> >` | `items` |
| 0x18 | 0x1 | `bool` | `checkRules` |
| 0x20 | 0x8 | `Car *` | `car` |
| 0x28 | 0x18 | `std::vector<float,std::allocator<float> >` | `gearSettings` |
| 0x40 | 0x4 | `float` | `minimumHeight_m` |
| 0x44 | 0x4 | `const float` | `maxWaitTime` |
| 0x48 | 0x4 | `float` | `waitTime` |
| 0x4c | 0x4 | `CarSetupState` | `setupState` |

| method | signature | virtual |
|---|---|---|
| `~SetupManager` | `void ()` |  |
| `init` | `void (Car *)` |  |
| `step` | `void (float)` |  |
| `getSetupItem` | `SetupItem * (const std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> > &)` |  |
| `isItemAttached` | `bool (const std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> > &)` |  |
| `getSetupState` | `CarSetupState ()` |  |
| `getMinHeightM` | `float ()` |  |
| `forceCheckRules` | `void ()` |  |
| `load` | `void (const std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> > &)` |  |
| `initItems` | `void (bool)` |  |
| `writeTemplateForLocalization` | `void ()` |  |
| `isSetupRespectingRules` | `bool ()` |  |
| `SetupManager` | `void (const SetupManager &)` |  |
| `SetupManager` | `void ()` |  |
| `__vecDelDtor` | `void * (unsigned int)` |  |

### `SlipStream` (struct, size 0x68 = 104, type index 0x909e)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x40 | `Triangle` | `triangle` |
| 0x40 | 0x4 | `float` | `speedFactorMult` |
| 0x44 | 0x4 | `float` | `effectGainMult` |
| 0x48 | 0xc | `vec3f` | `dir` |
| 0x58 | 0x8 | `PhysicsEngine *` | `physicsEngine` |
| 0x60 | 0x4 | `float` | `length` |
| 0x64 | 0x4 | `float` | `speedFactor` |

| method | signature | virtual |
|---|---|---|
| `~SlipStream` | `void ()` |  |
| `init` | `void (PhysicsEngine *)` |  |
| `getSlipEffect` | `float (const vec3f &)` |  |
| `setPosition` | `void (const vec3f &, const vec3f &)` |  |
| `setSpeedFactor` | `void (float)` |  |
| `getSpeedFactor` | `float ()` |  |
| `SlipStream` | `void (const SlipStream &)` |  |
| `SlipStream` | `void ()` |  |
| `operator=` | `SlipStream & (const SlipStream &)` |  |
| `__vecDelDtor` | `void * (unsigned int)` |  |

### `SpeedLimiter` (struct, size 0x10 = 16, type index 0x7ec3)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x1 | `bool` | `shoudLimit` |
| 0x1 | 0x1 | `bool` | `isLimiting` |
| 0x8 | 0x8 | `Car *` | `car` |

| method | signature | virtual |
|---|---|---|
| `~SpeedLimiter` | `void ()` |  |
| `init` | `void (Car *)` |  |
| `step` | `void (float)` |  |
| `isLimitingSpeed` | `bool ()` |  |
| `SpeedLimiter` | `void ()` |  |
| `__vecDelDtor` | `void * (unsigned int)` |  |

### `SplineLocator` (struct, size 0x30 = 48, type index 0x811d)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x8 | `AISpline *` | `currentSpline` |
| 0x8 | 0x8 | `Car *` | `car` |
| 0x10 | 0x4 | `int` | `currentIndex` |
| 0x18 | 0x8 | `Track *` | `track` |
| 0x20 | 0x4 | `float` | `normalizedPos` |
| 0x24 | 0x4 | `float` | `offset` |
| 0x28 | 0x1 | `bool` | `isOutsideLimits` |

| method | signature | virtual |
|---|---|---|
| `~SplineLocator` | `void ()` |  |
| `init` | `void (Car *)` |  |
| `step` | `void (float)` |  |
| `getNormalizedPosition` | `float ()` |  |
| `getCurrentIndex` | `int ()` |  |
| `locateOnSpline` | `float (AISpline *, const vec3f &, int &)` | static |
| `locateOnSplineWithBounds` | `float (AISpline *, const vec3f &, const std::vector<SplineIndexBound,std::allocator<SplineIndexBound> > &, int &)` | static |
| `getSides` | `void (float *, float)` |  |
| `getOffset` | `float ()` |  |
| `getRoadLateralPosition` | `float ()` |  |
| `reset` | `void ()` |  |
| `resetToClosestPoint` | `void ()` |  |
| `isOutside` | `bool ()` |  |
| `SplineLocator` | `void ()` |  |
| `__vecDelDtor` | `void * (unsigned int)` |  |

### `StabilityControl` (struct, size 0x18 = 24, type index 0x9b1b)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x4 | `float` | `gain` |
| 0x4 | 0x1 | `bool` | `useBeta` |
| 0x8 | 0x8 | `Car *` | `car` |
| 0x10 | 0x4 | `float` | `maxGain` |

| method | signature | virtual |
|---|---|---|
| `~StabilityControl` | `void ()` |  |
| `init` | `void (Car *)` |  |
| `step` | `void (float)` |  |
| `StabilityControl` | `void ()` |  |
| `__vecDelDtor` | `void * (unsigned int)` |  |

### `SteeringSystem` (struct, size 0x40 = 64, type index 0x9cf5)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x4 | `float` | `linearRatio` |
| 0x8 | 0x8 | `Car *` | `car` |
| 0x10 | 0x1 | `bool` | `has4ws` |
| 0x18 | 0x28 | `DynamicController` | `ctrl4ws` |

| method | signature | virtual |
|---|---|---|
| `~SteeringSystem` | `void ()` |  |
| `init` | `void (Car *)` |  |
| `step` | `void (float)` |  |
| `SteeringSystem` | `void (const SteeringSystem &)` |  |
| `SteeringSystem` | `void ()` |  |
| `operator=` | `SteeringSystem & (const SteeringSystem &)` |  |
| `__vecDelDtor` | `void * (unsigned int)` |  |

### `Suspension` (class, size 0x210 = 528, type index 0x1d1a6)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x38 | `ISuspension` | *(base class)* |
| 0x38 | 0x8 | `IRigidBody *` | `carBody` |
| 0x40 | 0x8 | `IRigidBody *` | `hub` |
| 0x48 | 0xc | `vec3f` | `basePosition` |
| 0x58 | 0x8 | `Car *` | `car` |
| 0x60 | 0x1 | `bool` | `useActiveActuator` |
| 0x68 | 0x28 | `IJoint *[5]` | `joints` |
| 0x90 | 0x8 | `IJoint *` | `bumpStopJoint` |
| 0x98 | 0x7c | `SDWSuspensionData` | `dataRelToWheel` |
| 0x114 | 0x7c | `SDWSuspensionData` | `dataRelToBody` |
| 0x190 | 0x18 | `Damper` | `damper` |
| 0x1a8 | 0x18 | `ActiveActuator` | `activeActuator` |
| 0x1c0 | 0x8 | `SuspensionStatus` | `status` |
| 0x1c8 | 0x4 | `int` | `index` |
| 0x1cc | 0x4 | `float` | `casterOffset` |
| 0x1d0 | 0x8 | `PhysicsEngine *` | `physicsEngine` |
| 0x1d8 | 0x4 | `float` | `steerLinkBaseLength` |
| 0x1dc | 0x4 | `float` | `steerTorque` |
| 0x1e0 | 0xc | `vec3f` | `baseCarSteerPosition` |
| 0x1ec | 0x4 | `float` | `steerAngle` |
| 0x1f0 | 0x1c | `SusDamageDef` | `damageData` |
| 0x20c | 0x4 | `float` | `casterOffsetCache` |

| method | signature | virtual |
|---|---|---|
| `Suspension` | `void (const Suspension &)` |  |
| `Suspension` | `void (Car *, int)` |  |
| `~Suspension` | `void ()` | virtual |
| `getBasePosition` | `vec3f ()` | virtual |
| `getStatus` | `SuspensionStatus & ()` | virtual |
| `getHub` | `IRigidBody * ()` |  |
| `attach` | `void ()` | virtual |
| `setPositions` | `void ()` |  |
| `step` | `void (float)` | virtual |
| `getHubWorldMatrix` | `mat44f ()` | virtual |
| `getPointVelocity` | `vec3f (const vec3f &)` | virtual |
| `addForceAtPos` | `void (const vec3f &, const vec3f &, bool, bool)` | virtual |
| `addTorque` | `void (const vec3f &)` | virtual |
| `setSteerLengthOffset` | `void (float)` | virtual |
| `getSteerBasis` | `void (vec3f &, vec3f &)` | virtual |
| `getSteerTorque` | `float ()` | virtual |
| `setSteerTorque` | `void (float)` |  |
| `getHubAngularVelocity` | `vec3f ()` | virtual |
| `getK` | `float ()` | virtual |
| `getDamper` | `Damper * ()` | virtual |
| `getPackerRange` | `float ()` | virtual |
| `getDebugLines` | `std::vector<DebugLine,std::allocator<DebugLine> > (const mat44f &, const mat44f &)` | virtual |
| `setDamage` | `void (float)` | virtual |
| `resetDamage` | `void ()` | virtual |
| `getDamage` | `float ()` | virtual |
| `getMass` | `float ()` | virtual |
| `stop` | `void ()` | virtual |
| `getVelocity` | `vec3f ()` | virtual |
| `setERPCFM` | `void (float, float)` | virtual |
| `addLocalForceAndTorque` | `void (const vec3f &, const vec3f &, const vec3f &)` | virtual |
| `getTyreTopWB` | `vec3f ()` |  |
| `loadINI` | `void (int)` |  |
| `initActiveActuator` | `void ()` |  |
| `getTyreTopWBRelToBody` | `vec3f ()` |  |
| `operator=` | `Suspension & (const Suspension &)` |  |
| `__vecDelDtor` | `void * (unsigned int)` | intro virtual @0x0 |

### `SuspensionAxle` (class, size 0xb0 = 176, type index 0x36765)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x38 | `ISuspension` | *(base class)* |
| 0x38 | 0x4 | `RigidAxleSide` | `side` |
| 0x3c | 0x18 | `Damper` | `damper` |
| 0x58 | 0x8 | `Car *` | `car` |
| 0x60 | 0x8 | `IRigidBody *` | `axle` |
| 0x68 | 0x8 | `SuspensionStatus` | `status` |
| 0x70 | 0xc | `vec3f` | `axleBasePos` |
| 0x7c | 0x4 | `float` | `track` |
| 0x80 | 0x4 | `float` | `referenceY` |
| 0x88 | 0x18 | `std::vector<AxleJoint,std::allocator<AxleJoint> >` | `joints` |
| 0xa0 | 0xc | `vec3f` | `leafSpringK` |
| 0xac | 0x4 | `float` | `attachRelativePos` |

| method | signature | virtual |
|---|---|---|
| `SuspensionAxle` | `void (const SuspensionAxle &)` |  |
| `SuspensionAxle` | `void (Car *, RigidAxleSide, const std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> > &)` |  |
| `~SuspensionAxle` | `void ()` | virtual |
| `getHubWorldMatrix` | `mat44f ()` | virtual |
| `getPointVelocity` | `vec3f (const vec3f &)` | virtual |
| `addForceAtPos` | `void (const vec3f &, const vec3f &, bool, bool)` | virtual |
| `addTorque` | `void (const vec3f &)` | virtual |
| `setSteerLengthOffset` | `void (float)` | virtual |
| `getSteerTorque` | `float ()` | virtual |
| `getHubAngularVelocity` | `vec3f ()` | virtual |
| `attach` | `void ()` | virtual |
| `getStatus` | `SuspensionStatus & ()` | virtual |
| `getBasePosition` | `vec3f ()` | virtual |
| `getK` | `float ()` | virtual |
| `getDamper` | `Damper * ()` | virtual |
| `getPackerRange` | `float ()` | virtual |
| `getDebugLines` | `std::vector<DebugLine,std::allocator<DebugLine> > (const mat44f &, const mat44f &)` | virtual |
| `setDamage` | `void (float)` | virtual |
| `resetDamage` | `void ()` | virtual |
| `getDamage` | `float ()` | virtual |
| `getMass` | `float ()` | virtual |
| `stop` | `void ()` | virtual |
| `getVelocity` | `vec3f ()` | virtual |
| `step` | `void (float)` | virtual |
| `printRollCenter` | `void (float)` |  |
| `getSteerBasis` | `void (vec3f &, vec3f &)` | virtual |
| `setERPCFM` | `void (float, float)` | virtual |
| `addLocalForceAndTorque` | `void (const vec3f &, const vec3f &, const vec3f &)` | virtual |
| `setPositions` | `void ()` |  |
| `operator=` | `SuspensionAxle & (const SuspensionAxle &)` |  |
| `__vecDelDtor` | `void * (unsigned int)` | intro virtual @0x0 |

### `SuspensionML` (class, size 0xc8 = 200, type index 0x36655)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x38 | `ISuspension` | *(base class)* |
| 0x38 | 0x8 | `IRigidBody *` | `hub` |
| 0x40 | 0x8 | `SuspensionStatus` | `status` |
| 0x48 | 0x18 | `Damper` | `damper` |
| 0x60 | 0x8 | `Car *` | `car` |
| 0x68 | 0x4 | `int` | `index` |
| 0x70 | 0x18 | `std::vector<MLJoint,std::allocator<MLJoint> >` | `joints` |
| 0x88 | 0x4 | `float` | `hubMass` |
| 0x8c | 0xc | `vec3f` | `basePosition` |
| 0x98 | 0x4 | `float` | `steerTorque` |
| 0x9c | 0x1c | `SusDamageDef` | `damageData` |
| 0xb8 | 0xc | `vec3f` | `baseCarSteerPosition` |

| method | signature | virtual |
|---|---|---|
| `SuspensionML` | `void (const SuspensionML &)` |  |
| `SuspensionML` | `void (Car *, int)` |  |
| `~SuspensionML` | `void ()` | virtual |
| `getBasePosition` | `vec3f ()` | virtual |
| `getStatus` | `SuspensionStatus & ()` | virtual |
| `getHub` | `IRigidBody * ()` |  |
| `attach` | `void ()` | virtual |
| `step` | `void (float)` | virtual |
| `getHubWorldMatrix` | `mat44f ()` | virtual |
| `getPointVelocity` | `vec3f (const vec3f &)` | virtual |
| `addForceAtPos` | `void (const vec3f &, const vec3f &, bool, bool)` | virtual |
| `addTorque` | `void (const vec3f &)` | virtual |
| `setSteerLengthOffset` | `void (float)` | virtual |
| `getSteerBasis` | `void (vec3f &, vec3f &)` | virtual |
| `getSteerTorque` | `float ()` | virtual |
| `getHubAngularVelocity` | `vec3f ()` | virtual |
| `getK` | `float ()` | virtual |
| `getDamper` | `Damper * ()` | virtual |
| `getPackerRange` | `float ()` | virtual |
| `getDebugLines` | `std::vector<DebugLine,std::allocator<DebugLine> > (const mat44f &, const mat44f &)` | virtual |
| `setDamage` | `void (float)` | virtual |
| `resetDamage` | `void ()` | virtual |
| `getDamage` | `float ()` | virtual |
| `getMass` | `float ()` | virtual |
| `stop` | `void ()` | virtual |
| `getVelocity` | `vec3f ()` | virtual |
| `setERPCFM` | `void (float, float)` | virtual |
| `addLocalForceAndTorque` | `void (const vec3f &, const vec3f &, const vec3f &)` | virtual |
| `loadINI` | `void (int)` |  |
| `setPositions` | `void ()` |  |
| `operator=` | `SuspensionML & (const SuspensionML &)` |  |
| `__vecDelDtor` | `void * (unsigned int)` | intro virtual @0x0 |

### `SuspensionStrut` (class, size 0x1e8 = 488, type index 0x3662f)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x38 | `ISuspension` | *(base class)* |
| 0x38 | 0x8 | `IRigidBody *` | `carBody` |
| 0x40 | 0x8 | `IRigidBody *` | `hub` |
| 0x48 | 0xc | `vec3f` | `basePosition` |
| 0x58 | 0x28 | `IJoint *[5]` | `joints` |
| 0x80 | 0x8 | `IJoint *` | `bumpStopJoint` |
| 0x88 | 0x70 | `SStrutSuspensionData` | `dataRelToWheel` |
| 0xf8 | 0x70 | `SStrutSuspensionData` | `dataRelToBody` |
| 0x168 | 0x18 | `Damper` | `damper` |
| 0x180 | 0x8 | `SuspensionStatus` | `status` |
| 0x188 | 0x4 | `int` | `index` |
| 0x190 | 0x8 | `PhysicsEngine *` | `physicsEngine` |
| 0x198 | 0x4 | `float` | `steerLinkBaseLength` |
| 0x19c | 0x4 | `float` | `steerTorque` |
| 0x1a0 | 0xc | `vec3f` | `baseCarSteerPosition` |
| 0x1ac | 0x4 | `float` | `steerAngle` |
| 0x1b0 | 0x4 | `float` | `strutBaseLength` |
| 0x1b8 | 0x8 | `IRigidBody *` | `strutBody` |
| 0x1c0 | 0x4 | `float` | `strutBodyLength` |
| 0x1c4 | 0x1c | `SusStrutDamageDef` | `damageData` |
| 0x1e0 | 0x8 | `Car *` | `car` |

| method | signature | virtual |
|---|---|---|
| `SuspensionStrut` | `void (const SuspensionStrut &)` |  |
| `SuspensionStrut` | `void (Car *, int)` |  |
| `~SuspensionStrut` | `void ()` | virtual |
| `getBasePosition` | `vec3f ()` | virtual |
| `getStatus` | `SuspensionStatus & ()` | virtual |
| `getHub` | `IRigidBody * ()` |  |
| `attach` | `void ()` | virtual |
| `setPositions` | `void ()` |  |
| `step` | `void (float)` | virtual |
| `addForceAtPos` | `void (const vec3f &, const vec3f &, bool, bool)` | virtual |
| `getSteerBasis` | `void (vec3f &, vec3f &)` | virtual |
| `getHubWorldMatrix` | `mat44f ()` | virtual |
| `getPointVelocity` | `vec3f (const vec3f &)` | virtual |
| `addTorque` | `void (const vec3f &)` | virtual |
| `setSteerLengthOffset` | `void (float)` | virtual |
| `getSteerTorque` | `float ()` | virtual |
| `setSteerTorque` | `void (float)` |  |
| `getHubAngularVelocity` | `vec3f ()` | virtual |
| `getK` | `float ()` | virtual |
| `getDamper` | `Damper * ()` | virtual |
| `getPackerRange` | `float ()` | virtual |
| `getDebugLines` | `std::vector<DebugLine,std::allocator<DebugLine> > (const mat44f &, const mat44f &)` | virtual |
| `setDamage` | `void (float)` | virtual |
| `getDamage` | `float ()` | virtual |
| `resetDamage` | `void ()` | virtual |
| `getMass` | `float ()` | virtual |
| `stop` | `void ()` | virtual |
| `getVelocity` | `vec3f ()` | virtual |
| `setERPCFM` | `void (float, float)` | virtual |
| `addLocalForceAndTorque` | `void (const vec3f &, const vec3f &, const vec3f &)` | virtual |
| `loadINI` | `void (int)` |  |
| `operator=` | `SuspensionStrut & (const SuspensionStrut &)` |  |
| `__vecDelDtor` | `void * (unsigned int)` | intro virtual @0x0 |

### `Telemetry` (struct, size 0x100 = 256, type index 0x9ada)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x18 | `std::vector<TelemetryChannel,std::allocator<TelemetryChannel> >` | `channels` |
| 0x18 | 0x1 | `bool` | `isEnabled` |
| 0x20 | 0x20 | `std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> >` | `driverName` |
| 0x40 | 0x1 | `bool` | `debugPhysics` |
| 0x41 | 0x1 | `bool` | `debugAI` |
| 0x48 | 0x8 | `Car *` | `car` |
| 0x50 | 0x4 | `float` | `totLift` |
| 0x54 | 0x4 | `float` | `totDrag` |
| 0x58 | 0x4 | `float` | `lapBeacon` |
| 0x5c | 0x4 | `float` | `carSpeedMS` |
| 0x60 | 0x4 | `float` | `roty` |
| 0x64 | 0x4 | `float` | `steerAngle` |
| 0x68 | 0x4 | `float` | `gas` |
| 0x6c | 0x4 | `float` | `brake` |
| 0x70 | 0x4 | `float` | `gear` |
| 0x74 | 0x4 | `float` | `clutch` |
| 0x78 | 0x4 | `float` | `aiTargetSpeed` |
| 0x7c | 0x4 | `float` | `aiBGTargetSpeed` |
| 0x80 | 0x4 | `float` | `aiOutsideOffset` |
| 0x84 | 0x4 | `float` | `rpms` |
| 0x88 | 0x10 | `float[4]` | `susTravel` |
| 0x98 | 0x10 | `float[4]` | `wheelSpeed` |
| 0xa8 | 0x8 | `TimeTransponder *` | `timeTransponder` |
| 0xb0 | 0x1 | `bool` | `exportEntireSession` |
| 0xb4 | 0x4 | `float` | `awdFrontShare` |
| 0xb8 | 0x4 | `float` | `awdCenterLock` |
| 0xbc | 0x4 | `float` | `oversteerFactor` |
| 0xc0 | 0x4 | `float` | `rearSpeedRatio` |
| 0xc4 | 0x4 | `float` | `ebbInstant` |
| 0xc8 | 0x4 | `float` | `clutchOpenState` |
| 0xcc | 0x4 | `float` | `engineVel` |
| 0xd0 | 0x4 | `float` | `driveVel` |
| 0xd4 | 0x4 | `float` | `rootVel` |
| 0xd8 | 0x4 | `float` | `clutchSlip` |
| 0xdc | 0x10 | `float[4]` | `avgSurfaceTemps` |
| 0xec | 0x10 | `float[4]` | `practicalTemps` |

| method | signature | virtual |
|---|---|---|
| `~Telemetry` | `void ()` |  |
| `init` | `void (Car *)` |  |
| `step` | `void (float)` |  |
| `save` | `void (std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> >)` |  |
| `Telemetry` | `void (const Telemetry &)` |  |
| `Telemetry` | `void ()` |  |
| `operator=` | `Telemetry & (const Telemetry &)` |  |
| `__vecDelDtor` | `void * (unsigned int)` |  |

### `ThermalObject` (class, size 0x20 = 32, type index 0x9d07)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x8 | vtable | *(vfptr)* |
| 0x8 | 0x4 | `float` | `tmass` |
| 0xc | 0x4 | `float` | `coolSpeedK` |
| 0x10 | 0x4 | `float` | `coolFactor` |
| 0x14 | 0x4 | `float` | `heatFactor` |
| 0x18 | 0x4 | `float` | `t` |
| 0x1c | 0x4 | `float` | `heatAccumulator` |

| method | signature | virtual |
|---|---|---|
| `ThermalObject` | `void (const ThermalObject &)` |  |
| `ThermalObject` | `void ()` |  |
| `~ThermalObject` | `void ()` | intro virtual @0x0 |
| `step` | `void (const float, const float, const Speed &)` |  |
| `addHeadSource` | `void (float)` |  |
| `operator=` | `ThermalObject & (const ThermalObject &)` |  |
| `__local_vftable_ctor_closure` | `void ()` |  |
| `__vecDelDtor` | `void * (unsigned int)` | intro virtual @0x0 |

### `TimeLine` (class, size 0x38 = 56, type index 0x8f90)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x8 | vtable | *(vfptr)* |
| 0x8 | 0x4 | `TimeLineType` | `type` |
| 0xc | 0x18 | `vec3f[2]` | `points` |
| 0x24 | 0x4 | `int` | `id` |
| 0x28 | 0x4 | `float` | `length` |
| 0x2c | 0xc | `vec3f` | `planeNormal` |

| method | signature | virtual |
|---|---|---|
| `TimeLine` | `void (const TimeLine &)` |  |
| `TimeLine` | `void (const vec3f &, const vec3f &, int, TimeLineType)` |  |
| `~TimeLine` | `void ()` | intro virtual @0x0 |
| `check` | `eTimeLineCheckResponse (const vec3f &)` |  |
| `getID` | `int ()` |  |
| `getPoint` | `vec3f (int)` |  |
| `operator=` | `TimeLine & (const TimeLine &)` |  |
| `__vecDelDtor` | `void * (unsigned int)` | intro virtual @0x0 |

### `TimeTransponder` (struct, size 0x98 = 152, type index 0x8fc3)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x4 | `unsigned int` | `t` |
| 0x4 | 0x4 | `unsigned int` | `lastLap` |
| 0x8 | 0x4 | `unsigned int` | `bestLap` |
| 0xc | 0x4 | `unsigned int` | `lapCount` |
| 0x10 | 0x1 | `bool` | `finishLinePassed` |
| 0x11 | 0x1 | `bool` | `wasLastLapValid` |
| 0x18 | 0x18 | `std::vector<TimeLineStatus,std::allocator<TimeLineStatus> >` | `status` |
| 0x30 | 0x18 | `std::vector<unsigned int,std::allocator<unsigned int> >` | `lastLapSplits` |
| 0x48 | 0x18 | `std::vector<unsigned int,std::allocator<unsigned int> >` | `bestLapSplits` |
| 0x60 | 0x18 | `std::vector<unsigned int,std::allocator<unsigned int> >` | `currentSplits` |
| 0x78 | 0x8 | `Car *` | `car` |
| 0x80 | 0x1 | `bool` | `isFirstLapArmed` |
| 0x84 | 0x4 | `int` | `cuts` |
| 0x88 | 0x1 | `bool` | `extInvalid` |
| 0x8c | 0x4 | `OpenTrackTimeState` | `openTrackState` |
| 0x90 | 0x1 | `bool` | `isOpenTrack` |

| method | signature | virtual |
|---|---|---|
| `~TimeTransponder` | `void ()` |  |
| `init` | `void (Car *)` |  |
| `isValid` | `bool ()` |  |
| `onTimeLinePassed` | `void (int, bool)` |  |
| `getStatus` | `TimeLineStatus & (int)` |  |
| `getLastLapSplits` | `std::vector<unsigned int,std::allocator<unsigned int> > ()` |  |
| `getCurrentSplit` | `unsigned int (int)` |  |
| `invalidate` | `void ()` |  |
| `reset` | `void ()` |  |
| `step` | `void (float)` |  |
| `armFirstLap` | `void ()` |  |
| `addCut` | `void ()` |  |
| `getCuts` | `int ()` |  |
| `isInOpenTrackTransition` | `bool ()` |  |
| `lap` | `void (bool)` |  |
| `split` | `void (int)` |  |
| `TimeTransponder` | `void (const TimeTransponder &)` |  |
| `TimeTransponder` | `void ()` |  |
| `operator=` | `TimeTransponder & (const TimeTransponder &)` |  |
| `__vecDelDtor` | `void * (unsigned int)` |  |

### `Track` (class, size 0x148 = 328, type index 0xaca3)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x8 | `IRayTrackCollisionProvider` | *(base class)* |
| 0x8 | 0x8 | `PhysicsEngine *` | `ksPhysics` |
| 0x10 | 0x18 | `std::vector<ICollisionObject *,std::allocator<ICollisionObject *> >` | `surfaces` |
| 0x28 | 0x18 | `std::vector<TimeLine,std::allocator<TimeLine> >` | `timeLines` |
| 0x40 | 0x40 | `mat44f` | `worldMatrix` |
| 0x80 | 0x8 | `std::unique_ptr<AISplineRecorder,std::default_delete<AISplineRecorder> >` | `aiSplineRecorder` |
| 0x88 | 0x1 | `bool` | `isOpen` |
| 0x90 | 0x8 | `std::unique_ptr<DRSManager,std::default_delete<DRSManager> >` | `drsMamanger` |
| 0x98 | 0x18 | `std::vector<SplineIndexBound,std::allocator<SplineIndexBound> >` | `startingBounds` |
| 0xb0 | 0x18 | `DynamicTrackData` | `dynamicTrack` |
| 0xc8 | 0x20 | `std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> >` | `name` |
| 0xe8 | 0x20 | `std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> >` | `config` |
| 0x108 | 0x20 | `std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> >` | `dataFolder` |
| 0x128 | 0x4 | `float` | `dynamicGripLevel` |
| 0x130 | 0x18 | `std::vector<float,std::allocator<float> >` | `sectorsNormalizedPositions` |

| method | signature | virtual |
|---|---|---|
| `Track` | `void (const Track &)` |  |
| `Track` | `void (PhysicsEngine *, const std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> > &, const std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> > &)` |  |
| `~Track` | `void ()` | virtual |
| `getDataFolder` | `std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> > ()` |  |
| `getName` | `std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> > ()` |  |
| `getConfig` | `std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> > ()` |  |
| `setWorldMatrix` | `void (mat44f)` |  |
| `addSurface` | `unsigned __int64 (const std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> > &, float *, int, unsigned short *, int, const SurfaceDef &, unsigned int)` |  |
| `rayCast` | `bool (const vec3f &, const vec3f &, RayCastResult *, float)` | virtual |
| `rayCastWithRayCaster` | `bool (const vec3f &, const vec3f &, RayCastResult *, float, IRayCaster *)` | virtual |
| `createRayCaster` | `IRayCaster * (float)` | virtual |
| `addTimeLine` | `void (const vec3f &, const vec3f &, TimeLineType)` |  |
| `initAISpline` | `void ()` |  |
| `step` | `void (float)` |  |
| `getDynamicGripLevel` | `float ()` |  |
| `isDynamic` | `bool ()` |  |
| `setGripLevelExternal` | `void (float)` |  |
| `getSector` | `int (float)` |  |
| `getSectorsCount` | `int ()` |  |
| `initDynamicTrack` | `void ()` |  |
| `initStartingBounds` | `void ()` |  |
| `operator=` | `Track & (const Track &)` |  |
| `__vecDelDtor` | `void * (unsigned int)` | intro virtual @0x0 |

### `TractionControl` (struct, size 0xa8 = 168, type index 0x985e)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x1 | `bool` | `isPresent` |
| 0x1 | 0x1 | `bool` | `isActive` |
| 0x4 | 0x4 | `float` | `slipRatioLimit` |
| 0x8 | 0x1 | `bool` | `isInAction` |
| 0xc | 0x4 | `float` | `frequency` |
| 0x10 | 0x8 | `Car *` | `car` |
| 0x18 | 0x4 | `float` | `minSpeedMS` |
| 0x1c | 0x4 | `float` | `timeAccumulator` |
| 0x20 | 0x4 | `unsigned int` | `currentMode` |
| 0x24 | 0x1 | `bool` | `lastValue` |
| 0x28 | 0x80 | `Curve` | `valueCurve` |

| method | signature | virtual |
|---|---|---|
| `~TractionControl` | `void ()` |  |
| `init` | `void (Car *)` |  |
| `step` | `void (float)` |  |
| `cycleMode` | `void (int)` |  |
| `getCurrentMode` | `std::pair<unsigned int,unsigned int> ()` |  |
| `TractionControl` | `void (const TractionControl &)` |  |
| `TractionControl` | `void ()` |  |
| `operator=` | `TractionControl & (const TractionControl &)` |  |
| `__vecDelDtor` | `void * (unsigned int)` |  |

### `Turbo` (class, size 0x24 = 36, type index 0x787d)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x4 | `float` | `userSetting` |
| 0x4 | 0x4 | `float` | `rotation` |
| 0x8 | 0x1c | `TurboDef` | `data` |

| method | signature | virtual |
|---|---|---|
| `Turbo` | `void (TurboDef &)` |  |
| `~Turbo` | `void ()` |  |
| `step` | `void (float, float, float)` |  |
| `getBoost` | `float ()` |  |
| `reset` | `void ()` |  |
| `setTurboBoostLevel` | `void (float)` |  |
| `getTurboBoostLevel` | `float ()` |  |
| `setWastegate` | `void (float)` |  |
| `getWastegate` | `float ()` |  |
| `getMaxBoost` | `float (bool)` |  |
| `setMaxBoost` | `void (float)` |  |
| `__vecDelDtor` | `void * (unsigned int)` |  |

### `Tyre` (struct, size 0x858 = 2136, type index 0x74fd)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0xc | `TyreInputs` | `inputs` |
| 0xc | 0x48 | `TyreData` | `data` |
| 0x58 | 0x290 | `TyreModelData` | `modelData` |
| 0x2e8 | 0xb8 | `TyreStatus` | `status` |
| 0x3a0 | 0x8 | `ISuspension *` | `hub` |
| 0x3a8 | 0x40 | `mat44f` | `worldRotation` |
| 0x3e8 | 0xc | `vec3f` | `unmodifiedContactPoint` |
| 0x3f4 | 0xc | `vec3f` | `contactPoint` |
| 0x400 | 0xc | `vec3f` | `contactNormal` |
| 0x410 | 0x8 | `SurfaceDef *` | `surfaceDef` |
| 0x418 | 0x1 | `bool` | `debugOutput` |
| 0x41c | 0x4 | `float` | `absOverride` |
| 0x420 | 0xe0 | `TyreThermalModel` | `thermalModel` |
| 0x500 | 0x18 | `std::vector<TyreCompoundDef,std::allocator<TyreCompoundDef> >` | `compoundDefs` |
| 0x518 | 0x20 | `std::function<void __cdecl(void)>` | `onStepCompleted` |
| 0x538 | 0x4 | `float` | `aiMult` |
| 0x540 | 0x38 | `BrushSlipProvider` | `slipProvider` |
| 0x578 | 0x10 | `TyreExternalInputs` | `externalInputs` |
| 0x588 | 0xc | `vec3f` | `roadRight` |
| 0x594 | 0xc | `vec3f` | `roadHeading` |
| 0x5a0 | 0x1 | `bool` | `useLoadForVKM` |
| 0x5a1 | 0x1 | `bool` | `driven` |
| 0x5a8 | 0x8 | `IRayTrackCollisionProvider *` | `rayCollisionProvider` |
| 0x5b0 | 0x4 | `float` | `oldAngularVelocity` |
| 0x5b4 | 0x4 | `float` | `totalSlideVelocity` |
| 0x5b8 | 0x40 | `mat44f` | `localWheelRotation` |
| 0x5f8 | 0xc | `vec3f` | `worldPosition` |
| 0x604 | 0x4 | `float` | `slidingVelocityY` |
| 0x608 | 0x4 | `float` | `slidingVelocityX` |
| 0x60c | 0x4 | `float` | `roadVelocityX` |
| 0x610 | 0x4 | `float` | `roadVelocityY` |
| 0x614 | 0x4 | `float` | `totalHubVelocity` |
| 0x618 | 0x4 | `float` | `rSlidingVelocityX` |
| 0x61c | 0x4 | `float` | `rSlidingVelocityY` |
| 0x620 | 0x8 | `IRayCaster *` | `rayCaster` |
| 0x628 | 0x4 | `int` | `index` |
| 0x630 | 0x10 | `SinSignalGenerator` | `shakeGenerator` |
| 0x640 | 0x8 | `Car *` | `car` |
| 0x648 | 0x4 | `int` | `currentCompoundIndex` |
| 0x64c | 0x1 | `bool` | `tyreBlanketsOn` |
| 0x650 | 0x4 | `const float` | `flatSpotK` |
| 0x658 | 0x8 | `ITyreModel *` | `tyreModel` |
| 0x660 | 0x1e8 | `SCTM` | `scTM` |
| 0x848 | 0x4 | `float` | `explosionTemperature` |
| 0x84c | 0x4 | `float` | `blanketTemperature` |
| 0x850 | 0x4 | `float` | `pressureTemperatureGain` |
| 0x854 | 0x4 | `float` | `localMX` |

| method | signature | virtual |
|---|---|---|
| `~Tyre` | `void ()` |  |
| `loadSensLinearD` | `float (const float, const float, const float)` | static |
| `loadSensExpD` | `float (const float, const float, const float)` | static |
| `init` | `void (ISuspension *, IRayTrackCollisionProvider *, std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> >, int, int, Car *)` |  |
| `step` | `void (float)` |  |
| `getFinalTyreRotation` | `mat44f ()` |  |
| `stepRotationMatrix` | `void (float)` |  |
| `reset` | `void ()` |  |
| `getRoadRight` | `vec3f ()` |  |
| `getRoadHeading` | `vec3f ()` |  |
| `getWorldPosition` | `vec3f ()` |  |
| `getDYWithExp` | `float (float)` |  |
| `getDXWithExp` | `float (float)` |  |
| `getDY` | `float (float)` |  |
| `getDX` | `float (float)` |  |
| `setCompound` | `bool (int)` |  |
| `getCompound` | `int ()` |  |
| `getDynamicK` | `float ()` |  |
| `getFxFyRatio` | `float (float)` |  |
| `getCorrectedD` | `float (float, float *)` |  |
| `getLiveRadius` | `float ()` |  |
| `getCamberedDy` | `float (float, float)` |  |
| `addGroundContact` | `void (const vec3f &, const vec3f &)` |  |
| `addTyreForces` | `void (const vec3f &, const vec3f &, SurfaceDef *, float)` |  |
| `addTyreForcesV10` | `void (const vec3f &, const vec3f &, SurfaceDef *, float)` |  |
| `updateAngularSpeed` | `void (float)` |  |
| `updateLockedState` | `void (float)` |  |
| `stepRelaxationLength` | `void (float, float, float, float)` |  |
| `stepDirtyLevel` | `void (float, const float)` |  |
| `stepThermalModel` | `void (float)` |  |
| `similarityF` | `float (float, float, float, float, float)` |  |
| `initCompounds` | `void (const std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> > &, int)` |  |
| `stepGrainBlister` | `void (float, float)` |  |
| `stepPuncture` | `void (const float, const float)` |  |
| `stepTyreBlankets` | `void (float)` |  |
| `stepFlatSpot` | `void (float, float)` |  |
| `generateCompoundNames` | `bool ()` |  |
| `rayCast` | `void (const vec3f &, const vec3f &, RayCastResult *)` |  |
| `addTyreForceToHub` | `void (const vec3f &, const vec3f &)` |  |
| `Tyre` | `void (const Tyre &)` |  |
| `Tyre` | `void ()` |  |
| `__vecDelDtor` | `void * (unsigned int)` |  |

### `TyreTester` (class, size 0x128 = 296, type index 0x372ce)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x38 | `ISuspension` | *(base class)* |
| 0x38 | 0x8 | `IRayTrackCollisionProvider` | *(base class)* |
| 0x40 | 0x8 | `Tyre *` | `tyre` |
| 0x48 | 0x4 | `float` | `slipAngle` |
| 0x4c | 0x4 | `float` | `velocity` |
| 0x50 | 0x4 | `float` | `load` |
| 0x58 | 0xc8 | `SurfaceDef` | `surf` |
| 0x120 | 0x8 | `SuspensionStatus` | `status` |

| method | signature | virtual |
|---|---|---|
| `TyreTester` | `void (const TyreTester &)` |  |
| `TyreTester` | `void (const std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> > &, int)` |  |
| `~TyreTester` | `void ()` | virtual |
| `getHubWorldMatrix` | `mat44f ()` | virtual |
| `getPointVelocity` | `vec3f (const vec3f &)` | virtual |
| `addForceAtPos` | `void (const vec3f &, const vec3f &, bool, bool)` | virtual |
| `addTorque` | `void (const vec3f &)` | virtual |
| `setSteerLengthOffset` | `void (float)` | virtual |
| `getSteerTorque` | `float ()` | virtual |
| `getHubAngularVelocity` | `vec3f ()` | virtual |
| `getSteerBasis` | `void (vec3f &, vec3f &)` | virtual |
| `rayCast` | `bool (const vec3f &, const vec3f &, RayCastResult *, float)` | virtual |
| `rayCastWithRayCaster` | `bool (const vec3f &, const vec3f &, RayCastResult *, float, IRayCaster *)` | virtual |
| `createRayCaster` | `IRayCaster * (float)` | virtual |
| `slipAngleSweep` | `std::vector<TyreTestFrame,std::allocator<TyreTestFrame> > (float, float, float, int)` |  |
| `slipRatioSweep` | `std::vector<TyreTestFrame,std::allocator<TyreTestFrame> > (float, float, float, int)` |  |
| `srSASweep` | `std::vector<TyreTestFrame,std::allocator<TyreTestFrame> > (float, float, float, float, int)` |  |
| `setVelocity` | `void (const Speed &)` |  |
| `getTyre` | `Tyre * ()` |  |
| `getBasePosition` | `vec3f ()` | virtual |
| `getHub` | `IRigidBody * ()` |  |
| `attach` | `void ()` | virtual |
| `getStatus` | `SuspensionStatus & ()` | virtual |
| `getK` | `float ()` | virtual |
| `getDamper` | `Damper * ()` | virtual |
| `getPackerRange` | `float ()` | virtual |
| `getDebugLines` | `std::vector<DebugLine,std::allocator<DebugLine> > (const mat44f &, const mat44f &)` | virtual |
| `setDamage` | `void (float)` | virtual |
| `getDamage` | `float ()` | virtual |
| `resetDamage` | `void ()` | virtual |
| `getMass` | `float ()` | virtual |
| `stop` | `void ()` | virtual |
| `getVelocity` | `vec3f ()` | virtual |
| `getLoad` | `float ()` |  |
| `step` | `void (float)` | virtual |
| `setERPCFM` | `void (float, float)` | virtual |
| `addLocalForceAndTorque` | `void (const vec3f &, const vec3f &, const vec3f &)` | virtual |
| `operator=` | `TyreTester & (const TyreTester &)` |  |
| `__vecDelDtor` | `void * (unsigned int)` | intro virtual @0x0 |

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

### `Wing` (class, size 0x310 = 784, type index 0x7712)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x250 | `WingData` | `data` |
| 0x250 | 0x44 | `WingState` | `status` |
| 0x298 | 0x18 | `std::vector<DynamicWingController,std::allocator<DynamicWingController> >` | `dynamicControllers` |
| 0x2b0 | 0x8 | `Car *` | `car` |
| 0x2b8 | 0x18 | `RaceEngineer` | `engineer` |
| 0x2d0 | 0x14 | `float[5]` | `damageCL` |
| 0x2e4 | 0x14 | `float[5]` | `damageCD` |
| 0x2f8 | 0x1 | `bool` | `hasDamage` |
| 0x2fc | 0x8 | `WingOverrideDef` | `overrideStatus` |
| 0x304 | 0x4 | `const float` | `SPEED_DAMAGE_COEFF` |
| 0x308 | 0x4 | `const float` | `SURFACE_DAMAGE_COEFF` |

| method | signature | virtual |
|---|---|---|
| `Wing` | `void (const Wing &)` |  |
| `Wing` | `void (Car *, INIReader &, int, bool)` |  |
| `~Wing` | `void ()` |  |
| `step` | `void (float)` |  |
| `setOverrideAngle` | `void (float)` |  |
| `clearOverrides` | `void ()` |  |
| `getCurrentModifiedAngle` | `float ()` |  |
| `stepDynamicControllers` | `void (float)` |  |
| `addDrag` | `void (vec3f &)` |  |
| `addLift` | `void (vec3f &)` |  |
| `__vecDelDtor` | `void * (unsigned int)` |  |

### `CollisionMeshODE` (class, size 0x30 = 48, type index 0x3775c)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x8 | `ICollisionObject` | *(base class)* |
| 0x8 | 0x8 | `dxTriMeshData *` | `trimeshData` |
| 0x10 | 0x8 | `dxGeom *` | `trimesh` |
| 0x18 | 0x8 | `float *` | `lvertices` |
| 0x20 | 0x8 | `unsigned short *` | `lindices` |
| 0x28 | 0x8 | `void *` | `userPointer` |

| method | signature | virtual |
|---|---|---|
| `CollisionMeshODE` | `void (const CollisionMeshODE &)` |  |
| `CollisionMeshODE` | `void (PhysicsCore *, float *, int, unsigned short *, int, unsigned long, unsigned long, unsigned int)` |  |
| `~CollisionMeshODE` | `void ()` | virtual |
| `release` | `void ()` | virtual |
| `setUserPointer` | `void (void *)` | virtual |
| `getUserPointer` | `void * ()` | virtual |
| `getTriangleNormal` | `vec3f (int)` |  |
| `getGroup` | `unsigned long ()` | virtual |
| `getMask` | `unsigned long ()` | virtual |
| `operator=` | `CollisionMeshODE & (const CollisionMeshODE &)` |  |
| `__vecDelDtor` | `void * (unsigned int)` | intro virtual @0x28 |

### `PhysicsCore` (class, size 0xa8 = 168, type index 0x37628)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x8 | `IPhysicsCore` | *(base class)* |
| 0x8 | 0x8 | `dxWorld *` | `id` |
| 0x10 | 0x8 | `dxSpace *` | `spaceStatic` |
| 0x18 | 0x8 | `dxSpace *` | `spaceDynamic` |
| 0x20 | 0x18 | `CoreCPUTimes` | `coreCPUTimes` |
| 0x38 | 0x8 | `dxJointGroup *` | `contactGroup` |
| 0x40 | 0x8 | `dxJointGroup *` | `contactGroupDynamic` |
| 0x48 | 0x8 | `dxJointGroup *` | `currentContactGroup` |
| 0x50 | 0x8 | `dxGeom *` | `ray` |
| 0x58 | 0x8 | `ICollisionCallback *` | `collisionCallback` |
| 0x60 | 0x4 | `int` | `noCollisionCounter` |
| 0x68 | 0x10 | `std::map<unsigned int,dxSpace *,std::less<unsigned int>,std::allocator<std::pair<unsigned int const ,dxSpace *> > >` | `staticSubSpaces` |
| 0x78 | 0x10 | `std::map<unsigned int,dxSpace *,std::less<unsigned int>,std::allocator<std::pair<unsigned int const ,dxSpace *> > >` | `dynamicSubSpaces` |
| 0x88 | 0x8 | `dxThreadingImplementation *` | `threading` |
| 0x90 | 0x8 | `dxThreadingThreadPool *` | `pool` |
| 0x98 | 0x8 | `double` | `totRayTime` |
| 0xa0 | 0x4 | `unsigned int` | `currentFrame` |

| method | signature | virtual |
|---|---|---|
| `PhysicsCore` | `void (const PhysicsCore &)` |  |
| `PhysicsCore` | `void ()` |  |
| `~PhysicsCore` | `void ()` | virtual |
| `resetCollisions` | `void ()` | virtual |
| `initMultithreading` | `void ()` | virtual |
| `step` | `void (float)` | virtual |
| `createRigidBody` | `IRigidBody * ()` | virtual |
| `release` | `void ()` | virtual |
| `createDistanceJoint` | `IJoint * (IRigidBody *, IRigidBody *, const vec3f &, const vec3f &)` | virtual |
| `reseatDistanceJointLocal` | `void (IJoint *, const vec3f &, const vec3f &)` | virtual |
| `reseatDistanceJointLength` | `void (IJoint *, float)` | virtual |
| `createBumpJoint` | `IJoint * (IRigidBody *, IRigidBody *, const vec3f &, float, float)` | virtual |
| `createSliderJoint` | `IJoint * (IRigidBody *, IRigidBody *, const vec3f &)` | virtual |
| `setSliderAxis` | `void (IJoint *, const vec3f &, const vec3f &)` | virtual |
| `createCollisionMesh` | `ICollisionObject * (float *, unsigned int, unsigned short *, int, const mat44f &, IRigidBody *, unsigned long, unsigned long, unsigned int)` | virtual |
| `rayCast` | `RayCastHit (const vec3f &, const vec3f &, dxGeom *)` |  |
| `rayCast` | `RayCastHit (const vec3f &, const vec3f &, float)` | virtual |
| `setCollisionCallback` | `void (ICollisionCallback *)` | virtual |
| `setRigidBodyIterations` | `void (int)` | virtual |
| `onCollision` | `void (dContactGeom *, int, dxGeom *, dxGeom *)` |  |
| `createBallJoint` | `IJoint * (IRigidBody *, IRigidBody *, const vec3f &)` | virtual |
| `createFixedJoint` | `IJoint * (IRigidBody *, IRigidBody *)` | virtual |
| `createRayCaster` | `IRayCaster * (float)` | virtual |
| `getCoreCPUTimes` | `CoreCPUTimes ()` | virtual |
| `setNoCollisionSteps` | `void (int)` | virtual |
| `getStaticSubSpace` | `dxSpace * (unsigned int)` |  |
| `getDynamicSubSpace` | `dxSpace * (unsigned int)` |  |
| `setERPCFM` | `void (float, float)` |  |
| `collisionStep` | `void (float)` |  |
| `operator=` | `PhysicsCore & (const PhysicsCore &)` |  |
| `__local_vftable_ctor_closure` | `void ()` |  |
| `__vecDelDtor` | `void * (unsigned int)` | intro virtual @0xa0 |

### `RayCaster` (class, size 0x18 = 24, type index 0x37998)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x8 | `IRayCaster` | *(base class)* |
| 0x8 | 0x8 | `dxGeom *` | `ray` |
| 0x10 | 0x8 | `PhysicsCore *` | `core` |

| method | signature | virtual |
|---|---|---|
| `RayCaster` | `void (const RayCaster &)` |  |
| `RayCaster` | `void (PhysicsCore *, float)` |  |
| `~RayCaster` | `void ()` | virtual |
| `rayCast` | `RayCastHit (const vec3f &, const vec3f &)` | virtual |
| `release` | `void ()` | virtual |
| `operator=` | `RayCaster & (const RayCaster &)` |  |
| `__vecDelDtor` | `void * (unsigned int)` | intro virtual @0x0 |

### `RigidBodyODE` (class, size 0x48 = 72, type index 0x377ee)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x8 | `IRigidBody` | *(base class)* |
| 0x8 | 0x8 | `dxBody *` | `id` |
| 0x10 | 0x18 | `std::vector<dxGeom *,std::allocator<dxGeom *> >` | `geoms` |
| 0x28 | 0x8 | `PhysicsCore *` | `core` |
| 0x30 | 0x18 | `std::vector<std::shared_ptr<BodyCollisionMesh>,std::allocator<std::shared_ptr<BodyCollisionMesh> > >` | `collisionMeshes` |

| method | signature | virtual |
|---|---|---|
| `RigidBodyODE` | `void (const RigidBodyODE &)` |  |
| `RigidBodyODE` | `void (PhysicsCore *)` |  |
| `~RigidBodyODE` | `void ()` | virtual |
| `setAutoDisable` | `void (bool)` | virtual |
| `setAngularVelocity` | `void (const vec3f &)` | virtual |
| `removeCollisionObjects` | `void ()` | virtual |
| `getMass` | `float ()` | virtual |
| `release` | `void ()` | virtual |
| `setMassExplicitInertia` | `void (float, float, float, float)` | virtual |
| `setMassBox` | `void (float, float, float, float)` | virtual |
| `getLocalInertia` | `vec3f ()` | virtual |
| `getWorldMatrix` | `mat44f (float)` | virtual |
| `localToWorld` | `vec3f (const vec3f &)` | virtual |
| `worldToLocal` | `vec3f (const vec3f &)` | virtual |
| `localToWorldNormal` | `vec3f (const vec3f &)` | virtual |
| `worldToLocalNormal` | `vec3f (const vec3f &)` | virtual |
| `stop` | `void (float)` | virtual |
| `getVelocity` | `vec3f ()` | virtual |
| `setVelocity` | `void (const vec3f &)` | virtual |
| `setPosition` | `void (const vec3f &)` | virtual |
| `setRotation` | `void (const mat44f &)` | virtual |
| `getPosition` | `vec3f (float)` | virtual |
| `getAngularVelocity` | `vec3f ()` | virtual |
| `getLocalAngularVelocity` | `vec3f ()` | virtual |
| `getLocalVelocity` | `vec3f ()` | virtual |
| `setBoxColliderMask` | `void (unsigned __int64, unsigned long)` | virtual |
| `addBoxCollider` | `unsigned __int64 (const vec3f &, const vec3f &, unsigned int, unsigned long, unsigned int)` | virtual |
| `addSphereCollider` | `void (const vec3f &, const float, unsigned int, ISphereCollisionCallback *)` | virtual |
| `addLocalForce` | `void (const vec3f &)` | virtual |
| `addLocalTorque` | `void (const vec3f &)` | virtual |
| `addLocalForceAtPos` | `void (const vec3f &, const vec3f &)` | virtual |
| `addLocalForceAtLocalPos` | `void (const vec3f &, const vec3f &)` | virtual |
| `addForceAtLocalPos` | `void (const vec3f &, const vec3f &)` | virtual |
| `getLocalPointVelocity` | `vec3f (const vec3f &)` | virtual |
| `getPointVelocity` | `vec3f (const vec3f &)` | virtual |
| `addForceAtPos` | `void (const vec3f &, const vec3f &)` | virtual |
| `addTorque` | `void (const vec3f &)` | virtual |
| `addMeshCollider` | `void (float *, unsigned int, unsigned short *, unsigned int, mat44f, unsigned long, unsigned long, unsigned int)` | virtual |
| `setMeshCollideCategory` | `void (unsigned int, unsigned long)` | virtual |
| `setMeshCollideMask` | `void (unsigned int, unsigned long)` | virtual |
| `getMeshCollideCategory` | `unsigned long (unsigned int)` | virtual |
| `getMeshCollideMask` | `unsigned long (unsigned int)` | virtual |
| `isEnabled` | `bool ()` | virtual |
| `setEnabled` | `void (bool)` | virtual |
| `operator=` | `RigidBodyODE & (const RigidBodyODE &)` |  |
| `__vecDelDtor` | `void * (unsigned int)` | intro virtual @0x148 |

