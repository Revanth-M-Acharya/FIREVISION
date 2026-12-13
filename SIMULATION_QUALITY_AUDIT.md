# FireVision — Simulation Quality Audit (Subphase 9.5.6)

**Audit Scope:** Subphase 9.5.6 (Simulation Quality Audit — Assessment & Scoring Only)
**Evaluated Against:** `MockSnapshotProvider.ts`, `ProceduralHazards.tsx`, `ProceduralFirefighters.tsx`, `ProceduralOccupants.tsx`, `ProductionCells.tsx`, `StaticPropModels.tsx`, `FacilityEnvironment.tsx`, `MissionWorkspacePanel.tsx`, and `AnalyticsPage.tsx`.

---

## 1. Qualitative Assessment

| Audit Question | Assessment | Evidence |
| --- | --- | --- |
| **Is the simulation realistic?** | **Partially (6.5/10)** | Fire heat release (`880 → 2000 kW`), CO (`320 → 1000 ppm`), SCBA consumption (`285 → 215 bar`), and sensor degradation (`GAS-201`, `SMK-301`) follow realistic curves, but fires never respond to suppression and `E1-LEAD` moves toward the fire even when marked `Exiting`. |
| **Does it look like a real emergency?** | **Yes visually (8.0/10)** | Custom GLSL fire, rising smoke plumes, volumetric gas clouds, pulsing beacons on Fire Engine 1 & EMS Ambulance 4, heat maps, and multi-floor AMC-01 industrial architecture create a convincing command-center emergency scene. |
| **Does it feel alive?** | **Moderately (6.5/10)** | Fire shaders, embers, point-light flicker, robot arms, and responder stride bob keep the scene moving at 60 FPS, but exterior vehicles, AGVs, 5 of 6 occupants, and ticks `36–39` are static. |
| **Are animations believable?** | **Good for shaders & responders (7.5/10)** | `ProceduralFirefighters.tsx` uses exponential `lerp` + stride bob + pulsing PASS beacons; GLSL shaders flicker organically. Occupants (`InstancedMesh`) snap cleanly on tick updates without walking animation, and robot arms ignore E-Stop. |
| **Are vehicles moving naturally?** | **No (3.0/10)** | Fire Engine 1, EMS Ambulance 4, and 4 parking-lot vehicles are stationary CC0 props (`StaticPropModels.tsx`). Only their emergency lightbars pulse. |
| **Do firefighters look coordinated?** | **Partially (6.0/10)** | Roles (`E1-LEAD`, `E1-RESCUE`, `L2-VENT`, `RIT-ALPHA`), SCBA margins, and Primary/Backup/RIT assignments are well-modeled, but `E1-RESCUE` stays on Floor 2 after `Mission #1` completes, `RIT-ALPHA` never stages forward, and `E1-LEAD` lacks a retreat path when `Exiting`. |
| **Do victims behave correctly?** | **Partially (5.0/10)** | Survivability and priority scores (`Trapped 94.5`, `Critical 86.2`, `High 67.4`) track hazard exposure accurately, and `Occupant-03` evacuates along Floor 2 (`x: 25 → 39`), but `Occupant-01` remains at `[24, 6.9, 22]` even after rescue completes at `tick 33`. |
| **Do robots have purpose?** | **Limited (4.5/10)** | Production robots and AGVs have detailed industrial 3D geometry and hover metadata (`Battery Assembly Cell`, `Thermal Alarm (E-Stop)`), yet their `useFrame` rotation continues oscillating regardless of fire alarms or power isolation. |
| **Does the command center clearly communicate progress?** | **Strong UI, weak narrative (7.5/10)** | Mission progress rings, SCBA bars, Fault counters, `Feed: Degraded` alerts, Black Box FNV-1a verification, and Recharts analytics are clear and responsive, though timeline events spoil future ticks (`tick 4, 6, 12` visible at `Tick 0`) and no end-of-scenario summary appears at `Tick 39`. |

---

## 2. Subsystem Quality Scores (`/10`)

| Subsystem | Score | Justification |
| --- | :---: | --- |
| **Facility & 3D Industrial Environment** | **9.0 / 10** | Full 4-level `140m x 84m` AMC-01 complex with calibrated concrete/glass/steel PBR materials, exterior substation, water tanks, helipad, hydrants, muster zone, and grounded CC0 props (`StaticPropModels.tsx`). |
| **Fire, Smoke, Heat & Gas Visualization** | **8.5 / 10** | Custom GLSL shaders (`fireShader`, `smokeShader`, `gasShader`, `heatMapShader`), dynamic point-light flicker, ember particles, and 4-field hover tooltips on fire seats. Loses 1.5 points because fire intensity never decreases during suppression. |
| **Command Center UI & Analytics** | **8.0 / 10** | Unified Obsidian Command theme, 68/32 viewport split, TanStack mission table, floating 2D tactical floor window, Recharts trend graphs, and strict read-only replay locks. |
| **Digital Twin Sync & Integrity** | **9.0 / 10** | Single-source monotonic versioning (`bsmVersion`, `graphVersion`, `missionVersion`, `snapshotVersion`), FNV-1a checksums, zero-polling WebSocket stream, and FastAPI/QNX bridge abstraction. |
| **Sensor Simulation & Telemetry** | **6.5 / 10** | Realistic thermal/smoke/CO ramps plus `Degraded` (`tick 26`) and `Conflicting` (`tick 31`) fault injections, offset by 7 of 12 sensors remaining constant across all 40 ticks. |
| **Responder & Victim Behavior** | **5.5 / 10** | Smooth `lerp` responder motion, stride bob, and realistic SCBA/HR curves, offset by static `Occupant-01` post-rescue, non-retreating `E1-LEAD` `Exiting` path, and stationary `RIT-ALPHA`. |
| **AI Missions & Advisories** | **6.0 / 10** | Clean DAG dependencies (`Mission #1 → #6`), strict `advisoryOnly: true` safety model, and operator rationale dialog, offset by static advisory list and 4 missions not progressing during playback. |
| **Vehicles, Robots & AGVs** | **4.0 / 10** | High visual fidelity and hover metadata, but zero trajectory/arrival logic for fleet vehicles and no alarm-linked E-Stop behavior on robotic arms/AGVs. |
| **Scenario Storytelling & Pacing** | **5.5 / 10** | Strong opening (`0–15s`) and fault escalation (`25–33s`), weakened by premature timeline entries at `Tick 0`, a 4-second freeze (`ticks 36–39`), and an abrupt loop reset at `Tick 39 → 0`. |

**Overall Simulation Quality Score:** **6.9 / 10** *(Strongest in 3D visualization, architecture, and command UI; weakest in vehicle/robot reactivity, post-rescue entity movement, and end-of-scenario pacing).*
