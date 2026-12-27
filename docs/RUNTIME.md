# Native x86 runtime

## Deployment boundary

The installed launcher is one native x86 file, `sampe.exe`. CMake builds `components/sampe-runtime.asi` as an intermediate module and embeds its bytes, SHA-256 digest and license notices in the executable. Run `sampe.exe --check-runtime` to check the embedded bytes without starting a game. The digest detects corruption. It cannot authenticate the publisher of an executable.

All corrections are off by default. Select one or more options and use **Start offline** on a separately staged game with the pinned loader. The launcher checks the private profile, creates `scripts/sampe-runtime.asi` exclusively, verifies it and holds a read lock during play. The game receives the selected flags in its own environment. The launcher waits for exit and removes only the file it created. Closing the launcher during offline play minimizes it. A forced termination or a file lock may leave a file behind. Inspect the offline scripts directory before retrying. Enhanced refuses to replace an existing ASI at that path.

The window module targets the owner-selected private test profile. The launcher can run without a profile, but the module requires one. The profile is trusted local input, not a certificate of retail provenance. The approved local modified test copy and original release qualification remain distinct.

A compatible host must call [InitializeASI](https://github.com/ThirteenAG/Ultimate-ASI-Loader/blob/master/readme.md) outside the loader lock on the game UI thread. Ultimate ASI Loader v10.1.4 Win32 passed the synthetic host test on the development machine. A loader that only calls DllMain leaves this module inert. The ABI also exposes `SAMPEStatus()`, `SAMPEEngineFlags()` and `ShutdownSAMPE()` using the C calling convention. Shutdown is idempotent and only detaches an active instance on its owning thread.

## Private client package

An optional local `sampe.ini` beside `sampe.exe` selects package mode. Keep the preset, game copies and profile outside the public source tree. This example uses a reserved test hostname.

```ini
[Session]
Server=play.example.test
Port=7777
PlayerName=Example_01
PrivateProfile=..\private\test.sha256
```

Paths resolve relative to the launcher. Place the original multiplayer installation in `client/` and the staged single-player installation in `offline/`. Run `sampe.exe --check-package` to check both installations, the preset, the loader and the embedded module without starting either game. Exit code zero means the local checks passed. Server availability and login require a separate test.

**Connect** checks the private profile and rejects root ASIs, `dinput8.dll` and common extension directories in the multiplayer copy. It opens the original `client/samp.exe` with the configured host and port. The offline runtime stays inactive. Keep Enhanced open while playing. It sets the original SA-MP game path and nickname in the current user's registry on Connect. Normal launcher exit restores each previous value if it still matches the temporary override. A forced exit can leave those settings in place. Without a preset, the normal local connection and saved settings flow remains available.

## Private staging and checks

Build Release with tests. The staging script expects the original private observation and archive evidence, an unextended phase-03 test copy, and a separately obtained [v10.1.4 Win32 loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader/releases/tag/v10.1.4) at `../tools/ual-10.1.4-x86/dinput8.dll`. The loader digest in the scripts is public. The scripts do not print game hashes.

```powershell
./scripts/stage-runtime.ps1 -Name runtime-01
./scripts/preview-runtime.ps1 -Name runtime-01 -Fixes timers,frames,mouse,d3d9
```

Staging refuses to overwrite an existing destination. It copies about 4.1 GB into a sibling game-test directory, adds the loader, its configuration and notices, and leaves the scripts directory empty. Preview checks the profile, nine call destinations and module identities without running the game. Only adding `-Launch` starts the private offline GTA executable. Begin live testing with one flag per run. Settings and saved games in the Windows user profile are still shared. Offline preview leaves the SA-MP registry alone. For a completely loader-free baseline use the untouched installation.

## Engine binding

`SAMPE_ENGINE_FIXES` accepts a comma-separated subset of the four names below. Unknown, empty or repeated tokens disable the engine set. Window flags remain independent. SAMPEEngineFlags returns the bitmask of installed features.

| Bit | Flag | Binding and scope |
| --- | --- | --- |
| 1 | timers | Four x87 conversions. Game and script receive deltas. Pause and non-clipped counters receive unsigned totals. Separate residuals prevent loss of fractional milliseconds. The adapters preserve live lower x87 and SSE values. |
| 2 | frames | Sample QueryPerformanceCounter at idle dispatch. The limiter reads elapsed ticks from that boundary. Fall back to the original sample on first use, focus transitions or a counter error. Preserve the stock cap and frame selection logic. |
| 4 | mouse | Bound DirectInput reads to one acquisition attempt and one retry per foreground poll. Losing priority returns promptly. A focus transition permits one new acquisition opportunity for a non-acquired device. |
| 8 | d3d9 | Check cooperative level on the window thread at the two main camera entry points. Skip a scene on DEVICELOST. Pass NOTRESET and all other states to the original RenderWare path. No replacement reset, resource ownership or device lifetime management. |

The fixed US 1.0 table is compiled into the module. No configuration supplies addresses. Before installation, check the selected private profile, image base, mapped pages and all selected original call destinations. If a call is already redirected, refuse the set. Installation happens inside the current process on the UI thread. On failure roll back in reverse order. Shutdown restores only calls still owned by the module. No executable file is edited. Named plugin checks cannot rule out every third-party conflict.

## Activation and recovery

1. The session variable `SAMPE_WINDOW_FIXES` accepts exactly `close`, `capture` or `close,capture`. Missing or unknown values disable both fixes.
2. Require the GTA executable name, three native PE roles, resource checks and an exact SHA-256 match to all three private entries selected by `SAMPE_LOCAL_PROFILE`. No fingerprint enters the module or repository.
3. Reject known overlapping plugin names SilentPatchSA.asi, GTASA.FusionFix.asi and GTASA.WidescreenFix.asi. Engine flags also check FramerateVigilante.asi and FramerateVigilanteSA.asi. A late conflict requests removal on a focus transition or affected system key.
4. Subclass only the unowned GTA top-level window on the current thread. If the window is created later, discovery retries every 100 ms as the thread pumps messages, for up to 30 seconds. The subclass and discovery timer never operate across processes.
5. The module stops discovery after attachment. Window destruction or explicit shutdown removes the callback. Windows may dispatch queued timer callbacks after cancellation, so the module stays mapped until process exit. To restore the original path, clear the session flag and restart without the optional module.

Status codes are 0 off, 1 rejected host, 2 waiting, 3 attached, 4 conflict and 5 setup failure. Attachment does not establish a successful join or a corrected engine shutdown.

## Corrections and evidence

| Target | Behavior in synthetic tests | Limits |
| --- | --- | --- |
| GTA-002 | A hidden ANSI window consumes Alt+F4. With the close correction, the initial system-key message posts one SC_CLOSE request through normal window dispatch. Repeats do not duplicate it. Plain F4, Alt+Enter, key-up and unrelated windows pass through. | No forced termination. The game decides how to handle the request. Exit crashes, hangs and multiplayer cleanup remain untested. |
| TIM-002 | On deactivation or focus loss, release stale Win32 mouse capture only when this window owns it. A different window retains its capture. | No global cursor clipping, DirectInput reacquisition or key synthesis. Actual device recovery is unverified. |
| TIM-009, TIM-008 | A generated fixed-layout x86 host exercises the production ASI and checks fractions, preserved registers, dispatch, rebasing and restoration. | No live frame-time or drift measurement. |
| TIM-001, GFX-002 | Simulated repeated input loss, failed acquisition, competing foreground app, lost graphics device and owner recovery. Separate real D3D9 HAL test before and after a test-owned reset. | No actual Alt+Tab or multiplayer reproduction. |

Run `ctest --test-dir build/Release -R runtime -V` after building. The fixtures use only newly built binaries, synthetic resource markers and ephemeral hashes. Only the artificial test host uses a fixed base. The shipped ASI keeps ASLR and NX. Five consecutive Release binding tests passed. For local hardware testing use `build/Release/engine_tests.exe --d3d9`. For optional automatic loading, run the following from the repository root.

```powershell
$build = (Resolve-Path build/Release).Path
$loader = (Resolve-Path ../tools/ual-10.1.4-x86/dinput8.dll).Path
cmake --install "$build" --prefix "$build/package"
cmake "-DHOST=$build/engine_host.exe" "-DPLUGIN=$build/components/sampe-runtime.asi" "-DLOADER=$loader" "-DLAUNCHER=$build/package/sampe.exe" -P tests/runtime_fixture.cmake
```

The 60-second synthetic replay compares truncating each supplied frame delta with carrying fractions. At 60 FPS the former emits 57,600 ms and the latter 60,000 ms. At 144 FPS the values are 51,840 and 60,000 ms. At 2,000 FPS they are 0 and 60,000 ms. These are arithmetic comparisons only. Tests cover nine constant rates and 100,000 mixed durations against an integer reference. No gameplay, frame-time or peak memory benchmark has been run.

## Source and compatibility notes

See [MIT notices](RUNTIME_NOTICES.md) and SilentPatch's [clock adapters](https://github.com/CookiePLMonster/SilentPatch/blob/4aec736c4ebb2c48caae17c484fd4f7af077da91/SilentPatchSA/SilentPatchSA.cpp#L5303) and [limiter sampling](https://github.com/CookiePLMonster/SilentPatch/blob/4aec736c4ebb2c48caae17c484fd4f7af077da91/SilentPatchSA/SilentPatchSA.cpp#L7064). Additional references include the [community mouse model](https://github.com/gta-reversed/gta-reversed/blob/master/source/game_sa/Pad.cpp), [RenderWare device access](https://github.com/gta-reversed/gta-reversed/blob/master/source/game_sa/RenderWare/RenderWare.h), [DirectInput loss guidance](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ee416314(v=vs.85)) and [D3D9 device states](https://learn.microsoft.com/en-us/windows/win32/api/d3d9/nf-d3d9-idirect3ddevice9-testcooperativelevel). No game code, binaries or private fingerprints are distributed.

The Release module imports USER32, COMCTL32, KERNEL32 and bcrypt. MSVC PE inspection confirms native x86, ASLR and NX. Windows 7 SP1, actual loader startup order, the retail game and original R5-1 gameplay still require separate testing.
