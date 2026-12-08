# Operator Web Client (`frontend/`)

**Owner:** UI / Human Factors Workstream  
**Intended Stack:** React + TypeScript + Vite + Tailwind CSS + shadcn/ui (plus React Three Fiber, Drei, React Flow, Konva for visualization)  
**Phase Status:** Phase 0 skeleton only (strict TypeScript configuration in place; package installation and UI implementation begin in later phases per `DOCS/13-ui-ux-specification.md`).

## Architectural Boundary

- **Three operator pages:** Command Center, Black Box, and Guide.
- **Visualization & action submission only:** Never owns safety-critical logic, mission policy, or autonomous dispatch authority.
- **Visual clarity:** Simulated, stale, conflicting, and degraded data must always be visibly distinguished from verified operational state.
- **Dependency hygiene:** When UI packages are added in later phases, pin exact versions, commit `package-lock.json`, and run `tsc --noEmit`, linter, tests, and `npm run build` before commit.
