# Commander Tablet Architecture (Phases 12.1 – 12.10)

## Overview

The **Incident Commander Field Tablet** (`frontend/src/pages/CommanderTabletPage.tsx`) transforms FireVision into a ruggedized, interactive QNX SDP 8.0 Command Terminal running in synchronized split-screen (or expanded tablet view) alongside the 3D Digital Twin movie simulation.

## Single Source of Truth & Data Flow

```text
DigitalTwinSnapshot + StoryClock (useScenarioDirectorStore)
        │
        ▼
  ┌────────────────────────────────────────────────────────┐
  │ QNX Orchestration & Radio Engines (Read-Only Inputs)   │
  └─────┬──────────────────────┬───────────────────────┬───┘
        ▼                      ▼                       ▼
  Team Operations     Interactive Decision     QNX Tactical Advisor
  (7 Human Teams)     Engine (22 Commands)     (Read-Only Reasons)
        │                      │                       │
        └──────────────────────┼───────────────────────┘
                               ▼
              Dynamic Mission Objectives Engine
        (Dependencies, Timeline, Events, Failures, History)
                               │
                               ▼
            Consequence & Mission Analytics Engine
         (Health, Quality, Resources, Impacts, Outcome)
                               │
                               ▼
          After Action Review & ICS Report Engine
       (0-1000 Score, S+ Grade, 11 Badges, Printable Report)
```

## Phase Breakdown (12.1 – 12.10)

- **12.1 — Tablet UI Foundation:** Matte dark graphite CAD bezel (`QNX SDP 8.0 FIELD COMMAND TERMINAL`), synchronized clocks, Floor Navigator, Situation Overview, Tactical Building Map.
- **12.2 — QNX State Synchronization:** Zero duplicated timers or simulation clones; instant Play/Pause/Reset/Scenario sync with `StoryClock`.
- **12.3 — Live Radio Communication System:** Deterministic multi-channel dispatch (`COMMAND`, `ALPHA TEAM`, `BRAVO TEAM`, `CHARLIE TEAM`, `HAZMAT`, `EMS`, `POLICE`, `SECURITY`, `QNX SYSTEM`) with unread badges and acknowledgements.
- **12.4 — Team Management System:** Individual human responder tracking across 7 teams (zero robots/drones in Command Tablet operations), SCBA levels, vitals, assignments, and medical/resource panels.
- **12.5 — Interactive Decision Engine:** 22 tactical commands across deterministic scenario checkpoints with QNX suggestions (`followsQnx`) vs. Commander authority and facility state effects (fire doors, dampers, power isolation, sprinklers, HVAC).
- **12.6 — QNX Tactical Advisor (`advisor/`):** Pure read-only risk assessment, primary + alternative options (`Option A`/`B`/`C`), 30–120s predictions, 14-point mission summary, and zero chatbot inputs.
- **12.7 — Dynamic Mission Objectives (`mission/`):** Scenario-synchronized Primary, Secondary, Optional, Critical, Hidden, and Emergency objectives with dependency locks, Past/Current/Future timeline, and live newest-first incident event feed.
- **12.8 — Multi-Outcome Consequence Engine (`analytics/`):** Immediate/Delayed/Potential/Strategic impact cards (`+45` / `-30`), 9-dimension Mission Health, Command Quality grading, resource fatigue tracking, and ratings (`PERFECT` through `CRITICAL FAILURE`).
- **12.9 — After Action Review & Report (`aar/`):** `0–1000` ICS scoring across 10 categories, `S+`–`FAIL` grades, scrubbable replay timeline, zone heatmap visualization, Top 5 strengths/improvements, 11 achievement badges, rank certification (`Recruit`–`Master Commander`), and exportable printable report preview.
- **12.10 — Production Readiness Polish:** Stepped QNX SDP 8.0 terminal boot screen with automatic session skip, 160ms panel transitions, inline command confirmation status strip, optional Web Audio UI cues (isolated from narration), keyboard shortcuts (`Alt+1`–`Alt+9`), graceful degraded-feed/pause/complete notices, and React memoization.

## Strict Safety & Boundary Guarantees

1. **Human Authority:** QNX only advises; human Incident Commanders explicitly authorize all actions.
2. **Movie Preservation:** `StoryClock`, `ScenarioCatalog`, narration scripts, camera choreography, and 3D animations remain untouched by Commander Tablet interactions.
3. **Deterministic Reproducibility:** Zero random number generators or independent wall timers govern gameplay state, scores, or consequences.
