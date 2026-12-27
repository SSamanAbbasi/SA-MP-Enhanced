# Patch program

[The registry](../patches/catalog.json) tracks 220 investigation targets. A null value means no measurement or conclusion. A diagnostic may cover multiple targets. WIN-005 and WIN-011 have reproduced before/after results limited to project tools. The three default checks in the registry apply to the launcher. No gameplay patches are enabled.

## Reproduce the checks

The [optional x86 runtime](RUNTIME.md) handles two window cases and four independently selectable engine corrections. CI exercises only generated host images.

Run `./scripts/check-catalog.ps1` and `./scripts/build.ps1 -Configuration Release -Test`. CI checks the registry and runs the same native tests on synthetic data.

| Coverage | Automated evidence | Limit |
| --- | --- | --- |
| GTA-002, TIM-002 | runtime.window loads the actual ASI in a synthetic host and exercises close dispatch, focus, conflicts and teardown | Game behavior pending |
| TIM-009, TIM-008 | runtime.timing, runtime.devices and runtime.binding exercise fractional totals, x87/SSE preservation and frame dispatch | Live clock and frame behavior pending |
| TIM-001, GFX-002 | runtime.devices and runtime.binding exercise DirectInput loss, camera entry and restoring original calls | Simulated loss, separate local D3D9 HAL reset |
| WIN-005 | installation.inspect rejects the managed PE fixture previously accepted as native | Header validation cannot certify origin |
| WIN-011, MAP-011 | tests/active-maps.ps1 exercises declaration order, inactive duplicates, Unicode paths, missing maps, traversal rejection and immediate fixture removal | Offline tools only |
| WIN-014, GTA-001, R5-001 | installation.preflight tests changed binaries, malformed profile and missing or empty files | Eight presence/read checks, optional hash comparison. No runtime monitoring |
| MAP-001–005 | assets.img_directory | Directory and extents only |
| AST-001/002/007/013/015/016 | assets.renderware checks truncation, parents, dimensions and mip bounds | Single SA clump or PC D3D8/9 dictionary under a 128 MiB cap. Materials, plugins, geometry payloads, compression and rendering remain unverified |
| MAP-008/009/011/014/015 | assets.maps tests duplicate IDs, missing and cyclic LODs, malformed rows and nonfinite transforms | Lowercase text objs/tobj/anim minimum fields and inst rows. LOD links must be file-local. No binary IPL or mod override resolution |

For a private session, run `./scripts/use-local-profile.ps1` in the same PowerShell window before starting Enhanced. It reads previously recorded observation and archive evidence and sets SAMPE_LOCAL_PROFILE to a private absolute path. Three lowercase SHA-256 lines with LF endings identify gta_sa.exe, samp.dll and samp.exe in that order. A selected missing or mismatched profile blocks handoff. Without the variable, resource and native PE checks still run. The profile is trusted local input. Matching the test copy cannot certify a retail original or protect against changes after the check.

Use `sampe-img-check.exe` with loose IMG, DFF, TXD, IDE or IPL files. For an installed baseline, use `./scripts/check-active-maps.ps1 -GameDirectory <folder>`. It selects the supported text sections under data/maps in gta.dat order. Passing a whole directory can report duplicate IDs from inactive files. Skipped files have no validation result.

## Compatibility and recovery

The standalone tools report problems and never rewrite assets. Confirm the selected installation and restore missing files from the owner's trusted copy before retrying. No runtime hooks, binary rewrites or persistent patch settings are involved. Full-file hashing is synchronous and opt-in. Frame time, peak memory, multiplayer and legacy Windows effects remain unmeasured.

## Pinned upstream research

The local research folder is outside Git. Only selected source and documentation files were extracted. No third-party implementation is linked or distributed. Review licensing separately before any reuse.

| Source | License | Engineering decision |
| --- | --- | --- |
| [SilentPatch SA](https://github.com/CookiePLMonster/SilentPatch/blob/4aec736c4ebb2c48caae17c484fd4f7af077da91/SilentPatchSA/SilentPatchSA.cpp#L7550) | MIT | Test system-key handling separately from shutdown cleanup |
| [Framerate Vigilante](https://github.com/GTAmodding/FramerateVigilante/blob/5f8191f7308e1d7623768b396f867a8a2cccf27d/FramerateVigilante/FramerateVigilante.cpp#L114) | MIT | Compare time-step dependent behavior at controlled frame rates before assessing multiplayer impact |
| [Limit Adjuster](https://github.com/ThirteenAG/III.VC.SA.LimitAdjuster/blob/3681061a24283ce88f457511e0a3dd98d410ccab/source/Streaming.cpp#L43) | MIT | Measure x86 address space and D3D resource costs before raising streaming limits |
| [Mod Loader](https://github.com/thelink2012/modloader/blob/c44a5bdbf2e56223ca0023f25d4d2d1d996ec9b5/src/plugins/gta3/std.data/data_traits/gta.dat.cpp#L240) | MIT | Preserve the order of declared active maps when checking duplicate IDs |
| [GTA SA FusionFix](https://github.com/ThirteenAG/WidescreenFixesPack/tree/7411c56119258e1ec91636bb978d4e1a64aa7adc/source/GTASA.FusionFix) | GPL-3.0 | Compare HUD and aspect ratio behavior only. Current upstream excludes Windows 7 |

See [research notes](PATCH_RESEARCH.md) for reproduction criteria and [RenderWare layout](https://gtamods.com/wiki/RenderWare_binary_stream_file) for chunk structure.
