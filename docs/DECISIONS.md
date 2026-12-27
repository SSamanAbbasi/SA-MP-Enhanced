# Engineering decisions

- The first build uses native Win32 controls and MSVC v143 14.44 with C++20, CMake, Ninja, and a static CRT. These choices keep the initial build dependency-free. The legacy runtime remains subject to clean OS tests. [MSVC platform support](https://learn.microsoft.com/en-us/cpp/overview/supported-platforms-visual-cpp?view=msvc-170)
- Use separate manifests for observed checksums and verified-original checksums. A local checksum records file identity from the observation date. Approval also needs independent provenance.
- Keep the prototype executable named `sampe.exe` during development so that it can coexist with the original launcher.
- Local test connections use the original `samp.exe` entry point with a literal `127.0.0.1:<port>` argument. Enhanced verifies that the registered GTA path matches the selected installation before launch. The owner-approved modified GTA copy is a local test baseline. Release certification still requires the original US 1.0 binary. [Original launcher argument discussion](https://forum.open.mp/showthread.php?tid=705)
- Enhanced stores its local launcher preferences under its own per-user registry key. Recent and favorite ports are separate bounded lists. The headless loopback test command leaves these preferences untouched.
- The IMG parser checks archive directory structure and extents. Format-specific payload validation belongs in separate validators. [IMG v2 format](https://gtamods.com/wiki/IMG_archive#Version_2_-_GTA_SA)
- Reviewed reference projects include [open.mp launcher](https://github.com/openmultiplayer/launcher), [SAMP-API](https://github.com/BlastHackNet/SAMP-API), and [SilentPatch](https://github.com/CookiePLMonster/SilentPatch). No upstream code from those projects is included.
