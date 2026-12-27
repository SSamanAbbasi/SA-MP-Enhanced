# SA-MP-Enhanced

SA-MP Enhanced is an unofficial Windows project for GTA San Andreas 1.0 US and original SA-MP 0.3.7-R5-1. Its planned scope covers a native x86 launcher, server browsing, game compatibility fixes, and asset diagnostics.

The development build checks installation files, connects to local test servers, and validates IMG v2 archive directories. See [project status](docs/PROJECT_STATUS.md) for what has been verified.

## Build and run

Use Visual Studio 2022 Build Tools with MSVC 14.44 x86, Windows SDK 10.0.19041.0, CMake 3.25+, and Ninja.

```powershell
./scripts/build.ps1 -Configuration Release -Test
./scripts/audit-pe.ps1 -Path build/Release/sampe.exe -RequireX86
./build/Release/sampe.exe
./build/Release/sampe-img-check.exe 'path/to/archive.img'
```

In the launcher, select the GTA folder to see which GTA and SA-MP binaries are present and whether their headers match the expected architecture.

Run `cmake --install build/Release --prefix build/Release/package` to install a single
`sampe.exe` with its [offline runtime](docs/RUNTIME.md) embedded. The four runtime
options apply to **Start offline** only. The optional [private package](docs/RUNTIME.md#private-client-package)
adds a server preset and uses a separate copy of the original multiplayer client.

## Local test connection

Select the installation already configured in the original SA-MP launcher. Enter
the server port and choose **Connect locally**. Enhanced opens the original
`samp.exe` with the address `127.0.0.1:<port>` and the game displays connection
status.

The **Player name** field loads your existing SA-MP nickname. **Save name**
updates it for both launchers. **Connect locally** also saves the displayed name
before opening the original launcher. Use 3 to 20 ASCII letters, digits, or
`[]()$@._=`.

Enhanced remembers the selected installation and up to eight recently launched
local ports for your Windows account. Choose a port from **Recent ports** or
**Favorite ports** to reuse it. **Save favorite** adds the current port and
**Remove favorite** removes it.
