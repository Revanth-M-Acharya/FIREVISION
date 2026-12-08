# Security Policy

## Scope and Trust Boundaries

FireVision separates execution into explicit trust zones per [06-overall-system-architecture.md](DOCS/06-overall-system-architecture.md):

1. **Source & Ingress Boundary:** External sensor/building adapters normalize and validate untrusted inputs before forwarding to core services.
2. **QNX Core Execution (`qnx/`):** Native C++ Mission Orchestration Core (`moc-state`, `moc-planner`, `moc-policy`, `moc-dispatch`, `moc-audit-client`, `moc-health`) runs with least-privilege identities, bounded IPC, and no direct browser-facing endpoints.
3. **Durable Audit (`Black Box`):** Append-only event journal; administrators cannot rewrite historical audit events.
4. **Presentation & Gateway (`gateway/`, `frontend/`):** Non-safety-critical integration and UI layer; cannot bypass MOC policy or autonomously dispatch missions.
5. **Digital Incident Simulator (`simulation/`):** Strictly isolated to development, validation, and demonstration. Must never share production signing keys, dispatch routes, or operational data stores.

## Secret Handling

- Never commit `.env` files, API keys, passwords, certificates, private keys, QNX license files, or real incident/personal data.
- Store environment templates in `deploy/` using clearly marked placeholders (e.g., `REPLACE_WITH_LOCAL_VALUE`).
- Logs must be structured and must not emit secrets or unnecessary personal data.

## Supply Chain and Dependencies

- Prefer C++ standard library and QNX SDP 8.0 platform facilities for core services.
- Every external dependency requires documented purpose, license, maintainer, exact pinned version, and QNX compatibility review (for core services) before adoption.
- Commit lockfiles for `gateway/` and `frontend/`.
- CI workflows must use minimal, least-privilege `GITHUB_TOKEN` permissions (`contents: read` unless explicitly justified).

## Reporting Security Issues

If you discover a vulnerability, secret exposure, or trust-boundary violation in this repository:

- Do **not** open a public issue with exploit details or sensitive data.
- Report it directly to the repository maintainers/project owner with reproduction steps, affected component, and impact assessment.
