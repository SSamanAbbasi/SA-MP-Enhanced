# Windows compatibility testing

## Phase 04 Windows 7 SP1 x86

Status is **blocked pending a licensed Windows 7 SP1 x86 guest or physical test
system**. Native PE32 metadata, Windows 11 tests, and hosted CI do not establish
Windows 7 startup or connection compatibility.
[GitHub tracking issue](https://github.com/SSamanAbbasi/SA-MP-Enhanced/issues/2)

Use a 32-bit Windows 7 SP1 guest with original installation media and a valid
license. With Hyper-V, select a Generation 1 guest. [Microsoft Hyper-V guest
generation guidance](https://learn.microsoft.com/en-us/windows-server/virtualization/hyper-v/plan/should-i-create-a-generation-1-or-2-virtual-machine-in-hyper-v)

Run the Release build inside the guest, along with a verified test installation
and an open.mp test server that runs on that guest. Bind the server to
`127.0.0.1`, disable public announcements, and use a dedicated SA-MP nickname.
Configure the GTA executable path in the original SA-MP launcher. Start with a
fresh server log. Keep game binaries, logs, and the private manifest out of Git.

From Windows PowerShell in the guest, run the smoke test copied from the repository:

```powershell
.\test-win7-x86.ps1 -Launcher .\sampe.exe -GameDirectory 'D:\GTA' `
    -ServerLog 'D:\server\log.txt' -Nickname SampeLocal -Port 17777
```

The script requires native Windows 7 SP1 x86, checks that the launcher window
appears, and checks for a new loopback join from the designated nickname in the
server log while the selected GTA process is running. Save the two result lines
and the matching server log entry. Also record the guest edition, build, applied
updates, GPU driver, and executable provenance.
