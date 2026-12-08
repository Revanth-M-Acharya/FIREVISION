## Summary

<!-- Describe what this PR changes and which phase/requirement IDs it addresses. -->

## Architecture & Boundary Check

- [ ] Preserves human command authority and MOC lifecycle ownership (`DOCS/01-project-constitution.md`).
- [ ] Keeps safety-critical core services in native C++ targeting QNX SDP 8.0 (`DOCS/08-qnx-service-architecture.md`).
- [ ] Keeps `simulator/` strictly isolated from production paths and credentials.
- [ ] Does not introduce unapproved dependencies, secrets, or generated build artifacts.

## Verification Evidence

- Local verification command(s) run:
  - `./tools/verify-phase0.sh`
- Host-only CMake build/test result (does NOT prove QNX target compatibility):
- QNX SDP 8.0 target build/test status (or explicit note if target toolchain unavailable):
