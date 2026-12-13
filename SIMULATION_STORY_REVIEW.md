# FireVision — Simulation Experience & Story Review

**Audit Scope:** Subphase 9.5.5 (Simulation Experience Review — Audit Only, Zero Simulation Changes)
**Primary Sources Audited:**
- `frontend/src/hooks/useSnapshotStream.ts`
- `frontend/src/services/MockSnapshotProvider.ts`
- `frontend/src/widgets/ReplayTimelineBar.tsx`
- `frontend/src/three/building/ProductionCells.tsx`
- `frontend/src/three/renderers/StaticPropModels.tsx`
- `frontend/src/three/camera/CameraRig.tsx`

---

## 1. Playback Engine Mechanics (When You Press PLAY)

Pressing **Play** in `ReplayTimelineBar` toggles `useUiStore.playing = true`.

- **Offline / Mock Mode (default):** `useSnapshotStream` starts a `setInterval` firing every `1000 ms` at `1x` playback rate (`500 ms` at `2x`, `2000 ms` at `0.5x`). Each interval advances `currentTick = (currentTick + 1) % 40` across **40 precomputed frames** (`Tick 0` through `Tick 39`, `39 seconds` total at `1x`).
- **Gateway WebSocket Mode:** When `gatewayUrl` is configured and `replayMode` is false, `WebSocketSnapshotClient` streams snapshots from FastAPI `WS /api/v1/ws/stream` and maps `snap.tick % 40`.
- **Progress Curve:** Most continuous simulation values use `phase = Math.min(1, tick / 35)`, meaning **ticks 0–35** drive linear ramp-up and **ticks 36–39** plateau at `phase = 1.0` before wrapping abruptly back to `Tick 0`.

---

## 2. Step-by-Step Story Progression (Time 0s → Time 39s at 1x)

### Time 0s (`Tick 0`, `phase = 0.00`) — Initial Ignition & Discovery
- **What is happening:** Two active fires exist at startup on Level 1 (`Floor 2`): Fire #1 in **Thermal Lab 201** (`880 kW`, radius `4.2 m`, `240°C` heat cell) and Fire #2 in **Server Facility 202** (`340 kW`, radius `3.0 m`, `95°C` heat cell). Smoke plumes exist in Rooms 201, 202, and 301 (Level 2). CO gas clouds sit in Rooms 201 (`320 ppm`) and 302 (`80 ppm`).
- **Sensors changed:** All 12 sensors initialize (`SMK-201 = 0.68 obs/m`, `THM-201 = 310°C`, `GAS-201 = 320 ppm CO`, `RAD-203 = 3 targets`, `SMK-301 = 0.24 obs/m`, `GAS-305 = 90 ppm VOC`). All 12 report `Healthy`.
- **AI decisions:** 3 static `advisoryOnly: true` recommendations are present (`Evacuate Level 1`, `Close fire dampers for Zone-1`, `Recall Fire Lift 1`). All 3 start `Pending`.
- **Responders:**
  - `E1-LEAD` (`InteriorAttack`, Floor 2, `[38, 6.9, 38]`, SCBA `285 bar`, `118 bpm`)
  - `E1-RESCUE` (`SearchAndRescue`, Floor 2, `[42, 6.9, 34]`, SCBA `280 bar`, `124 bpm`)
  - `L2-VENT` (`EnRoute`, Floor 3, `[64, 13.3, 38]`, SCBA `290 bar`, `102 bpm`)
  - `RIT-ALPHA` (`RITStandby`, Floor 1, `[56, 0.1, 24]`, SCBA `295 bar`, `84 bpm`)
- **Robots & AGVs:** Articulated robot arms in `ProductionCells.tsx` oscillate continuously via `clock.elapsedTime` (`Math.sin(t * 0.9 + idx * 1.4) * 0.48`). Static AGVs sit in Floor 1/2 bays. Neither reacts to `tick` or fire alarms.
- **Vehicles:** Exterior Fire Engine 1, EMS Ambulance 4, and 4 parking-lot vehicles sit stationary in their south staging bays and west parking stalls.
- **Camera movement:** Default `Isometric` camera frames the entire `140m x 84m` campus; no automatic camera movement occurs on playback ticks unless the user picks `DroneView`, `GuidedTour`, `InteriorWalkthrough`, or `AutoFollow`.
- **UI changes:** Top bar shows `Feed: Nominal (42ms)`, `CRC` digest, and `Tick 0/39`. Bottom cards show `2` Fires, `1/4` Floors affected, `0` Faults, `6` Victims.
- **Analytics updates:** Peak Temp starts at `240°C`; Mean Survivability starts at ~`84%`.
- **Mission updates:** 6 missions initialized (`#1` Rescue `20%`, `#2` Suppression `15%`, `#3` Evacuation `45%`, `#4` Search `30%`, `#5` RIT Standby `100%`, `#6` Medical `Queued 0%`).
- **Digital Twin sync:** `bsmVersion: 3`, `graphVersion: 2`, `missionVersion: 1`, `snapshotVersion: 1`, verified by `checksumFnv1a`.

### Time 5s (`Tick 5`, `phase = 0.143`) — Early Thermal Escalation
- **What is happening:** Fire #1 grows to `1,040 kW` (`4.51 m` radius, `299°C`); Fire #2 grows to `429 kW` (`122°C`). Smoke and CO gas density rise linearly.
- **Sensors changed:** `SMK-201` rises to `0.72 obs/m`, `THM-201` to `361°C`, `GAS-201` to `417 ppm CO`, `SMK-301` to `0.29 obs/m`, `GAS-305` to `116 ppm VOC`.
- **AI decisions:** Identical 3 pending recommendations (no dynamic recalculation or confidence changes across ticks).
- **Responders:** `E1-LEAD` moves ~`1.6m` west / `2.1m` north toward Room 201 (`SCBA 275 bar`, `123 bpm`); `E1-RESCUE` moves ~`1.5m` west; `L2-VENT` moves ~`2.1m` west on Floor 3.
- **Robots & Vehicles:** Unchanged (continuous idle oscillation / stationary parking).
- **Camera / UI / Analytics / Missions:** `Mission #1` rises to `31%`, `Mission #2` to `26%`. Occupant-03 moves slightly east along the south corridor (`x = 27.0`). Occupant-01 survivability drops from `72%` to `67%`.
- **Digital Twin sync:** `snapshotVersion: 6`, `bsmVersion: 3`, `missionVersion: 1`.

### Time 10s (`Tick 10`, `phase = 0.286`) — Interior Advance & BSM Versioning
- **What is happening:** Fire #1 reaches `1,200 kW` (`357°C`); Room 201 CO reaches `514 ppm`.
- **Sensors changed:** `THM-201 = 413°C`, `GAS-201 = 514 ppm CO`.
- **AI decisions:** Unchanged static list.
- **Responders:** `E1-LEAD` reaches `[34.8, 6.9, 33.9]` (`SCBA 265 bar`, `128 bpm`); `E1-RESCUE` reaches `[39.0, 6.9, 34]`; `L2-VENT` reaches `[59.9, 13.3, 38]`.
- **Robots & Vehicles:** Unchanged.
- **UI & Analytics:** `bsmVersion` increments to `4` (`3 + Math.floor(10 / 10)`), `missionVersion` increments to `2` (`1 + Math.floor(10 / 8)`).
- **Mission updates:** `Mission #1` reaches `43%`, `Mission #2` reaches `36%`. Missions `#3`, `#4`, `#5`, `#6` remain static.

### Time 15s (`Tick 15`, `phase = 0.429`) — First Survivability & Bucket Shift
- **What is happening:** Fire #1 hits `1,360 kW` (`416°C`). Occupant-01 survivability drops to `57%`; Occupant-02 drops to `67%`.
- **Sensors changed:** `THM-201 = 464°C`, `GAS-201 = 611 ppm CO`, `SMK-201 = 0.80 obs/m`.
- **AI decisions:** Still identical static 3 recommendations.
- **Responders:** `E1-LEAD` reaches `[33.2, 6.9, 31.8]` (`SCBA 255 bar`); `E1-RESCUE` reaches `[37.5, 6.9, 34]`.
- **Occupants:** At `tick = 16` (`tick > 15`), `Occupant-06` flips bucket from `AlreadySafe` to `AlreadyRescued` (though already standing in Ground Lobby).
- **Robots & Vehicles:** Unchanged.
- **Mission updates:** `Mission #1` reaches `54%`, `Mission #2` reaches `47%`.

### Time 20s (`Tick 20`, `phase = 0.571`) — Peak Escalation Window
- **What is happening:** Fire #1 reaches `1,520 kW` (`474°C`); Room 201 heat reaches `474°C`; Floor 3 Room 301 heat reaches `79°C`.
- **Sensors changed:** `THM-201 = 516°C`, `GAS-201 = 709 ppm CO`, `GAS-305 = 193 ppm VOC`.
- **Responders:** `E1-LEAD` (`SCBA 245 bar`, `137 bpm`); `E1-RESCUE` (`SCBA 243 bar`, `140 bpm`); `L2-VENT` (`SCBA 276 bar`, `111 bpm`).
- **Digital Twin sync:** `bsmVersion` increments to `5`, `missionVersion` to `3`, `snapshotVersion: 21`.

### Time 25s–26s (`Tick 26`, `phase = 0.743`) — First Sensor Degradation Fault
- **What is happening:** Thermal Lab 201 exceeds `545°C` and `825 ppm CO`.
- **Sensors changed:** At `tick > 25`, `GAS-201` flips from `Healthy` (`confidence: 0.92`) to **`Degraded`** (`confidence: 0.72`).
- **UI changes:** Top-level `Faults` counter in `DashboardPage` increments from `0` to `1`. Timeline Event #5 changes severity from `Info` to `Warning`.
- **Mission updates:** `Mission #1` reaches `79%`, `Mission #2` reaches `71%`.

### Time 28s–31s (`Ticks 29–31`, `phase = 0.829–0.886`) — Egress State & Feed Degradation
- **Responders:** At `tick > 28`, `E1-LEAD` transitions state from `InteriorAttack` to **`Exiting`** (color changes, though position continues moving toward `201` linearly rather than reversing out along the corridor!).
- **Sensors changed:** At `tick > 30`, `SMK-301` flips from `Healthy` (`confidence: 0.90`) to **`Conflicting`** (`confidence: 0.65`). `Faults` counter increments from `1` to `2`.
- **UI changes:** Top bar `Feed: Nominal (42ms)` changes to **`Feed: Degraded (42ms)`** (`amber` warning badge).

### Time 32s–35s (`Ticks 33–35`, `phase = 0.943–1.00`) — Rescue Completion & Medical Handoff
- **What is happening:** Fire #1 reaches its cap of `2,000 kW` (`650°C`, `6.4 m` radius); CO peaks at `1,000 ppm`.
- **Mission updates:** At `tick > 32`:
  - `Mission #1` (`Extract trapped occupant in Thermal Lab 201`) transitions from `Executing` to **`Completed`** (`95% → 100%` at `tick 35`).
  - `Mission #6` (`Post-extraction airway & trauma stabilization`) transitions from `Queued (0%)` to **`Executing (50%)`**.
- **Responders & Occupants:** Despite `Mission #1` completing, `Occupant-01` (`Trapped`) remains at `[24, 6.9, 22]` inside burning Room 201, and `E1-RESCUE` stays at Floor 2 instead of escorting the victim to Ground Lobby (`101`).

### Time 36s–39s (`Ticks 36–39`, `phase = 1.00`) — Plateau & Abrupt Loop Wrap
- **What is happening:** `phase = Math.min(1, tick / 35)` clamps at `1.0`. Every fire, sensor, occupant, firefighter, and mission freezes completely for 4 consecutive seconds (`ticks 36, 37, 38, 39`), with only `tick`, `timestampMs`, and `checksumFnv1a` advancing.
- **Simulation Finish:** At `tick 39 → 0`, the entire scenario wraps instantaneously back to `Tick 0` with no incident summary, completion banner, or pause-at-end option.

---

## 3. Audit Findings: Gaps, Dead Elements & Weak Storytelling

### 3.1 Parts That Currently Do Nothing
1. **Exterior Emergency Vehicles (`StaticPropModels.tsx`):** `Fire Engine 1` and `EMS Rescue Ambulance 4` never arrive, move, deploy hose lines, or open triage bays across ticks `0–39`.
2. **Robots & AGVs (`ProductionCells.tsx`):** Robot arms swing purely on `clock.elapsedTime` regardless of thermal alarms or E-Stop status; AGVs are completely static and ignore evacuation/stoppages.
3. **4 of 6 Missions Never Progress:** `Mission #3` (`Evacuation`, stuck at `45%`), `Mission #4` (`Search`, stuck at `30%`), `Mission #5` (`RIT`, static `100%`), and `Mission #6` (jumps to `50%` at `tick 33` and freezes).
4. **3 of 4 Responders Never Change State:** `E1-RESCUE` stays `SearchAndRescue`, `L2-VENT` stays `EnRoute`, and `RIT-ALPHA` stays `RITStandby` (stationary at `[56, 0.1, 24]`) for the entire 40-second run.
5. **5 of 12 Sensors Are Static Constants:** `RAD-203` (`3`), `CAM-101` (`1`), `THM-209` (`41°C`), `SMK-106` (`0.04`), `CAM-302` (`1`), `THM-210` (`36°C`), and `GAS-108` (`18 ppm`) never change a single digit.
6. **AI Advisory Recommendations (`recommendations`):** Static array of 3 items (`Pending`) across all 40 ticks; no new advisories are generated as `GAS-201` degrades, `SMK-301` conflicts, or `Mission #1` completes.
7. **Timeline Events (`timeline`):** Events `1–4` are hardcoded static entries (`tick 0, 4, 6, 12`) visible even at `Tick 0`! Only Event `5` updates dynamically (`tick=${tick}`).

### 3.2 Dead Moments in the Simulation
- **Ticks 36–39 (4-second freeze):** Because `phase = Math.min(1, tick / 35)`, the final 4 seconds of the simulation are completely frozen visually and numerically.
- **Ticks 16–25 (9-second quiet stretch):** Zero discrete events, zero state transitions, and zero timeline milestones occur between `tick 16` and `tick 25`.
- **Loop Reset (`Tick 39 → Tick 0`):** Silent wrap-around destroys the sense of mission resolution.

### 3.3 Where the Story Is Weak
1. **Fire Never Gets Suppressed:** Even though `Mission #2` (`Interior attack thermal origin`) reaches `90%` and `Mission #1` completes rescue, Fire #1 (`2,000 kW`) and Fire #2 (`960 kW`) only grow monotonically until the loop resets — making firefighter suppression look ineffective.
2. **Direction Contradiction on Egress:** At `tick > 28`, `E1-LEAD` enters state `Exiting` while its linear position formula (`38 - advance * 0.7`) keeps moving *deeper* toward Room 201 instead of retreating toward Stair-B.
3. **Victim-Rescue Disconnect:** `Mission #1` (`Extract trapped occupant`) marks `Completed` at `tick 33`, yet `Occupant-01` remains marked `Trapped` inside Room 201 at `[24, 6.9, 22]`.
4. **Premature Timeline Spoilers:** At `Tick 0`, the timeline already displays events scheduled for `Tick 4`, `Tick 6`, and `Tick 12`.

### 3.4 Where the User Cannot Understand What Is Happening
1. **No Live Narrative Banner / Phase Indicator:** Nothing in the Command Center summarizes the current incident phase (e.g., *Ignition → Interior Attack → Sensor Fault → Extraction Complete*) as ticks advance.
2. **Invisible Cause-and-Effect:** When `Feed: Degraded` triggers at `tick 31` or `Faults` jumps to `2`, there is no toast, highlight, or timeline callout explaining *which* sensor failed (`GAS-201`, `SMK-301`) unless the user inspects individual 3D tooltips.
3. **No Clear "Story End" State:** Without an end-of-scenario summary or pause-on-complete, an operator watching at `1x` sees the fire hit peak intensity and suddenly teleport back to `Tick 0`.
