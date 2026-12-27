# Project status

The project is at M0 with an independently usable installation inspector and the first M5 asset validator. The base is GitHub `main` at `f9459021d77d0177fd4a3950246cd86c1406c256`. Initial engineering is on `feature/native-x86-foundation`.

| Area | Evidence |
|---|---|
| Toolchain | Reused VS 2022 Build Tools with MSVC 19.44, SDK 10.0.19041.0, CMake 4.4.3, and Ninja 1.13.2. |
| Local builds | Debug, Release, and RelWithDebInfo compiled as native x86. Both CTest cases passed in each configuration. |
| Release PE | Launcher is native I386 PE32 with Windows subsystem version 6.01, ASLR, and DEP. Its direct dependencies are KERNEL32, USER32, GDI32, and OLE32. PE metadata and direct dependencies alone cannot establish Windows 7 compatibility. |
| Installation | Original binaries required for launch certification are unavailable. The observed GTA executable has a HOODLUM modification marker, and SA-MP binaries are missing. Five observed hashes matched after development. |
| Assets | Synthetic IMG v2 directory tests and read-only validation of eight supplied IMG archives passed, covering 21,058 entries. Model, texture, collision payloads and in-game loading are untested. |
| Windows | Local build, automated tests, and a hidden launcher startup smoke test passed on Windows 11 build 22631. Interactive UI and the mandatory Windows runtime matrix remain open. |
| Multiplayer | Game startup, direct connection, server browsing, and runtime fixes remain unverified. |
| Delivery | The native x86 CI workflow is defined. Installer, rollback, performance baseline, and release artifacts remain open. |

See [next actions](NEXT_ACTIONS.md) for what can resume alongside original-binary acquisition.
