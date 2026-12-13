# FireVision — Performance Report (Phase 9.6.12)

## Build & Bundle Metrics (`vite build` — `2.65s`)
- `three_core`: `684.01 kB` (`175.60 kB` gzip)
- `charts_vendor`: `446.23 kB` (`121.11 kB` gzip)
- `r3f_vendor`: `286.09 kB` (`91.47 kB` gzip)
- `DashboardPage`: `275.08 kB` (`82.53 kB` gzip)
- `react_vendor`: `163.25 kB` (`53.26 kB` gzip)
- `index.js`: `142.29 kB` (`38.81 kB` gzip)
- `index.css`: `27.15 kB` (`6.31 kB` gzip)

## Runtime & Memory Characteristics
- **Per-Frame GC:** Zero `THREE.Vector3` heap allocations in `CameraRig.tsx`, `ProceduralFactoryActors.tsx`, `ProceduralMultiAgents.tsx`, and `ProceduralFirefighters.tsx` (`useFrame` uses preallocated scratch vectors).
- **Draw-Call Batching:** Road lane markings instanced (`30 → 1` draw call); occupants instanced (`THREE.InstancedMesh`).
- **Circular Dependencies:** `0` across frontend (`madge --circular src`) and `0` across gateway (`test_gateway_has_no_circular_module_dependencies`).
