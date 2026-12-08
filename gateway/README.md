# API & Presentation Gateway (`gateway/`)

**Owner:** Data/Integration & UI Workstreams  
**Intended Stack:** Python + FastAPI (non-safety-critical)  
**Phase Status:** Phase 0 boundary only; scaffolding and contract integration begin in Phase 1+.

## Architectural Boundary

Per `DOCS/06-overall-system-architecture.md`:

- The gateway is a **non-safety-critical** read-model, subscription, and identity-propagation boundary between the operator UI (`web/`) and backend services.
- **No command authority:** The gateway must never own the MOC's authoritative mission state, bypass `moc-policy`, or make safety decisions.
- **Dependency hygiene:** When initialized in a later phase, all Python dependencies must be pinned with a committed lockfile (e.g., `uv.lock` or pinned `requirements.lock`) and reviewed for license and supply-chain impact.
