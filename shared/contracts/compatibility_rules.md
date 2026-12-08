# Service Contract Compatibility Rules

1. **Semantic Versioning (`major.minor.patch`):**
   - `major`: Incremented on breaking wire/schema changes.
   - `minor`: Incremented on backward/forward-compatible additive fields.
   - `patch`: Incremented on documentation or non-breaking clarifications.
2. **Forward Compatibility:**
   - Consumers validate `producer.major == required.major` and `producer.minor >= required.minor`.
   - Unknown trailing fields in additive minor versions must be ignored safely rather than crashing.
3. **Bounded Payloads:**
   - All QNX IPC contracts enforce `kMaxIpcPayloadBytes` (`65536` bytes) and fixed-width headers.
4. **Change Control:**
   - Breaking (`major`) contract changes require an ADR under `DOCS/decisions/` and contract test updates under `tests/`.
