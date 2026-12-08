# Phase 2.1.7 — Validation Completion Report

## Objective
Provide coherent validation of the complete static building model and actionable, deterministic diagnostics.

## Scope
`StaticBuildingModel`, `StaticValidationIssue`, `StaticValidationReport`, `DiagnosticSeverity`, and `StaticBuildingValidator` under `qnx/building-state/`.

## Out of scope
Sensor plausibility, live state reconciliation, hazard inference, safety certification, and automatic repair of invalid input.

## Implementation tasks
- Composed all Phase 2.1.1–2.1.6 validators and cross-entity invariants in `qnx/building-state/include/firevision/building_state/static_building_validator.hpp` and `src/static_building_validator.cpp`.
- Integrated `shared/validation`, `shared/errors`, and `shared/diagnostics`.

## Expected deliverables
- Whole-building static validator, diagnostic report, focused unit tests, and specification/completion docs.

## Development checklist
- Never coerces or repairs invalid input; collects all safely discoverable issues in one bounded pass.
- Deterministic diagnostic ordering (`severity desc`, `code`, `rule`).

## Testing checklist
- Valid multi-floor static building passes with 0 errors and 0 warnings.
- Minimal 1-floor building without exits produces 0 errors and 1 `BSM-W-001` warning.
- Simultaneous errors (floor count mismatch, inverted floor elevation, cross-floor room/zone link, out-of-bounds polygon) all reported deterministically and `ValidationException` thrown via `throw_if_invalid()`.
- Empty default model rejected cleanly.

## Verification checklist
- `./tools/verify-phase0.sh`: Passed on macOS host (`AppleClang 21.0.0`, `cmake`), including `13/13` CTest suites and dependency isolation.
- QNX SDP 8.0 target build (`qnx-sdp8-aarch64`): **OPEN GATE (NOT RUN)** — QNX SDP 8.0 toolchain unavailable on this macOS host.

## Documentation updates required
- Added `DOCS/architecture/phase-2.1.7-validation.md` and `DOCS/verification/phase-2.1.7-completion.md`.

## Success criteria
Invalid static models are rejected/reported consistently with deterministic diagnostics, valid models pass, and all host-side gates pass.

## Git commit policy
Committed on `phase-2.1.7/validation` only after all local build, test, dependency, link, and hygiene gates passed. Not pushed to remote.
