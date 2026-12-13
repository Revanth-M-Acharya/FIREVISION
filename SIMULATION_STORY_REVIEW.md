# FireVision — Simulation Story & Quality Audit (`SIMULATION_STORY_REVIEW.md`)

**Audit Scope:** Subphase 9.5.5 (Simulation Experience Review) & Subphase 9.5.6 (Simulation Quality Audit)
**Codebase Ground Truth:** [MockSnapshotProvider.ts](frontend/src/services/MockSnapshotProvider.ts), [useSnapshotStream.ts](frontend/src/hooks/useSnapshotStream.ts), [CameraRig.tsx](frontend/src/three/camera/CameraRig.tsx), [ProductionCells.tsx](frontend/src/three/building/ProductionCells.tsx), [StaticPropModels.tsx](frontend/src/three/renderers/StaticPropModels.tsx)

---

## Part 1: Step-by-Step Story When Operator Presses `PLAY`

The scenario archive (`generateScenarioArchive(40)`) spans **40 ticks** (`tick = 0` to `tick = 39`, `1000 ms` per tick at `1.0x`, wrapping back to `0` after tick `39`). Normalized progression is `phase = Math.min(1, tick / 35)`.

### Time 0s (`tick = 0`, `phase = 0.00`)
- **What is happening:** Ignition active in **Thermal Lab 201** (`Floor 2`, `fire #1`: intensity `0.65`, `880 kW`, radius `4.2 m`) and **Room 202** (`fire #2`: intensity `0.30`, `340 kW`, radius `3.0 m`). Smoke plumes exist on Floor 2 (`201`, `202`) and Floor 3 (`301`). Thermal Lab 201 floor temperature starts at `240 °C`; CO starts at `320 ppm`.
- **Sensors:** `SMK-201` and `THM-201` are active (`Healthy`).
- **AI Decisions:** `recommendations[0..2]` present three `Pending` advisory-only actions: Evacuate Level 1 Assembly & Thermal Wing (`0.94`), Close Zone-1 fire dampers (`0.91`), Recall Fire Lift 1 (`0.95`).
- **Responders:** `E1-RESCUE` & `E1-LEAD` are in `InteriorAttack` (`285` / `280` bar SCBA); backup/RIT units stand by (`290` / `295` bar).
- **Robots & Vehicles:** Industrial robot arms and AGVs in `ProductionCells.tsx` animate continuously via R3F `useFrame`; exterior fire apparatus & EMS vehicles (`StaticPropModels.tsx`) sit grounded in staging lanes.
- **Camera:** Remains in `Isometric` overview unless the operator selects `IncidentFocus`, `MissionFocus`, `AutoFollow`, or `GuidedTour`.
- **UI & Analytics & Sync:** Top header shows `Feed: Nominal (42ms)`, `CRC` digest, `BSM v3`, `Graph v2`, `Mission v1`. Analytics charts already show the full 40-tick archive curve.

### Time 5s (`tick = 5`, `phase = 0.143`)
- **What is happening:** Thermal Lab 201 fire grows to ~`1040 kW`; heat rises toward ~`299 °C`; CO climbs to ~`417 ppm`. Occupant survivability in primary hazard rooms begins declining linearly (`0.72 - 0.35 * phase`).
- **Sensors:** All sensors remain `Healthy`; numeric temperature/smoke/CO readings increment smoothly each tick.
- **Mission & Timeline:** Milestone events at `tick = 4` (Thermal Lab 201 untenable) and `tick = 6` (Mission #1 assigned) sit in the timeline.
- **Digital Twin Sync:** `snapshotVersion = 6`, `checksumFnv1a` recomputed deterministically per tick.

### Time 10s – 15s (`tick = 10` to `tick = 15`, `phase = 0.286 → 0.429`)
- **What is happening:** Fire #1 reaches ~`1360 kW`, Room 201 temperature approaches `416 °C`, CO reaches ~`611 ppm`, and `bsmVersion` increments (`3 + Math.floor(tick / 10)` -> `v4`).
- **Occupants:** At `tick > 15` (`tick = 16`), occupant #6 transitions bucket from `AlreadySafe` to `AlreadyRescued` (`survivability: 1.0`).
- **Responders:** Interior crew SCBA pressures steadily drop (~`255` bar) as `InteriorAttack` progresses; `missionVersion` increments at `tick = 8` (`v2`) and `tick = 16` (`v3`).

### Time 20s – 25s (`tick = 20` to `tick = 25`, `phase = 0.571 → 0.714`)
- **What is happening:** Fire #1 intensifies past `1680 kW` (`~533 °C`, CO `~806 ppm`). Smoke plume opacity on Floor 2 and Floor 3 thickens (`0.78+`).
- **Sensors:** At `tick > 25` (`tick = 26`), sensor `1003` transitions from `Healthy` (`0.92` confidence) to `Degraded` (`0.72` confidence), surfacing in Dashboard **Faults** counter and Sensor markers.
- **UI / Timeline:** Replay timeline event #5 severity escalates from `Info` to `Warning` for `tick > 25`.

### Time 30s – 35s (`tick = 30` to `tick = 35`, `phase = 0.857 → 1.000`)
- **What is happening:**
  - `tick > 28` (`tick = 29`): `E1-RESCUE` transitions from `InteriorAttack` to `Exiting` as SCBA approaches `215` bar.
  - `tick > 30` (`tick = 31`): A secondary sensor transitions to `Conflicting` (`0.65` confidence) and `feedStatus` shifts from `Nominal` to `Degraded` in the top CommandShell status bar.
  - `tick > 32` (`tick = 33`): Primary mission status transitions from `Executing` to `Completed`, while secondary follow-up mission transitions from `Queued` to `Executing` (`progressRatio: 0.5`).
  - `tick = 35`: `phase` reaches `1.0` (`2000 kW` peak fire, `650 °C` peak temperature, `1000 ppm` peak CO).

### Time 35s – 39s (`tick = 35` to `tick = 39`, End of Archive Loop)
- **What is happening:** Hazard values plateau (`phase = 1`), `bsmVersion` reaches `v6`, `missionVersion` reaches `v5`. At tick `40` modulo wrap, playback loops cleanly back to `tick = 0`.

---

## Part 2: Weak Narrative & Dead-Moment Audit (Subphase 9.5.5 Findings)

1. **Pre-seeded Future Timeline Events:** `timeline[0..3]` (`tick = 0, 4, 6, 12`) are all present in the array even when `tick = 0`, so at Time 0 the operator already sees a Time 12s responder entry event before it happens in playback.
2. **Static AI Recommendations:** `recommendations[0..2]` do not dynamically add, resolve, or re-prioritize as sensors degrade at `tick = 26` or missions complete at `tick = 33`.
3. **Static Staging Vehicles & Uncoupled Factory Robots:** Emergency vehicles (`StaticPropModels.tsx`) sit parked at staging positions rather than arriving during ticks `0..10`; production line robots/AGVs (`ProductionCells.tsx`) loop animations continuously rather than entering emergency E-stop when Zone-1 escalates.
4. **Linear Hazard Curve & 5-Second End Plateau:** Hazard values scale linearly (`phase = tick / 35`) and flatten for the final 4 seconds (`tick = 35..39`) before hard-looping back to `tick = 0`.
5. **No Automatic Story Camera Mode:** Unless the operator picks `GuidedTour` or `IncidentFocus`, the default `Isometric` camera never draws attention to Floor 2 Thermal Lab 201 or `E1-RESCUE` exiting at tick `29`.

---

## Part 3: Subsystem Quality Audit (Subphase 9.5.6 Scores)

| Subsystem | Score (/10) | Rationale |
| --- | :---: | --- |
| **Building & Industrial Environment** | **9.0 / 10** | 4-floor AMC-01 industrial campus, rooms, stairs, elevators, exits, Box3-grounded CC0 GLB props, roads, and perimeter staging. |
| **Shaders & Hazard Visuals** | **8.5 / 10** | Custom GLSL fire/smoke/gas/heatmap shaders with reduced-motion toggle and `shadow-normalBias` anti-acne protection. |
| **Digital Twin Hover & Inspection** | **9.0 / 10** | Full hover metadata across rooms, floors, stairs, exits, sensors, responders, victims, production cells, robots, AGVs, and static props. |
| **Firefighter & Occupant State Sync** | **7.5 / 10** | Real SCBA depletion, state transitions (`InteriorAttack` → `Exiting`), and victim rescue bucket change, though waypoint interpolation is coarse. |
| **Sensors & Uncertainty Propagation** | **8.0 / 10** | Realistic `Healthy` → `Degraded` (`tick > 25`) → `Conflicting` (`tick > 30`) confidence drop surfaced in HUD and 3D viewport. |
| **Vehicles & Robotics Coupling** | **6.0 / 10** | Clean grounded visuals and AGV loops, but vehicles don't drive in and AGVs don't enter emergency stop on alarm. |
| **AI Advisory & Timeline Narrative** | **6.5 / 10** | Strict `advisoryOnly = true` safety enforcement and FNV-1a auditability, weakened by pre-seeded future timeline items and static recommendations. |
| **Command Center UX & Synchronization** | **9.0 / 10** | Zero-polling WebSocket stream, atomic sync versioning, read-only Replay lockout, floating 2D floor map, and multi-viewport responsiveness. |
