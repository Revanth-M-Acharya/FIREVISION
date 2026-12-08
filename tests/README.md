# Test Suite (`tests/`)

**Phase Status:** Phase 0 contains only a minimal C++ toolchain/macro verification test (`tests/unit/phase0_foundation_test.cpp`).

## Planned Test Boundaries

- `tests/unit/`: Fast, isolated unit tests (host-only unit tests must be labeled as non-target; target QNX tests run on QNX SDP 8.0).
- `tests/integration/`: Cross-service and replay/fault-injection tests (Phase 2+).
- `tests/contract/`: Schema compatibility and ingress/IPC contract tests (Phase 1+).
- `tests/fixtures/`: Deterministic synthetic test fixtures (no real incident or personal data).
