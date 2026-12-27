# SA-MP Enhanced

- Build a native x86 Windows launcher around authentic GTA San Andreas 1.0 US and SA-MP 0.3.7-R5-1. Keep original binaries unmodified and outside the public repository.
- Target Windows 7 SP1 through current Windows 11. Record actual OS test results separately from compiler and PE evidence.
- Keep project files, builds, caches, and private reports on drive D when available.
- Run `./scripts/build.ps1 -Test` and rerun it with `-Configuration Release` before proposing a change. Use `scripts/audit-pe.ps1 -RequireX86` on shipping executables.
- Use C++20 with explicit ownership, bounded inputs, and actionable errors. Add a regression test when changing parser or launch behavior.
- Establish version and source provenance before any game-dependent test. Consult the local `sampe-binary-integrity` skill for binary checks. Keep observed fingerprints separate from approved originals.
- Use development branches, preserve upstream history, and require owner approval to publish a stable release.
- Record completed checks, blocked checks, and follow-up work in [project status](docs/PROJECT_STATUS.md), [next actions](docs/NEXT_ACTIONS.md), and [decisions](docs/DECISIONS.md).
