# SA-MP Enhanced roadmap

Work through the phases in order. A separately approved local test baseline may
be used to gather evidence for a later phase while original-release verification
remains open. Record the evidence for each exit criterion in
the [project status](docs/PROJECT_STATUS.md) before beginning the next phase.
Phases with unmet dependencies stay open. See [next actions](docs/NEXT_ACTIONS.md)
for the current work.

| Phase | Deliverable | Exit criterion |
|---|---|---|
| 01 | Inventory and native x86 development foundation | Workspace inventory is recorded privately. Debug, Release, and RelWithDebInfo pass local tests and GitHub CI. Release executables pass the native PE32 audit. |
| 02 | Original binary provenance | The original GTA SA 1.0 US executable and SA-MP R5-1 launcher and DLL pass the approved private manifest check. |
| 03 | Startup and direct connection | The original R5-1 client connects to a controlled local server through the project launcher. Repeat startup, disconnect, and reconnect tests pass. |
| 04 | Legacy Windows baseline | The launcher runs on a clean Windows 7 SP1 x86 system and passes startup, folder selection, and direct connection checks. |
| 05 | Launcher settings and recovery | Installation path, nickname, favorites, and history persist. Invalid settings produce actionable errors and recover safely. |
| 06 | Server query engine | The client decodes documented replies with bounded resource use. Timeouts, cancellation, and malformed reply tests pass. |
| 07 | Server browser | Favorites, history, and legitimate discovery work with search, sorting, filters, and asynchronous refresh. |
| 08 | Native UI and rendering | Home, browser, settings, and diagnostics are usable with Direct2D and a tested fallback. |
| 09 | Persian, English, and accessibility | RTL, mixed-script text, keyboard navigation, screen reader controls, and supported DPI settings pass targeted checks. |
| 10 | Version-scoped runtime framework | Fingerprint gating, dependencies, conflicts, profiles, and safe mode pass configuration and failure tests. |
| 11 | Verified GTA fixes | Selected reproducible GTA problems have minimal corrections with regression tests and before-and-after evidence. |
| 12 | Verified R5-1 fixes | Selected reproducible client problems have version-scoped corrections validated on the controlled server and against original-client behavior. |
| 13 | Model and texture validation | DFF and TXD validators pass synthetic and authorized sample tests. Diagnostics identify invalid model and texture structures. |
| 14 | Archive, collision, and map validation | IMG, COL, IDE, and IPL validators and ID-conflict checks pass normal and malformed cases. |
| 15 | Asset Compatibility Center | The interface reports mod conflicts and asset diagnostics with applicable profiles. Representative vehicle, skin, map, and LOD cases pass. |
| 16 | Streaming, memory, and performance | Measurements cover memory pressure and frame times. Selected changes pass stress, regression, and low-end hardware checks. |
| 17 | Diagnostics and secure updates | Logs and diagnostic exports are user-controlled. Update authenticity, failure recovery, and rollback tests pass. |
| 18 | Full Windows and multiplayer matrix | Required 32-bit and 64-bit Windows targets have recorded results. Gameplay soak tests and original-client comparisons are complete. |
| 19 | Beta packaging and documentation | The portable package and installer pass clean install, upgrade, rollback, and uninstall tests. Bilingual docs, checksums, and SBOM are available. |
| 20 | Stable 1.0.0 candidate | Release acceptance, licensing, security, and integrity checks pass. Publication follows owner approval. |
