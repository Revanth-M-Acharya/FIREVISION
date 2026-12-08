# Operator Web Client (`web/`)

**Owner:** UI / Human Factors Workstream  
**Intended Stack:** React + Vite + TypeScript (`strict: true`)  
**Phase Status:** Phase 0 boundary only; UI implementation begins in Stage 4 (`DOCS/13-ui-ux-specification.md`).

## Architectural Boundary

- **Three operator pages:** Command Center, Black Box, and Guide.
- **Presentation only:** The web client displays incident state, uncertainty, recommendations, explanations, and audit timelines, and submits authorized operator actions to the gateway. It never holds mission policy or autonomous dispatch authority.
- **Visual clarity:** Simulated, stale, conflicting, and degraded data must always be visibly distinguished from verified operational state.
- **Dependency hygiene:** When scaffolded in a later phase, enable TypeScript `strict` mode, pin package versions, commit `package-lock.json`, and review every dependency for accessibility, license, and bundle size.
