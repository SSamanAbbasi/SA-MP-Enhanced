# Native window compatibility and timer research

## Deployment boundary

The normal launcher still delegates to the original SA-MP client. Building produces a separate x86 DLL named `sampe-runtime.asi`. Nothing installs it, loads an ASI loader or changes the game directory. All corrections are off by default. Local tests use a generated host and never start the game. Keep this experimental module out of public multiplayer sessions.

The window module targets the owner-selected private test profile. The launcher can run without a profile, but the module requires one. The profile is trusted local input, not a certificate of retail provenance. The approved local modified test copy and original release qualification remain distinct.

A compatible host must call [InitializeASI](https://github.com/ThirteenAG/Ultimate-ASI-Loader/blob/master/readme.md) outside the loader lock on the game UI thread. No particular external loader has been tested or bundled. A loader that only calls DllMain leaves this module inert. The ABI also exposes `SAMPEStatus()` and `ShutdownSAMPE()` using the C calling convention. The latter is idempotent and only detaches an active instance on its owning thread.

## Activation and recovery

1. The session variable `SAMPE_WINDOW_FIXES` accepts exactly `close`, `capture` or `close,capture`. Missing or unknown values disable both fixes.
2. Require the GTA executable name, three native PE roles, resource checks and an exact SHA-256 match to all three private entries selected by `SAMPE_LOCAL_PROFILE`. No fingerprint enters the module or repository.
3. Reject known overlapping plugin names SilentPatchSA.asi, GTASA.FusionFix.asi and GTASA.WidescreenFix.asi. A late conflict switches both fixes off at the next affected message. Renamed or unknown plugins are outside this check.
4. Subclass only the unowned GTA top-level window on the current thread. If the window is created later, discovery retries every 100 ms as the thread pumps messages, for up to 30 seconds. The subclass and discovery timer never operate across processes.
5. The module stops discovery after attachment. Window destruction or explicit shutdown removes the callback. Windows may dispatch queued timer callbacks after cancellation, so the module stays mapped until process exit. To restore the original path, clear the session flag and restart without the optional module.

Status codes are 0 off, 1 rejected host, 2 waiting, 3 attached, 4 conflict and 5 setup failure. Attachment does not establish a successful join or a corrected engine shutdown.

## Corrections and evidence

| Target | Behavior in synthetic tests | Limits |
| --- | --- | --- |
| GTA-002 | A hidden ANSI window consumes Alt+F4. With the close correction, the initial system-key message posts one SC_CLOSE request through normal window dispatch. Repeats do not duplicate it. Plain F4, Alt+Enter, key-up and unrelated windows pass through. | No forced termination. The game decides how to handle the request. Exit crashes, hangs and multiplayer cleanup remain untested. |
| TIM-002 | On deactivation or focus loss, release stale Win32 mouse capture only when this window owns it. A different window retains its capture. | No global cursor clipping, DirectInput reacquisition or key synthesis. Actual device recovery is unverified. |
| TIM-009 | A separate native library carries fractional milliseconds independently for game, non-clipped, pause and script channels. Invalid input and overflow leave the prior balance intact. New sessions reset all four channels. | Offline arithmetic only. No validated game timer binding exists. The ASI does not call this library or modify simulation, frame pacing or network timing. |

Run `ctest --test-dir build/Release -R runtime -V` after building. The window fixture uses only newly built binaries, synthetic resource markers and ephemeral hashes. It tests profile refusal, delayed discovery, cancellation, repeated initialization, restoration, per-fix flags, wrong-thread shutdown and conflicting modules. Ten consecutive Release window runs passed on the development host.

The 60-second synthetic replay compares truncating each supplied frame delta with carrying fractions. At 60 FPS the former emits 57,600 ms and the latter 60,000 ms. At 144 FPS the values are 51,840 and 60,000 ms. At 2,000 FPS they are 0 and 60,000 ms. These are arithmetic comparisons only. Tests cover nine constant rates and 100,000 mixed durations against an integer reference. No gameplay, frame-time or peak memory benchmark has been run.

## Source and compatibility notes

Independent implementation based on research into SilentPatch's MIT-licensed [system-key handling](https://github.com/CookiePLMonster/SilentPatch/blob/4aec736c4ebb2c48caae17c484fd4f7af077da91/SilentPatchSA/SilentPatchSA.cpp#L7550), [cursor lifecycle](https://github.com/CookiePLMonster/SilentPatch/blob/4aec736c4ebb2c48caae17c484fd4f7af077da91/SilentPatchSA/SilentPatchSA.cpp#L4556) and [separate timer remainders](https://github.com/CookiePLMonster/SilentPatch/blob/4aec736c4ebb2c48caae17c484fd4f7af077da91/SilentPatchSA/SilentPatchSA.cpp#L5303). No upstream machine instructions, game addresses or plugin binaries are included.

The Release module imports USER32, COMCTL32, KERNEL32 and bcrypt. MSVC PE inspection confirms native x86, ASLR and NX. Windows 7 SP1, actual loader startup order, the retail game and original R5-1 gameplay still require separate testing.
