# Phase 4.9 Architecture — Time Replay & Blackbox (`BlackboxRecorder`, `ReplayPlayer`, `ReplayController`)

## 1. Scope & Frozen Blueprint Alignment

Phase 4.9 implements the tamper-evident `"FVBB"` append-only flight recorder (`BlackboxRecorder`), `O(log K)` keyframe-indexed decoder (`ReplayPlayer`), and read-only playback controller (`ReplayController`) integrating `time::ReplayClock` and `DashboardModel`, as specified in [phase-4-architecture-freeze.md](../development/phase-4-architecture-freeze.md).

- **Layer Placement:** `shared/digital_twin/blackbox/` (`firevision::digital_twin`), depending downward strictly on `DigitalTwinBinaryCodec`, `DashboardModel`, `time::ReplayClock`, `serialization`, and `core`.

## 2. Format & Safety Architecture

- **Binary Format `"FVBB"` (`0x46564242U`, v1.0.0):**
  - Every `BlackboxRecord` chains `prev_chain_hash -> record_hash` using FNV-1a 64-bit over sequence, nanosecond timestamp, `bsm_version`, kind, keyframe flag, summary string, and `"FVDT"` `snapshot_payload`, terminated by a trailing 64-bit journal checksum.
  - Tampered streams fail `BlackboxRecorder::import_journal` and `BlackboxJournal::verify_chain_integrity()`.
- **Bounded Memory & Keyframe Indexing:**
  - `BlackboxRecorder` bounds un-flushed memory to `max_memory_frames` (default `4096`) and inserts periodic `Keyframe` entries every `keyframe_interval` frames (default `60`).
  - `ReplayPlayer` indexes all keyframe positions upon load so `frame_at(timestamp_ns)` seeks via `std::upper_bound` in `O(log K)` before fast-forwarding deterministically to the target timestamp.
- **Strict Read-Only Isolation:**
  - Both `ReplayPlayer::is_read_only()` and `ReplayController::is_read_only()` are `constexpr true`.
  - `ReplayController` drives `DashboardModel` into `DashboardPage::BlackBox` + `set_replay_mode(true)`, ensuring `DashboardModel::request_operator_command` rejects every dispatch intent while replay is active.
- **Playback Controls:** Supports `play(rate)`, `pause()`, `seek(timestamp_ns)`, `set_rate(rate)` across `-8.0x..+8.0x` (Reverse, SlowMotion, Playing, FastForward), `step_forward()`, `step_backward()`, `jump_to_bookmark(id)`, and `tick(wall_dt_seconds)`.
