# Project status

## Integrated launcher and private client package

A hidden startup check of the private installation verified the displayed nickname, endpoint, profile match, enabled Connect and Start offline buttons, and the four selectable options. The launcher closed normally without starting either game.

The Release install contains only `sampe.exe`. Its embedded runtime and the two private game copies passed local checks. The four-feature synthetic run used the installed launcher and pinned loader, restored all nine call sites and removed the temporary module. All 17 tests passed in Debug, Release and RelWithDebInfo, including preset validation, argument delivery to a stand-in client, registry restoration and embedded resource integrity. The launcher, intermediate module and archive checker passed native x86 PE inspection in each build. Real gameplay and an external server join through the preset remain untested.

## Optional runtime

The [x86 ASI](RUNTIME.md) now connects four optional engine features to nine US 1.0 calls. Read-only inspection matched the private test copy. The synthetic x86 host loaded the module automatically with the pinned loader, exercised the adapters and restored all calls. A separate local D3D9 HAL test rendered before and after a test-owned reset. A private copy is staged outside the repository. No GTA or multiplayer session was run and release certification remains open.

## Core checks and patch research

See the [patch catalog](PATCH_CATALOG.md). All ten Debug and Release tests passed locally and both output tools passed native x86 audits. Read-only checks matched the private test profile, accepted 87 loose DFF/TXD files and checked 23,526 records in 99 active maps. Four maps lacked supported sections. No new gameplay or Windows 7 run was made.

Phase 01 is complete. Phase 03 passed on the owner-approved local test baseline. Phase 02 release provenance still needs an original GTA 1.0 US executable and documented provenance for all three binaries. See the [20-phase roadmap](../PLANS.md).

Phase 04's guest test is deferred pending a Windows 7 SP1 x86 system. Phase 05
implementation and automated tests are complete. Enhanced stores the installation
path, favorites, and recent local launches, and reads and updates the nickname
used by the original launcher. Automated tests cover persistence, ordering,
validation, and recovery from invalid saved values. Interactive settings and
live nickname tests are deferred.

Phase 06 implementation and automated verification are complete. The native
query library decodes SA-MP server information over UDP, with a bounded reply
buffer, a monotonic timeout and cancellation before or during a request. Tests
use a synthetic loopback server. Live server validation and server-browser
integration remain open.

| Area | Evidence |
|---|---|
| Toolchain | Reused VS 2022 Build Tools with MSVC 19.44, SDK 10.0.19041.0, CMake 4.4.3, and Ninja 1.13.2. |
| Local builds | Debug, Release, and RelWithDebInfo compiled as native x86. Both CTest cases passed in each configuration. |
| Release PE | Launcher is native I386 PE32 with Windows subsystem version 6.01, ASLR, and DEP. Its direct dependencies are KERNEL32, USER32, GDI32, and OLE32. PE metadata and direct dependencies alone cannot establish Windows 7 compatibility. |
| GTA installation | The supplied GTA executable has a HOODLUM modification marker, now surfaced in the launcher's installation report. Five observed hashes matched after development. |
| SA-MP archive | Recovered `samp.exe` and `samp.dll` by static extraction. Both passed the x86 PE32 and executable/DLL role checks. The archived installer is unsigned and matched checksums published by two community sources. Private evidence is outside the repository. [Archive](https://github.com/Struptos/sa-mp-archive) · [SHA-256 source](https://sanandreasstories.com/community/files/file/14-sa-mp-037-r5-1/) · [Second checksum source](https://samp.romzes.com/) |
| Assets | Synthetic IMG v2 directory tests and read-only validation of eight supplied IMG archives passed, covering 21,058 entries. Model, texture, collision payloads and in-game loading are untested. |
| Windows | Local build, automated tests, and a hidden launcher startup smoke test passed on Windows 11 build 22631. Interactive UI and the mandatory Windows runtime matrix remain open. |
| Multiplayer | On Windows 11 build 22631, the original launcher and Enhanced's Connect locally command each completed two joins and two observed disconnects against one loopback-only open.mp v1.6.7.3218 server per run. The second join in each run verified reconnect. The original R5-1 DLL was observed loaded in each game process. The staged GTA executable was the owner-approved modified build, with hashes rechecked after testing. |
| CI | Debug, Release, and RelWithDebInfo each passed the build, CTest, and native PE32 audit in [GitHub Actions](https://github.com/SSamanAbbasi/SA-MP-Enhanced/actions/runs/52096746889) for foundation commit `8da73b0`. |
| Delivery | Installer, rollback, performance baseline, and release artifacts remain open. |

See [next actions](NEXT_ACTIONS.md) for what can resume alongside original-binary acquisition.
