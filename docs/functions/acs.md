# `acs` (objects linked directly into acs.exe)

Addresses: acs.exe 1.16.4, sha256 `0df569c8…`, ImageBase 0x140000000
(docs/research/00-install.md). Decompilation lives in `ghidra_projects/decomp/`
(not in git); these notes are what was read from it.

## `SteamInit` (0x1401a7950) — DLC keys

After `SteamAPI_Init` (failure: `ERROR: Steam init failed`) it prints the Steam
name, IDs, sets up the crash guard, then for each DLC asks
`SteamApps()->BIsDlcInstalled(appId)` (ISteamApps vtable slot +0x38) and, when
true, registers the DLC's key twice: `KN5IO::addDLCKey(key)` (kn5 gate,
KunosSim.md) and `FolderEncrypter::keys.push_back(key)` (data.acd header gate,
ksCommon.md). The pairs, as immediates in the code:

| DLC app id | key | | DLC app id | key |
|---|---|---|---|---|
| 347990 (0x54f56) | 673425 (0xa4691) | | 509350 (0x7c5a6) | 313233 (0x4c791) |
| 404430 (0x62bce) | 912125 (0xdeafd) | | 526060 | 919969 |
| 423630 (0x676ce) | 781233 (0xbebb1) | | 540710 | 835647 |
| 467980 (0x7240c) | 243591 (0x3b787) | | 540711 | 591346 |
| 493190 (0x78686) | 743221 (0xb5735) | | 619680 | 517311 |
| | | | 675590 | 912346 |

(Extracted with `grep` over `ghidra_projects/decomp/steaminit.c`: the
`(plVar3,0x…)` argument and the following `addDLCKey(0x…)`.) These are exactly
the eleven non-zero keys found in kn5 headers. Our engine has no Steamworks: it
takes "installed" from the Steam client's own record — a `dlcappid` under
`InstalledDepots` in `steamapps/appmanifest_244210.acf` (all eleven are there in
this install).

## `PhysicsDriveThread` — the physics loop

Layout (`tools/pdb_type.py "Game Files/acs.pdb" PhysicsDriveThread`, size 0xb8):

| offset | type | name |
|---|---|---|
| 0x0 | `bool` | `hasStarted` |
| 0x4 | `std::atomic<unsigned int>` | `physicsLateLoops` |
| 0x8 | `std::atomic<int>` | `occupancy` |
| 0xc | `std::atomic<float>` | `cpuTimeAtomic` |
| 0x10 | `Event<double>` | `evPhysicsStepCompleted` |
| 0x28 | `double` | `timeScale` |
| 0x30 | `bool` | `useDirectInput` |
| 0x34 | `float` | `cpuTimeLocal` |
| 0x38 | `bool` | `shuttingDown` |
| 0x40 | `double` | `currentTime` |
| 0x48 | `double` | `startTime` |
| 0x50 | `PhysicsEngine &` | `engine` |
| 0x58 | `bool` | `isPaused` |
| 0x60 | `TimerProcess *` | `tProcess` |
| 0x68 | `std::thread` | `thread` |
| 0x78 | `bool` | `useTimerProcess` |
| 0x79 | `bool` | `setAffinityMask` |
| 0x7a | `bool` | `isPhysicsInitialized` |
| 0x80 | `double` | `lastStepTimestamp` |
| 0x88 | `DirectInput *` | `directInput` |
| 0x90 | `DICommandManager` | `diCommandManager` |

Methods: ctor 0x140122a60, dtor 0x140122fb0, `pause` 0x140123140,
`run` 0x140123150, `start` 0x140123480, `step` 0x140123560, `stop` 0x140123820.

### `PhysicsDriveThread::run` (0x140123150)

The thread body. Until `shuttingDown`:

1. **Once**, when `!isPhysicsInitialized`: `srand((uint)ksGetSystemTime())`; if
   `setAffinityMask`, `ksSetCurrentThreadAffinityMask(4)`; call vtable slot +8 of
   `engine.getCore()` (an `IPhysicsCore` method — which one: not established);
   set `isPhysicsInitialized`.
2. If `directInput` is null and `useDirectInput`, take `DirectInput::singleton()`.
3. **Not paused**:
   * if `PhysicsEngine::isTestMode` (static bool), `timeScale = 20.0`;
   * `now = ksGetTime() * timeScale` — **milliseconds** (double; see `ksGetTime`
     in ksCommon.md);
   * if `now - currentTime > 1000.0` (double immediate 0x408f400000000000): print
     `RESET PHYSICS TIMER`, `currentTime = now` — after more than a second behind,
     the backlog is dropped, not run;
   * while `currentTime < now` (written as `currentTime <= now && now != currentTime`):
     * poll DirectInput and step `diCommandManager` (when it is in use) — **input
       is read once per physics step**, before the step;
     * `t0 = ksGetQPTTime()`;
     * `currentTime += 3.0` (double 0x4008000000000000) — **the step is 3 ms**;
     * `engine.step(0.003f, currentTime, now)` — `dt` is the float 0.003f
       (0x3b449ba6 = 0.003000000026077032), the second argument is the step's own
       time, the third the wall time it is catching up to;
     * `cpuTimeLocal = (float)(ksGetQPTTime() - t0)`;
     * `occupancy = min(int(cpuTimeLocal * 0.33333334f * 100.0f), 300)` — the step's
       CPU time as a percentage of the 3 ms budget, clamped at 300 (the float
       constants 0x3eaaaaab and 0x42c80000; the clamp is `299 < x → 300`);
     * call every handler of `evPhysicsStepCompleted` with `engine.physicsTime`;
   * after the loop: if at least one step ran, `lastStepTimestamp = now` (Ghidra
     also shows a call into a folded allocator stub here — what it is: not
     established); if more than one ran, print `WAS LATE, HAD TO LOOP %d times`, and
     when `now > 30000.0` ms (0x40dd4c0000000000) also increment `physicsLateLoops`
     — late loops in the first 30 s are printed but not counted.
4. **Paused**: poll input as above, `occupancy = 0`, `cpuTimeLocal = 0`,
   `engine.stepPaused()`, `ksSleep(10)`.
5. `cpuTimeAtomic = cpuTimeLocal`; `ksSleep(0)`; repeat.

What follows from it:

* The physics rate is **333.33 Hz** — one step per 3 ms of `ksGetTime()` —
  established here, at the source (the CLAUDE.md "hearsay" row).
* The step count is driven by the wall clock, in milliseconds, as a double. The
  float `dt` handed to the step is a constant; it does not vary with timing.
* `timeScale` multiplies the clock (20× in test mode).
* The step's order within a step — what `PhysicsEngine::step` (0x140264760) does —
  is the next function to read.

Matches the running original: `log.txt` prints `WAS LATE, HAD TO LOOP n times`
(41 times in captures/acs-run2-log.txt, under CrossOver).
