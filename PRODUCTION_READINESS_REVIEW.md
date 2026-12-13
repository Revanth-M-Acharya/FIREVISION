# FireVision — Production Readiness Review (Subphase 9.5.9)

**Audit Scope:** Subphase 9.5.9 (Repository-wide Production Readiness Scan & Verification)

---

## 1. Automated Codebase Hygiene Scan

| Category | Scope | Result | Notes |
| --- | --- | --- | --- |
| **TODO / FIXME / HACK / XXX** | `frontend/src/`, `gateway/app/` | **0 matches** | No unresolved inline markers or temporary hacks |
| **Debug Logs (`console.log`, `console.debug`, `print(`)** | `frontend/src/`, `gateway/app/` | **0 matches** | Structured JSON logging via `gateway/app/core/logging.py` only |
| **Circular Dependencies** | `frontend/src/` (`madge --circular`) & `gateway/app/` (AST test) | **0 cycles** | Strict unidirectional imports enforced |
| **3D GLB Asset Usage** | `frontend/public/models/` (`28` files) vs `staticModelManifest.ts` (`30` specs) | **100% mapped** | Zero orphaned `.glb` assets |
| **Secret / Credential Scan** | Entire repository (`./tools/verify-phase0.sh`) | **Passed** | Only sanitized `*.example` templates exist under `deploy/` |

---

## 2. Documented Engineering Notes (Intentional / Deferred)

1. **Domain Geometry Constants (`MockSnapshotProvider.ts`, `FacilityEnvironment.tsx`, `StaticPropModels.tsx`):**
   - AMC-01 campus dimensions (`140m x 84m` footprint, floor elevations `0m`, `6.8m`, `13.2m`, `18.8m`, and road/apron/bay Y-offsets `-0.18`, `-0.14`, `-0.155`) are domain-calibrated architectural constants rather than arbitrary magic numbers.
2. **Production JS Dependency Advisories (`npm audit --omit=dev`):**
   - 6 transitive advisories (2 moderate, 4 high) affecting `@remix-run/router <=1.23.2`, `uuid <11.1.1`, and `zod <4.6.6`. All require breaking major upstream upgrades and are intentionally deferred until Phase 10 dependency modernization.
3. **Gateway Starlette Deprecation Warnings:**
   - `pytest` reports 2 upstream `starlette` `DeprecationWarning` messages (`anyio.abc.BlockingPortal`, `HTTP_422_UNPROCESSABLE_ENTITY`) originating inside third-party `.venv` packages rather than FireVision source code.

---

## 3. Repository Verification Summary

- **Gateway (`gateway/`):** `ruff format --check` (69 files), `ruff check` (69 files), `mypy app tests` (0 issues), `pytest -q` (**38 passed**).
- **Frontend (`frontend/`):** `prettier`, `tsc --noEmit`, `eslint --max-warnings=0`, `vitest` (6 files / 17 passed), `vite build` (passed).
- **Repo Gates (`./tools/verify-phase0.sh`):** Steps `[1/5]`–`[4/5]` **PASSED**; Step `[5/5]` QNX build is an open gate on macOS host (`QNX_HOST`/`QNX_TARGET`/`qcc` absent).
