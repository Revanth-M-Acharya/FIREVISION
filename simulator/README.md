# Digital Incident Simulator (`simulator/`)

**Owner:** Validation Workstream  
**Phase Status:** Phase 0 boundary only; scenario fixtures and synthetic emitter begin in Phase 1+ (`DOCS/14-scenario-design.md`).

## Strict Isolation Boundary

Per `DOCS/01-project-constitution.md` and `DOCS/06-overall-system-architecture.md`:

- **Validation & demo only:** DIS is an external synthetic event source for development, testing, validation, and clearly labeled demonstrations.
- **Not a production dependency:** Core QNX services (`qnx/services/`) must never depend on `simulator/`.
- **Credential & route isolation:** DIS must never share production signing keys, dispatch routes, or persistent operational data stores. Every simulated event must carry persistent simulation provenance.
