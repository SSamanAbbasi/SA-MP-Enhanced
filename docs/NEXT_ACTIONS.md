# Next actions

## Phase 02

1. Locate a legally supplied, unmodified GTA San Andreas 1.0 US executable from original media and verify its version and provenance.
2. Review the archived R5-1 candidates and their recorded source evidence. When all three originals have established provenance, record approved hashes privately and verify the test installation with the approved manifest.
3. Rerun the Phase 03 loopback tests on the original release baseline after provenance verification.

## Phase 04

On a clean Windows 7 SP1 x86 system, verify Enhanced startup, installation selection, and a loopback connection with the approved installation. The existing Phase 03 results apply to the Windows 11 test host.

Use the [Phase 04 procedure](WINDOWS_COMPATIBILITY.md). The development host has
no available Windows 7 SP1 x86 test guest or verified installation medium.

## Phase 05

The installation path, recent launches, favorites, and nickname are implemented
and tested automatically. In the next interactive test session, verify that a
changed nickname appears in a new loopback join and that settings survive
closing and reopening the launcher.
