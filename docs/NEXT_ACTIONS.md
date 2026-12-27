# Next actions

## Core patch work

In the next live test, verify **Connect** in the [private package](RUNTIME.md#private-client-package) with the stock client, confirm the nickname in game, then check restoration of the SA-MP path and nickname on normal exit. Verify the separate **Start offline** path and cleanup after game exit. A mock client can verify arguments and working directory only.

Verify the [runtime](RUNTIME.md) in a deferred offline gameplay session. Compare flags individually against the untouched baseline. Check timer drift across pause and new game, frame intervals with the stock cap, DirectInput focus recovery, and repeated Alt+Tab with actual lost devices. Do not infer multiplayer readiness from the synthetic host.

Reproduce the system-key shutdown case independently of cleanup failures. Measure private profile latency and peak memory on x86. Extend the read-only asset tests to binary IPL and unsupported text sections. Keep gameplay validation deferred until the local test window.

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

## Phase 06

The reusable query engine and synthetic loopback tests are complete. During live
testing, compare the information returned by an authorized SA-MP or open.mp server
against its actual name, mode, language and player counts.

## Phase 07

Integrate `sampe_server_query` into the server browser using background workers.
Limit concurrent refreshes and cancel pending requests when refreshing again or
closing the browser.
