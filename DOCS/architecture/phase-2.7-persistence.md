# Phase 2.7 — BSM Persistence Specification

**Module:** `qnx/building-state/` (`firevision::building_state::BsmCheckpoint`, `BsmCheckpointSerializer`, `BsmCheckpointFileStore`)  
**Traceability:** [08-qnx-service-architecture.md](../08-qnx-service-architecture.md) (Checkpoints verified against sequence/hash; recovery boundary), [09-building-state-model.md](../09-building-state-model.md)

## 1. Checkpoint Schema & Integrity

- Wire header: magic `0x4656434B` (`"FVCK"`) + `ContractVersion{1, 0, 0}`, followed by `bsm_version`, `map_revision`, `captured_at`, `degraded` state, `integrity_hash`, length-prefixed static/dynamic/environment sections, registered sensors, and a trailing 64-bit FNV-1a checksum covering the full payload.
- **Boundary with Emergency Black Box:** BSM checkpoints are recovery accelerators for `BuildingStateService` only. They never replace, modify, or weaken the append-only Emergency Black Box event journal.

## 2. Atomic File Store & Target Limits

- `BsmCheckpointFileStore::save()` writes to `<path>.tmp`, flushes, and atomically replaces `<path>` via `std::rename`, enforcing `max_bytes` (`kMaxCheckpointBytes = 32 MiB`).
- **Target Verification Note:** Host POSIX `std::ofstream::flush()` + `std::rename()` does not establish QNX target filesystem `fsync`/power-fail durability; target filesystem durability remains an open verification gate on QNX SDP 8.0.
