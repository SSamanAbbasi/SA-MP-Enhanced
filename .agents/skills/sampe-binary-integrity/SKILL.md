---
name: sampe-binary-integrity
description: Inventory or verify local GTA San Andreas 1.0 US and original SA-MP R5-1 binaries before launch tests or release packaging.
---

# Binary integrity

1. Use `scripts/inventory.ps1` for the supplied installation and `scripts/audit-pe.ps1` for PE architecture. Keep inventory details and local fingerprints outside the public repository.
2. Use `scripts/verify-binaries.ps1` to check files against the observed baseline. This detects changes since discovery.
3. Use `-ApprovedManifest` only with independently verified originals and recorded provenance. Check all three required files and keep the manifest private.
4. Gate game-dependent work on approved verification. Report missing files, revision or fingerprint mismatches, and modified executables separately. Rerun verification after relevant tests.
