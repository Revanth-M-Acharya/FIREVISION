# Contributing to FireVision

All contributions to FireVision must preserve the frozen principles in [01-project-constitution.md](DOCS/01-project-constitution.md), [06-overall-system-architecture.md](DOCS/06-overall-system-architecture.md), and [08-qnx-service-architecture.md](DOCS/08-qnx-service-architecture.md).

## Branch and Review Strategy

- **`main`** is the protected, always-green integration branch. Do not develop directly on `main`.
- Use short-lived branches named `phase-<N>/<topic>` (for example, `phase-0/foundation`, `phase-1/contracts`).
- Merge via reviewed pull request. All required checks must pass before merge.
- Create annotated milestone tags only after all stage exit criteria and verification gates pass.
- Never force-push shared branches, rewrite published history, or bypass required checks.

## Architecture Change Control

Do not silently reinterpret frozen requirements or move safety-critical logic off native QNX C++. Any proposed change to system authority boundaries, QNX hosting, simulator isolation, mission approval, safety behavior, or data contracts requires:

1. An Architecture Decision Record (ADR) under `DOCS/decisions/` using [0000-adr-template.md](DOCS/decisions/0000-adr-template.md).
2. Explicit impact analysis across affected documents in `DOCS/`.
3. Project-owner approval before implementation.

## Coding and Formatting Standards

- **C++ / QNX:** Follow `.clang-format` and `.clang-tidy`. Use RAII, explicit error handling, bounded resources, and warnings-as-errors for owned code. Keep QNX-specific interfaces explicit and reviewable.
- **CMake:** Target-based modern CMake (`add_library`, `add_executable`, `target_*`). Never silently fall back to a host compiler for a QNX target.
- **Frontend (`frontend/`):** React, Vite, TypeScript with `strict` mode enabled. Presentation only; no mission policy or command authority.
- **Gateway (`gateway/`):** FastAPI with pinned dependencies and committed lockfiles. Integration/read-model boundary only.
- **Secrets & Data:** Never commit `.env`, private keys, tokens, credentials, local IDE metadata, build outputs, or real incident data.

## Mandatory Commit and Push Gate

Before committing or pushing any change:

1. Run `./tools/verify-phase0.sh` (and any phase-specific build, test, lint, format, and contract checks).
2. Review `git status` and `git diff` to ensure no secrets, generated artifacts, or unrelated edits are staged.
3. If any required check fails, fix the issue and rerun the full gate before committing.
4. If a target check (such as QNX SDP 8.0 compilation) cannot run in your local environment, record it explicitly as an open gate—never report it as passed.

Use conventional commit messages (e.g., `chore:`, `docs:`, `build:`, `feat:`, `fix:`, `test:`).
