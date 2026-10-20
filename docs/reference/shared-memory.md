# Shared memory page layouts (acs.pdb)

Generated: `tools/pdb_type.py "Game Files/acs.pdb" <type>`. Facts about the data layout; who writes each field and when is in docs/functions/acs.md.

### `SPageFilePhysics` (struct, size 0x250 = 592, type index 0x1d227)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x4 | `int` | `packetId` |
| 0x4 | 0x4 | `float` | `gas` |
| 0x8 | 0x4 | `float` | `brake` |
| 0xc | 0x4 | `float` | `fuel` |
| 0x10 | 0x4 | `int` | `gear` |
| 0x14 | 0x4 | `int` | `rpms` |
| 0x18 | 0x4 | `float` | `steerAngle` |
| 0x1c | 0x4 | `float` | `speedKmh` |
| 0x20 | 0xc | `float[3]` | `velocity` |
| 0x2c | 0xc | `float[3]` | `accG` |
| 0x38 | 0x10 | `float[4]` | `wheelSlip` |
| 0x48 | 0x10 | `float[4]` | `wheelLoad` |
| 0x58 | 0x10 | `float[4]` | `wheelsPressure` |
| 0x68 | 0x10 | `float[4]` | `wheelAngularSpeed` |
| 0x78 | 0x10 | `float[4]` | `tyreWear` |
| 0x88 | 0x10 | `float[4]` | `tyreDirtyLevel` |
| 0x98 | 0x10 | `float[4]` | `tyreCoreTemperature` |
| 0xa8 | 0x10 | `float[4]` | `camberRAD` |
| 0xb8 | 0x10 | `float[4]` | `suspensionTravel` |
| 0xc8 | 0x4 | `float` | `drs` |
| 0xcc | 0x4 | `float` | `tc` |
| 0xd0 | 0x4 | `float` | `heading` |
| 0xd4 | 0x4 | `float` | `pitch` |
| 0xd8 | 0x4 | `float` | `roll` |
| 0xdc | 0x4 | `float` | `cgHeight` |
| 0xe0 | 0x14 | `float[5]` | `carDamage` |
| 0xf4 | 0x4 | `int` | `numberOfTyresOut` |
| 0xf8 | 0x4 | `int` | `pitLimiterOn` |
| 0xfc | 0x4 | `float` | `abs` |
| 0x100 | 0x4 | `float` | `kersCharge` |
| 0x104 | 0x4 | `float` | `kersInput` |
| 0x108 | 0x4 | `int` | `autoShifterOn` |
| 0x10c | 0x8 | `float[2]` | `rideHeight` |
| 0x114 | 0x4 | `float` | `turboBoost` |
| 0x118 | 0x4 | `float` | `ballast` |
| 0x11c | 0x4 | `float` | `airDensity` |
| 0x120 | 0x4 | `float` | `airTemp` |
| 0x124 | 0x4 | `float` | `roadTemp` |
| 0x128 | 0xc | `float[3]` | `localAngularVel` |
| 0x134 | 0x4 | `float` | `finalFF` |
| 0x138 | 0x4 | `float` | `performanceMeter` |
| 0x13c | 0x4 | `int` | `engineBrake` |
| 0x140 | 0x4 | `int` | `ersRecoveryLevel` |
| 0x144 | 0x4 | `int` | `ersPowerLevel` |
| 0x148 | 0x4 | `int` | `ersHeatCharging` |
| 0x14c | 0x4 | `int` | `ersIsCharging` |
| 0x150 | 0x4 | `float` | `kersCurrentKJ` |
| 0x154 | 0x4 | `int` | `drsAvailable` |
| 0x158 | 0x4 | `int` | `drsEnabled` |
| 0x15c | 0x10 | `float[4]` | `brakeTemp` |
| 0x16c | 0x4 | `float` | `clutch` |
| 0x170 | 0x10 | `float[4]` | `tyreTempI` |
| 0x180 | 0x10 | `float[4]` | `tyreTempM` |
| 0x190 | 0x10 | `float[4]` | `tyreTempO` |
| 0x1a0 | 0x4 | `int` | `isAIControlled` |
| 0x1a4 | 0x30 | `float[3][4]` | `tyreContactPoint` |
| 0x1d4 | 0x30 | `float[3][4]` | `tyreContactNormal` |
| 0x204 | 0x30 | `float[3][4]` | `tyreContactHeading` |
| 0x234 | 0x4 | `float` | `brakeBias` |
| 0x238 | 0xc | `float[3]` | `localVelocity` |
| 0x244 | 0x4 | `int` | `P2PActivations` |
| 0x248 | 0x4 | `int` | `P2PStatus` |
| 0x24c | 0x4 | `int` | `currentMaxRpm` |

### `SPageFileGraphic` (struct, size 0x130 = 304, type index 0x1d21d)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x4 | `int` | `packetId` |
| 0x4 | 0x4 | `int` | `status` |
| 0x8 | 0x4 | `int` | `session` |
| 0xc | 0x1e | `wchar_t[15]` | `currentTime` |
| 0x2a | 0x1e | `wchar_t[15]` | `lastTime` |
| 0x48 | 0x1e | `wchar_t[15]` | `bestTime` |
| 0x66 | 0x1e | `wchar_t[15]` | `split` |
| 0x84 | 0x4 | `int` | `completedLaps` |
| 0x88 | 0x4 | `int` | `position` |
| 0x8c | 0x4 | `int` | `iCurrentTime` |
| 0x90 | 0x4 | `int` | `iLastTime` |
| 0x94 | 0x4 | `int` | `iBestTime` |
| 0x98 | 0x4 | `float` | `sessionTimeLeft` |
| 0x9c | 0x4 | `float` | `distanceTraveled` |
| 0xa0 | 0x4 | `int` | `isInPit` |
| 0xa4 | 0x4 | `int` | `currentSectorIndex` |
| 0xa8 | 0x4 | `int` | `lastSectorTime` |
| 0xac | 0x4 | `int` | `numberOfLaps` |
| 0xb0 | 0x42 | `wchar_t[33]` | `tyreCompound` |
| 0xf4 | 0x4 | `float` | `replayTimeMultiplier` |
| 0xf8 | 0x4 | `float` | `normalizedCarPosition` |
| 0xfc | 0xc | `float[3]` | `carCoordinates` |
| 0x108 | 0x4 | `float` | `penaltyTime` |
| 0x10c | 0x4 | `int` | `flag` |
| 0x110 | 0x4 | `int` | `idealLineOn` |
| 0x114 | 0x4 | `int` | `isInPitLane` |
| 0x118 | 0x4 | `float` | `surfaceGrip` |
| 0x11c | 0x4 | `int` | `mandatoryPitDone` |
| 0x120 | 0x4 | `float` | `windSpeed` |
| 0x124 | 0x4 | `float` | `windDirection` |
| 0x128 | 0x4 | `int` | `timeLimitSessionLeft` |
| 0x12c | 0x4 | `int` | `isEscMenuVisible` |

### `SPageFileStatic` (struct, size 0x2ac = 684, type index 0x1d222)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x1e | `wchar_t[15]` | `smVersion` |
| 0x1e | 0x1e | `wchar_t[15]` | `acVersion` |
| 0x3c | 0x4 | `int` | `numberOfSessions` |
| 0x40 | 0x4 | `int` | `numCars` |
| 0x44 | 0x42 | `wchar_t[33]` | `carModel` |
| 0x86 | 0x42 | `wchar_t[33]` | `track` |
| 0xc8 | 0x42 | `wchar_t[33]` | `playerName` |
| 0x10a | 0x42 | `wchar_t[33]` | `playerSurname` |
| 0x14c | 0x42 | `wchar_t[33]` | `playerNick` |
| 0x190 | 0x4 | `int` | `sectorCount` |
| 0x194 | 0x4 | `float` | `maxTorque` |
| 0x198 | 0x4 | `float` | `maxPower` |
| 0x19c | 0x4 | `int` | `maxRpm` |
| 0x1a0 | 0x4 | `float` | `maxFuel` |
| 0x1a4 | 0x10 | `float[4]` | `suspensionMaxTravel` |
| 0x1b4 | 0x10 | `float[4]` | `tyreRadius` |
| 0x1c4 | 0x4 | `float` | `maxTurboBoost` |
| 0x1c8 | 0x4 | `float` | `deprecated_1` |
| 0x1cc | 0x4 | `float` | `deprecated_2` |
| 0x1d0 | 0x4 | `int` | `penaltiesEnabled` |
| 0x1d4 | 0x4 | `float` | `aidFuelRate` |
| 0x1d8 | 0x4 | `float` | `aidTireRate` |
| 0x1dc | 0x4 | `float` | `aidMechanicalDamage` |
| 0x1e0 | 0x4 | `int` | `aidAllowTyreBlankets` |
| 0x1e4 | 0x4 | `float` | `aidStability` |
| 0x1e8 | 0x4 | `int` | `aidAutoClutch` |
| 0x1ec | 0x4 | `int` | `aidAutoBlip` |
| 0x1f0 | 0x4 | `int` | `hasDRS` |
| 0x1f4 | 0x4 | `int` | `hasERS` |
| 0x1f8 | 0x4 | `int` | `hasKERS` |
| 0x1fc | 0x4 | `float` | `kersMaxJ` |
| 0x200 | 0x4 | `int` | `engineBrakeSettingsCount` |
| 0x204 | 0x4 | `int` | `ersPowerControllerCount` |
| 0x208 | 0x4 | `float` | `trackSPlineLength` |
| 0x20c | 0x42 | `wchar_t[33]` | `trackConfiguration` |
| 0x250 | 0x4 | `float` | `ersMaxJ` |
| 0x254 | 0x4 | `int` | `isTimedRace` |
| 0x258 | 0x4 | `int` | `hasExtraLap` |
| 0x25c | 0x42 | `wchar_t[33]` | `carSkin` |
| 0x2a0 | 0x4 | `int` | `reversedGridPositions` |
| 0x2a4 | 0x4 | `int` | `PitWindowStart` |
| 0x2a8 | 0x4 | `int` | `PitWindowEnd` |

### `SPageFile` (struct, size 0x19c = 412, type index 0x1c31e)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x4 | `int` | `packetId` |
| 0x4 | 0x40 | `wchar_t[32]` | `carModel` |
| 0x44 | 0x40 | `wchar_t[32]` | `track` |
| 0x84 | 0x4 | `float` | `maxTorque` |
| 0x88 | 0x4 | `float` | `maxPower` |
| 0x8c | 0x4 | `int` | `gear` |
| 0x90 | 0x4 | `int` | `rpms` |
| 0x94 | 0x4 | `int` | `maxRpm` |
| 0x98 | 0x14 | `wchar_t[10]` | `currentTime` |
| 0xac | 0x14 | `wchar_t[10]` | `lastTime` |
| 0xc0 | 0x14 | `wchar_t[10]` | `bestTime` |
| 0xd4 | 0x14 | `wchar_t[10]` | `split` |
| 0xe8 | 0x4 | `float` | `gas` |
| 0xec | 0x4 | `float` | `brake` |
| 0xf0 | 0x4 | `float` | `fuel` |
| 0xf4 | 0x4 | `float` | `maxFuel` |
| 0xf8 | 0x4 | `float` | `speed` |
| 0xfc | 0x4 | `int` | `completedLaps` |
| 0x100 | 0x4 | `int` | `position` |
| 0x104 | 0x4 | `int` | `numCars` |
| 0x108 | 0x4 | `int` | `numberOfLaps` |
| 0x10c | 0x4 | `int` | `iCurrentTime` |
| 0x110 | 0x4 | `int` | `iLastTime` |
| 0x114 | 0x4 | `int` | `iBestTime` |
| 0x118 | 0xc | `float[3]` | `accG` |
| 0x124 | 0x10 | `float[4]` | `suspensionTravel` |
| 0x134 | 0x10 | `float[4]` | `wheelSlip` |
| 0x144 | 0x10 | `float[4]` | `wheelLoad` |
| 0x154 | 0x10 | `float[4]` | `suspensionMaxTravel` |
| 0x164 | 0x4 | `float` | `distanceTraveled` |
| 0x168 | 0x4 | `int` | `isInPit` |
| 0x16c | 0x4 | `int` | `currentSector` |
| 0x170 | 0x4 | `int` | `currentSectorTime` |
| 0x174 | 0x4 | `int` | `sectorCount` |
| 0x178 | 0x10 | `float[4]` | `wheelsPressure` |
| 0x188 | 0x4 | `int` | `drs` |
| 0x18c | 0x4 | `float` | `tc` |
| 0x190 | 0x4 | `float` | `heading` |
| 0x194 | 0x4 | `float` | `pitch` |
| 0x198 | 0x4 | `float` | `roll` |

### `SharedMemoryElement` (struct, size 0x18 = 24, type index 0x19a9c)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x8 | `void *` | `hMapFile` |
| 0x8 | 0x8 | `unsigned char *` | `mapFileBuffer` |
| 0x10 | 0x4 | `int` | `packetId` |
| 0x14 | 0x4 | `int` | `nullCounts` |

### `CarPhysicsInfo` (struct, size 0x140 = 320, type index 0xb07a)

| offset | size | type | name |
|---|---|---|---|
| 0x0 | 0x4 | `float` | `steerLock` |
| 0x4 | 0x4 | `int` | `maxGear` |
| 0x8 | 0x4 | `float` | `caster` |
| 0xc | 0x10 | `float[4]` | `tyreRadius` |
| 0x1c | 0x10 | `float[4]` | `tyreWidth` |
| 0x2c | 0x4 | `float` | `totalMass` |
| 0x30 | 0x4 | `float` | `bodyMass` |
| 0x34 | 0x10 | `float[4]` | `unsprungWeights` |
| 0x48 | 0x18 | `std::vector<WingData,std::allocator<WingData> >` | `wingData` |
| 0x60 | 0x4 | `float` | `maxTorqueNM` |
| 0x64 | 0x4 | `float` | `maxPowerW` |
| 0x68 | 0x10 | `float[4]` | `bumpStopsUp` |
| 0x78 | 0x10 | `float[4]` | `bumpStopsDn` |
| 0x88 | 0x8 | `double` | `maxFuel` |
| 0x90 | 0x18 | `vec3f[2]` | `ridePickupPoint` |
| 0xa8 | 0x30 | `vec3f[4]` | `susBasePos` |
| 0xd8 | 0x18 | `std::vector<std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> >,std::allocator<std::basic_string<wchar_t,std::char_traits<wchar_t>,std::allocator<wchar_t> > > >` | `tyreCompounds` |
| 0xf0 | 0x4 | `float` | `minHeightM` |
| 0xf4 | 0x10 | `float[4]` | `wheelAngularInertia` |
| 0x104 | 0x8 | `KPI` | `kpi` |
| 0x10c | 0x4 | `float` | `maxTurboBoost` |
| 0x110 | 0x4 | `int` | `turboCount` |
| 0x114 | 0x4 | `float` | `kersMaxJ` |
| 0x118 | 0x4 | `float` | `ersMaxJ` |
| 0x11c | 0x4 | `float` | `powerClassIndex` |
| 0x120 | 0x1 | `bool` | `hasKERS` |
| 0x121 | 0x1 | `bool` | `hasERS` |
| 0x122 | 0x1 | `bool` | `hasCockpitERSRecovery` |
| 0x123 | 0x1 | `bool` | `hasCockpitERSDeliveryProfile` |
| 0x124 | 0x1 | `bool` | `hasCockpitEngineBrake` |
| 0x125 | 0x1 | `bool` | `hasCockpitERSMguHMode` |
| 0x126 | 0x1 | `bool` | `hasDRS` |
| 0x128 | 0x4 | `int` | `engineBrakeSettingsCount` |
| 0x12c | 0x4 | `int` | `ersPowerControllerCount` |
| 0x130 | 0x4 | `int` | `engineDamageRPM` |
| 0x134 | 0x1 | `bool` | `hasAdjustableTurbo` |
| 0x138 | 0x4 | `int` | `maxRpm` |

no complete type named 'AC_STATUS' (try --list)

no complete type named 'AC_SESSION_TYPE' (try --list)

no complete type named 'AC_FLAG_TYPE' (try --list)

no complete type named 'PenaltyShortcut' (try --list)

