# FIREVISION — Phase 11.4 Master Narration & Presentation Production Script

**Total Scope:** 10 Scenarios × 10 Chapters = **100 Production Chapters**  
**Authority:** Aligned 1:1 with `frontend/src/director/ScenarioCatalog.ts` (`SCENARIO_CATALOG`).

---

## Scenario: Fire in Battery Lab (`battery-lab-fire`)
- **Category:** Thermal Runaway | **Origin Zone:** Thermal Lab 201
- **Summary:** Thermal Runaway emergency orchestration scenario originating in Thermal Lab 201.

### Chapter 01: Normal Factory Operations (`battery-lab-fire-ch-01`)
- **Scene Objective:** Maintain baseline production & continuous sensor monitoring
- **Expected Duration:** 12s (Ticks 0–1.9) | **Pause Duration:** 0.35s between sentences
- **Camera Cue:** `Isometric` — Wide -> Medium Establishing -> Dolly Sweep
- **Animation Cue:** personnel, agvs, forklifts, robotArms
- **Lighting Cue:** Nominal Daylight + Cool Work Bay Fill
- **Sound Cue:** Subtle Server Hum & Conveyor Cadence
- **Subtitle (2-line max):** `THERMAL LAB 201` / `Production nominal. QNX safety active.`
- **Voice Script:**
  1. Inside Astraforge AMC-01, robots, forklifts, and crew move in steady rhythm.
  2. Behind the scenes, QNX watches every sensor and power line without ever slowing down.
  3. Even under full production load, life-safety checks stay isolated and protected.
- **Judge Takeaway:** QNX keeps safety checks isolated from heavy factory load.

### Chapter 02: Heat Anomaly Detected (`battery-lab-fire-ch-02`)
- **Scene Objective:** Isolate localized anomaly at Thermal Lab 201
- **Expected Duration:** 13s (Ticks 2–3.9) | **Pause Duration:** 0.45s between sentences
- **Camera Cue:** `RoomFocus` — Push -> Room Focus -> Close-up Sensor Lock
- **Animation Cue:** heatMap, sensors
- **Lighting Cue:** Amber Heat Glow + Pulse on Origin Cell
- **Sound Cue:** Subtle Electrical Hum -> Soft Alert Chime
- **Subtitle (2-line max):** `THERMAL LAB 201` / `Heat spike confirmed. Priority elevated.`
- **Voice Script:**
  1. Inside Thermal Lab 201, temperatures suddenly climb past normal limits.
  2. Multiple sensors confirm this is no glitch — something is overheating fast.
  3. QNX immediately raises alert priority so the building gains fourteen critical extra seconds.
- **Judge Takeaway:** Early deterministic warning buys 14 extra seconds.

### Chapter 03: Smoke & Gas Detected (`battery-lab-fire-ch-03`)
- **Scene Objective:** Cross-validate smoke, gas, and thermal signatures
- **Expected Duration:** 13s (Ticks 4–7.9) | **Pause Duration:** 0.45s between sentences
- **Camera Cue:** `IncidentFocus` — Close-up Thermal -> Plume Tracking Orbit
- **Animation Cue:** smoke, gas, sensors
- **Lighting Cue:** Amber Rim + Volumetric Smoke Haze
- **Sound Cue:** Ventilation Hiss + Three-Channel Confirm Chime
- **Subtitle (2-line max):** `THERMAL LAB 201` / `Smoke and gas verified at 99%.`
- **Voice Script:**
  1. Within moments, optical smoke detectors and gas sensors trip together.
  2. Instead of sounding a blind panic alarm, QNX cross-checks three feeds and hits ninety-nine percent certainty.
  3. It predicts where smoke will travel next and prepares to lock the danger inside one room.
- **Judge Takeaway:** Three-sensor voting prevents costly false alarms.

### Chapter 04: AI Confirms Fire & QNX Takeover (`battery-lab-fire-ch-04`)
- **Scene Objective:** Activate facility alarm, E-Stop, and QNX deterministic dispatch
- **Expected Duration:** 14s (Ticks 8–13.9) | **Pause Duration:** 0.60s between sentences
- **Camera Cue:** `FloorIsolation` — Reveal -> Floor Isolation Push -> FD-12 Close-up
- **Animation Cue:** alarm, sprinklers, pressurization
- **Lighting Cue:** Emergency Crimson Strobe + Floor 2 Focus Glow
- **Sound Cue:** Control Room Klaxon -> Fire Door Pneumatic Lock
- **Subtitle (2-line max):** `THERMAL LAB 201` / `QNX seals FD-12. HVAC shutdown active.`
- **Voice Script:**
  1. The emergency is confirmed, and several building systems demand the processor at the exact same instant.
  2. QNX immediately reorganizes execution so every life-critical task runs without delay.
  3. Fire Door FD-12 seals shut, airflow stops, robots halt safely, and clean rescue stairs pressurize.
- **Judge Takeaway:** When tasks collide, QNX guarantees life-critical execution first.

### Chapter 05: Factory Evacuation (`battery-lab-fire-ch-05`)
- **Scene Objective:** Evacuate all non-emergency personnel to Muster Zone A
- **Expected Duration:** 14s (Ticks 14–21.9) | **Pause Duration:** 0.50s between sentences
- **Camera Cue:** `GuidedTour` — Wide Corridor Tracking -> Muster Reveal
- **Animation Cue:** personnel, fireDoors, muster
- **Lighting Cue:** Green Illuminated Exit Flow vs Dark Smoked Wing
- **Sound Cue:** Footsteps + Crowd Egress Flow + Door Seals
- **Subtitle (2-line max):** `THERMAL LAB 201` / `Corridor blocked. Green exit paths active.`
- **Voice Script:**
  1. Workers need a clear path out before smoke reaches the main hallways.
  2. Because Corridor B is blocked, QNX lights safe green paths toward Stair-A and saves Stair-B for firefighters.
  3. All ten workers reach the outside assembly zone safely without congestion.
- **Judge Takeaway:** Dynamic rerouting separates escaping staff from firefighters.

### Chapter 06: Fire Department Dispatched (`battery-lab-fire-ch-06`)
- **Scene Objective:** Stage suppression apparatus, ALS ambulance, and traffic cordon
- **Expected Duration:** 13s (Ticks 22–25.9) | **Pause Duration:** 0.50s between sentences
- **Camera Cue:** `VehicleFollow` — Exterior Wide -> Vehicle Tracking -> South Apron Hold
- **Animation Cue:** vehicles, police, ems
- **Lighting Cue:** Red/Blue Apparatus Beacons on South Apron
- **Sound Cue:** Approaching Fire Engine + Distance-Scaled Siren
- **Subtitle (2-line max):** `THERMAL LAB 201` / `Fire and EMS staged. Ingress clear.`
- **Voice Script:**
  1. Fire engines, paramedics, and police arrive on the south apron within moments.
  2. Before stepping inside, commanders see the exact fire room, hazard class, and trapped worker.
  3. Police clear the gate lane so responders move in fast with zero guesswork.
- **Judge Takeaway:** Responders arrive knowing exact room, hazard, and victim spot.

### Chapter 07: Robot Reconnaissance (`battery-lab-fire-ch-07`)
- **Scene Objective:** Maintain live thermal mapping despite GAS-201 sensor degradation
- **Expected Duration:** 14s (Ticks 26–28.9) | **Pause Duration:** 0.45s between sentences
- **Camera Cue:** `MissionFocus` — Follow Scout Robot -> Stair-B Bypass Reveal
- **Animation Cue:** robotScout, routes, aiTrace
- **Lighting Cue:** Thermal Overlay Contrast + Fault Beacon Amber
- **Sound Cue:** Radio Telemetry Chirp + Robot Tread Servo
- **Subtitle (2-line max):** `THERMAL LAB 201` / `Fault isolated. Scout guides safe bypass.`
- **Voice Script:**
  1. Rising heat knocks out a corridor gas sensor — a fault that could blind an ordinary system.
  2. QNX isolates that failed sensor cleanly while our scout robot streams live thermal vision ahead.
  3. QNX guides crews through the clean stairwell bypass, saving thirty-eight precious seconds.
- **Judge Takeaway:** Isolated sensor failure never crashes the command system.

### Chapter 08: Fire Suppression (`battery-lab-fire-ch-08`)
- **Scene Objective:** Contain fire origin and protect adjacent Server Facility 202
- **Expected Duration:** 14s (Ticks 29–31.9) | **Pause Duration:** 0.55s between sentences
- **Camera Cue:** `AutoFollow` — Interior Close-up -> Suppression Action Orbit -> Hold
- **Animation Cue:** firefighters, sprinklers, fire, smoke
- **Lighting Cue:** Orange Fire Flicker Cooling to Cool Steam Mist
- **Sound Cue:** Crackling Flame -> High-Pressure Pump & Steam Hiss
- **Subtitle (2-line max):** `THERMAL LAB 201` / `90% knockdown. Critical servers protected.`
- **Voice Script:**
  1. Twin hose teams and sprinklers hit the fire together while QNX watches every air tank and heat zone.
  2. Live tracking keeps the rescue airlock clear and protects nearby critical servers.
  3. Heat drops rapidly as ninety percent of the blaze comes under control.
- **Judge Takeaway:** QNX coordinates crews, water, and airlock pressure under peak load.

### Chapter 09: Victim Rescue (`battery-lab-fire-ch-09`)
- **Scene Objective:** Complete victim extraction, ALS airway care, and hospital transfer
- **Expected Duration:** 14s (Ticks 32–35.9) | **Pause Duration:** 0.60s between sentences
- **Camera Cue:** `IncidentFocus` — Close-up Entry -> Extraction Follow -> Ambulance Handover
- **Animation Cue:** occupants, firefighters, ems
- **Lighting Cue:** Clean Emerald Airlock vs Warm Rescue Bay
- **Sound Cue:** SCBA Breathing Cadence + Stretcher Handover + EMS Ready
- **Subtitle (2-line max):** `THERMAL LAB 201` / `Victim rescued safely. Zero fatalities.`
- **Voice Script:**
  1. With flames beaten back, Rescue Alpha enters through the clean pressurized stairwell.
  2. QNX guides the team straight to the trapped technician and hands off care to waiting paramedics.
  3. Survivability recovers to ninety-two percent with zero fatalities.
- **Judge Takeaway:** Priority scheduling guarantees Priority-1 rescue never waits.

### Chapter 10: Recovery & Production Restart (`battery-lab-fire-ch-10`)
- **Scene Objective:** Verify zero hotspots, restore 480V power, and clear facility restart
- **Expected Duration:** 16s (Ticks 36–39) | **Pause Duration:** 0.70s between sentences
- **Camera Cue:** `Isometric` — Pull Back -> Whole-Facility Wide -> Final Settle
- **Animation Cue:** recovery, ventilation, fireCooling
- **Lighting Cue:** Balanced Recovery Daylight + All-Green Ready
- **Sound Cue:** Roof Exhaust Spindown + Black Box Seal Tone
- **Subtitle (2-line max):** `THERMAL LAB 201` / `Zero hotspots. Audit trail sealed.`
- **Voice Script:**
  1. Our scout robot confirms every hotspot is cool while roof exhaust clears the remaining smoke.
  2. QNX restores safe facility power and seals an unforgeable digital log of every decision.
  3. When every second counted, QNX did not just watch the crisis — it protected every life.
- **Judge Takeaway:** From anomaly to signed audit log, QNX protected every life.

---

## Scenario: Chemical Leak (`chemical-leak`)
- **Category:** Hazmat Containment | **Origin Zone:** Chemical Lab 202
- **Summary:** Hazmat Containment emergency orchestration scenario originating in Chemical Lab 202.

### Chapter 01: Normal Factory Operations (`chemical-leak-ch-01`)
- **Scene Objective:** Maintain baseline production & continuous sensor monitoring
- **Expected Duration:** 12s (Ticks 0–1.9) | **Pause Duration:** 0.35s between sentences
- **Camera Cue:** `Isometric` — Wide -> Medium Establishing -> Dolly Sweep
- **Animation Cue:** personnel, agvs, forklifts, robotArms
- **Lighting Cue:** Nominal Daylight + Cool Work Bay Fill
- **Sound Cue:** Subtle Server Hum & Conveyor Cadence
- **Subtitle (2-line max):** `CHEMICAL LAB 202` / `Production nominal. QNX safety active.`
- **Voice Script:**
  1. Inside Astraforge AMC-01, robots, forklifts, and crew move in steady rhythm.
  2. Behind the scenes, QNX watches every sensor and power line without ever slowing down.
  3. Even under full production load, life-safety checks stay isolated and protected.
- **Judge Takeaway:** QNX keeps safety checks isolated from heavy factory load.

### Chapter 02: Heat Anomaly Detected (`chemical-leak-ch-02`)
- **Scene Objective:** Isolate localized anomaly at Chemical Lab 202
- **Expected Duration:** 13s (Ticks 2–3.9) | **Pause Duration:** 0.45s between sentences
- **Camera Cue:** `RoomFocus` — Push -> Room Focus -> Close-up Sensor Lock
- **Animation Cue:** heatMap, sensors
- **Lighting Cue:** Amber Heat Glow + Pulse on Origin Cell
- **Sound Cue:** Subtle Electrical Hum -> Soft Alert Chime
- **Subtitle (2-line max):** `CHEMICAL LAB 202` / `Heat spike confirmed. Priority elevated.`
- **Voice Script:**
  1. Inside Chemical Lab 202, temperatures suddenly climb past normal limits.
  2. Multiple sensors confirm this is no glitch — something is overheating fast.
  3. QNX immediately raises alert priority so the building gains fourteen critical extra seconds.
- **Judge Takeaway:** Early deterministic warning buys 14 extra seconds.

### Chapter 03: Smoke & Gas Detected (`chemical-leak-ch-03`)
- **Scene Objective:** Cross-validate smoke, gas, and thermal signatures
- **Expected Duration:** 13s (Ticks 4–7.9) | **Pause Duration:** 0.45s between sentences
- **Camera Cue:** `IncidentFocus` — Close-up Thermal -> Plume Tracking Orbit
- **Animation Cue:** smoke, gas, sensors
- **Lighting Cue:** Amber Rim + Volumetric Smoke Haze
- **Sound Cue:** Ventilation Hiss + Three-Channel Confirm Chime
- **Subtitle (2-line max):** `CHEMICAL LAB 202` / `Smoke and gas verified at 99%.`
- **Voice Script:**
  1. Within moments, optical smoke detectors and gas sensors trip together.
  2. Instead of sounding a blind panic alarm, QNX cross-checks three feeds and hits ninety-nine percent certainty.
  3. It predicts where smoke will travel next and prepares to lock the danger inside one room.
- **Judge Takeaway:** Three-sensor voting prevents costly false alarms.

### Chapter 04: AI Confirms Fire & QNX Takeover (`chemical-leak-ch-04`)
- **Scene Objective:** Activate facility alarm, E-Stop, and QNX deterministic dispatch
- **Expected Duration:** 14s (Ticks 8–13.9) | **Pause Duration:** 0.60s between sentences
- **Camera Cue:** `FloorIsolation` — Reveal -> Floor Isolation Push -> FD-12 Close-up
- **Animation Cue:** alarm, sprinklers, pressurization
- **Lighting Cue:** Emergency Crimson Strobe + Floor 2 Focus Glow
- **Sound Cue:** Control Room Klaxon -> Fire Door Pneumatic Lock
- **Subtitle (2-line max):** `CHEMICAL LAB 202` / `QNX seals FD-12. HVAC shutdown active.`
- **Voice Script:**
  1. The emergency is confirmed, and several building systems demand the processor at the exact same instant.
  2. QNX immediately reorganizes execution so every life-critical task runs without delay.
  3. Fire Door FD-12 seals shut, airflow stops, robots halt safely, and clean rescue stairs pressurize.
- **Judge Takeaway:** When tasks collide, QNX guarantees life-critical execution first.

### Chapter 05: Factory Evacuation (`chemical-leak-ch-05`)
- **Scene Objective:** Evacuate all non-emergency personnel to Muster Zone A
- **Expected Duration:** 14s (Ticks 14–21.9) | **Pause Duration:** 0.50s between sentences
- **Camera Cue:** `GuidedTour` — Wide Corridor Tracking -> Muster Reveal
- **Animation Cue:** personnel, fireDoors, muster
- **Lighting Cue:** Green Illuminated Exit Flow vs Dark Smoked Wing
- **Sound Cue:** Footsteps + Crowd Egress Flow + Door Seals
- **Subtitle (2-line max):** `CHEMICAL LAB 202` / `Corridor blocked. Green exit paths active.`
- **Voice Script:**
  1. Workers need a clear path out before smoke reaches the main hallways.
  2. Because Corridor B is blocked, QNX lights safe green paths toward Stair-A and saves Stair-B for firefighters.
  3. All ten workers reach the outside assembly zone safely without congestion.
- **Judge Takeaway:** Dynamic rerouting separates escaping staff from firefighters.

### Chapter 06: Fire Department Dispatched (`chemical-leak-ch-06`)
- **Scene Objective:** Stage suppression apparatus, ALS ambulance, and traffic cordon
- **Expected Duration:** 13s (Ticks 22–25.9) | **Pause Duration:** 0.50s between sentences
- **Camera Cue:** `VehicleFollow` — Exterior Wide -> Vehicle Tracking -> South Apron Hold
- **Animation Cue:** vehicles, police, ems
- **Lighting Cue:** Red/Blue Apparatus Beacons on South Apron
- **Sound Cue:** Approaching Fire Engine + Distance-Scaled Siren
- **Subtitle (2-line max):** `CHEMICAL LAB 202` / `Fire and EMS staged. Ingress clear.`
- **Voice Script:**
  1. Fire engines, paramedics, and police arrive on the south apron within moments.
  2. Before stepping inside, commanders see the exact fire room, hazard class, and trapped worker.
  3. Police clear the gate lane so responders move in fast with zero guesswork.
- **Judge Takeaway:** Responders arrive knowing exact room, hazard, and victim spot.

### Chapter 07: Robot Reconnaissance (`chemical-leak-ch-07`)
- **Scene Objective:** Maintain live thermal mapping despite GAS-201 sensor degradation
- **Expected Duration:** 14s (Ticks 26–28.9) | **Pause Duration:** 0.45s between sentences
- **Camera Cue:** `MissionFocus` — Follow Scout Robot -> Stair-B Bypass Reveal
- **Animation Cue:** robotScout, routes, aiTrace
- **Lighting Cue:** Thermal Overlay Contrast + Fault Beacon Amber
- **Sound Cue:** Radio Telemetry Chirp + Robot Tread Servo
- **Subtitle (2-line max):** `CHEMICAL LAB 202` / `Fault isolated. Scout guides safe bypass.`
- **Voice Script:**
  1. Rising heat knocks out a corridor gas sensor — a fault that could blind an ordinary system.
  2. QNX isolates that failed sensor cleanly while our scout robot streams live thermal vision ahead.
  3. QNX guides crews through the clean stairwell bypass, saving thirty-eight precious seconds.
- **Judge Takeaway:** Isolated sensor failure never crashes the command system.

### Chapter 08: Fire Suppression (`chemical-leak-ch-08`)
- **Scene Objective:** Contain fire origin and protect adjacent Server Facility 202
- **Expected Duration:** 14s (Ticks 29–31.9) | **Pause Duration:** 0.55s between sentences
- **Camera Cue:** `AutoFollow` — Interior Close-up -> Suppression Action Orbit -> Hold
- **Animation Cue:** firefighters, sprinklers, fire, smoke
- **Lighting Cue:** Orange Fire Flicker Cooling to Cool Steam Mist
- **Sound Cue:** Crackling Flame -> High-Pressure Pump & Steam Hiss
- **Subtitle (2-line max):** `CHEMICAL LAB 202` / `90% knockdown. Critical servers protected.`
- **Voice Script:**
  1. Twin hose teams and sprinklers hit the fire together while QNX watches every air tank and heat zone.
  2. Live tracking keeps the rescue airlock clear and protects nearby critical servers.
  3. Heat drops rapidly as ninety percent of the blaze comes under control.
- **Judge Takeaway:** QNX coordinates crews, water, and airlock pressure under peak load.

### Chapter 09: Victim Rescue (`chemical-leak-ch-09`)
- **Scene Objective:** Complete victim extraction, ALS airway care, and hospital transfer
- **Expected Duration:** 14s (Ticks 32–35.9) | **Pause Duration:** 0.60s between sentences
- **Camera Cue:** `IncidentFocus` — Close-up Entry -> Extraction Follow -> Ambulance Handover
- **Animation Cue:** occupants, firefighters, ems
- **Lighting Cue:** Clean Emerald Airlock vs Warm Rescue Bay
- **Sound Cue:** SCBA Breathing Cadence + Stretcher Handover + EMS Ready
- **Subtitle (2-line max):** `CHEMICAL LAB 202` / `Victim rescued safely. Zero fatalities.`
- **Voice Script:**
  1. With flames beaten back, Rescue Alpha enters through the clean pressurized stairwell.
  2. QNX guides the team straight to the trapped technician and hands off care to waiting paramedics.
  3. Survivability recovers to ninety-two percent with zero fatalities.
- **Judge Takeaway:** Priority scheduling guarantees Priority-1 rescue never waits.

### Chapter 10: Recovery & Production Restart (`chemical-leak-ch-10`)
- **Scene Objective:** Verify zero hotspots, restore 480V power, and clear facility restart
- **Expected Duration:** 16s (Ticks 36–39) | **Pause Duration:** 0.70s between sentences
- **Camera Cue:** `Isometric` — Pull Back -> Whole-Facility Wide -> Final Settle
- **Animation Cue:** recovery, ventilation, fireCooling
- **Lighting Cue:** Balanced Recovery Daylight + All-Green Ready
- **Sound Cue:** Roof Exhaust Spindown + Black Box Seal Tone
- **Subtitle (2-line max):** `CHEMICAL LAB 202` / `Zero hotspots. Audit trail sealed.`
- **Voice Script:**
  1. Our scout robot confirms every hotspot is cool while roof exhaust clears the remaining smoke.
  2. QNX restores safe facility power and seals an unforgeable digital log of every decision.
  3. When every second counted, QNX did not just watch the crisis — it protected every life.
- **Judge Takeaway:** From anomaly to signed audit log, QNX protected every life.

---

## Scenario: Electrical Fire (`electrical-fire`)
- **Category:** Arc-Flash & Switchgear | **Origin Zone:** Electrical Room 111
- **Summary:** Arc-Flash & Switchgear emergency orchestration scenario originating in Electrical Room 111.

### Chapter 01: Normal Factory Operations (`electrical-fire-ch-01`)
- **Scene Objective:** Maintain baseline production & continuous sensor monitoring
- **Expected Duration:** 12s (Ticks 0–1.9) | **Pause Duration:** 0.35s between sentences
- **Camera Cue:** `Isometric` — Wide -> Medium Establishing -> Dolly Sweep
- **Animation Cue:** personnel, agvs, forklifts, robotArms
- **Lighting Cue:** Nominal Daylight + Cool Work Bay Fill
- **Sound Cue:** Subtle Server Hum & Conveyor Cadence
- **Subtitle (2-line max):** `ELECTRICAL ROOM 111` / `Production nominal. QNX safety active.`
- **Voice Script:**
  1. Inside Astraforge AMC-01, robots, forklifts, and crew move in steady rhythm.
  2. Behind the scenes, QNX watches every sensor and power line without ever slowing down.
  3. Even under full production load, life-safety checks stay isolated and protected.
- **Judge Takeaway:** QNX keeps safety checks isolated from heavy factory load.

### Chapter 02: Heat Anomaly Detected (`electrical-fire-ch-02`)
- **Scene Objective:** Isolate localized anomaly at Electrical Room 111
- **Expected Duration:** 13s (Ticks 2–3.9) | **Pause Duration:** 0.45s between sentences
- **Camera Cue:** `RoomFocus` — Push -> Room Focus -> Close-up Sensor Lock
- **Animation Cue:** heatMap, sensors
- **Lighting Cue:** Amber Heat Glow + Pulse on Origin Cell
- **Sound Cue:** Subtle Electrical Hum -> Soft Alert Chime
- **Subtitle (2-line max):** `ELECTRICAL ROOM 111` / `Heat spike confirmed. Priority elevated.`
- **Voice Script:**
  1. Inside Electrical Room 111, temperatures suddenly climb past normal limits.
  2. Multiple sensors confirm this is no glitch — something is overheating fast.
  3. QNX immediately raises alert priority so the building gains fourteen critical extra seconds.
- **Judge Takeaway:** Early deterministic warning buys 14 extra seconds.

### Chapter 03: Smoke & Gas Detected (`electrical-fire-ch-03`)
- **Scene Objective:** Cross-validate smoke, gas, and thermal signatures
- **Expected Duration:** 13s (Ticks 4–7.9) | **Pause Duration:** 0.45s between sentences
- **Camera Cue:** `IncidentFocus` — Close-up Thermal -> Plume Tracking Orbit
- **Animation Cue:** smoke, gas, sensors
- **Lighting Cue:** Amber Rim + Volumetric Smoke Haze
- **Sound Cue:** Ventilation Hiss + Three-Channel Confirm Chime
- **Subtitle (2-line max):** `ELECTRICAL ROOM 111` / `Smoke and gas verified at 99%.`
- **Voice Script:**
  1. Within moments, optical smoke detectors and gas sensors trip together.
  2. Instead of sounding a blind panic alarm, QNX cross-checks three feeds and hits ninety-nine percent certainty.
  3. It predicts where smoke will travel next and prepares to lock the danger inside one room.
- **Judge Takeaway:** Three-sensor voting prevents costly false alarms.

### Chapter 04: AI Confirms Fire & QNX Takeover (`electrical-fire-ch-04`)
- **Scene Objective:** Activate facility alarm, E-Stop, and QNX deterministic dispatch
- **Expected Duration:** 14s (Ticks 8–13.9) | **Pause Duration:** 0.60s between sentences
- **Camera Cue:** `FloorIsolation` — Reveal -> Floor Isolation Push -> FD-12 Close-up
- **Animation Cue:** alarm, sprinklers, pressurization
- **Lighting Cue:** Emergency Crimson Strobe + Floor 2 Focus Glow
- **Sound Cue:** Control Room Klaxon -> Fire Door Pneumatic Lock
- **Subtitle (2-line max):** `ELECTRICAL ROOM 111` / `QNX seals FD-12. HVAC shutdown active.`
- **Voice Script:**
  1. The emergency is confirmed, and several building systems demand the processor at the exact same instant.
  2. QNX immediately reorganizes execution so every life-critical task runs without delay.
  3. Fire Door FD-12 seals shut, airflow stops, robots halt safely, and clean rescue stairs pressurize.
- **Judge Takeaway:** When tasks collide, QNX guarantees life-critical execution first.

### Chapter 05: Factory Evacuation (`electrical-fire-ch-05`)
- **Scene Objective:** Evacuate all non-emergency personnel to Muster Zone A
- **Expected Duration:** 14s (Ticks 14–21.9) | **Pause Duration:** 0.50s between sentences
- **Camera Cue:** `GuidedTour` — Wide Corridor Tracking -> Muster Reveal
- **Animation Cue:** personnel, fireDoors, muster
- **Lighting Cue:** Green Illuminated Exit Flow vs Dark Smoked Wing
- **Sound Cue:** Footsteps + Crowd Egress Flow + Door Seals
- **Subtitle (2-line max):** `ELECTRICAL ROOM 111` / `Corridor blocked. Green exit paths active.`
- **Voice Script:**
  1. Workers need a clear path out before smoke reaches the main hallways.
  2. Because Corridor B is blocked, QNX lights safe green paths toward Stair-A and saves Stair-B for firefighters.
  3. All ten workers reach the outside assembly zone safely without congestion.
- **Judge Takeaway:** Dynamic rerouting separates escaping staff from firefighters.

### Chapter 06: Fire Department Dispatched (`electrical-fire-ch-06`)
- **Scene Objective:** Stage suppression apparatus, ALS ambulance, and traffic cordon
- **Expected Duration:** 13s (Ticks 22–25.9) | **Pause Duration:** 0.50s between sentences
- **Camera Cue:** `VehicleFollow` — Exterior Wide -> Vehicle Tracking -> South Apron Hold
- **Animation Cue:** vehicles, police, ems
- **Lighting Cue:** Red/Blue Apparatus Beacons on South Apron
- **Sound Cue:** Approaching Fire Engine + Distance-Scaled Siren
- **Subtitle (2-line max):** `ELECTRICAL ROOM 111` / `Fire and EMS staged. Ingress clear.`
- **Voice Script:**
  1. Fire engines, paramedics, and police arrive on the south apron within moments.
  2. Before stepping inside, commanders see the exact fire room, hazard class, and trapped worker.
  3. Police clear the gate lane so responders move in fast with zero guesswork.
- **Judge Takeaway:** Responders arrive knowing exact room, hazard, and victim spot.

### Chapter 07: Robot Reconnaissance (`electrical-fire-ch-07`)
- **Scene Objective:** Maintain live thermal mapping despite GAS-201 sensor degradation
- **Expected Duration:** 14s (Ticks 26–28.9) | **Pause Duration:** 0.45s between sentences
- **Camera Cue:** `MissionFocus` — Follow Scout Robot -> Stair-B Bypass Reveal
- **Animation Cue:** robotScout, routes, aiTrace
- **Lighting Cue:** Thermal Overlay Contrast + Fault Beacon Amber
- **Sound Cue:** Radio Telemetry Chirp + Robot Tread Servo
- **Subtitle (2-line max):** `ELECTRICAL ROOM 111` / `Fault isolated. Scout guides safe bypass.`
- **Voice Script:**
  1. Rising heat knocks out a corridor gas sensor — a fault that could blind an ordinary system.
  2. QNX isolates that failed sensor cleanly while our scout robot streams live thermal vision ahead.
  3. QNX guides crews through the clean stairwell bypass, saving thirty-eight precious seconds.
- **Judge Takeaway:** Isolated sensor failure never crashes the command system.

### Chapter 08: Fire Suppression (`electrical-fire-ch-08`)
- **Scene Objective:** Contain fire origin and protect adjacent Server Facility 202
- **Expected Duration:** 14s (Ticks 29–31.9) | **Pause Duration:** 0.55s between sentences
- **Camera Cue:** `AutoFollow` — Interior Close-up -> Suppression Action Orbit -> Hold
- **Animation Cue:** firefighters, sprinklers, fire, smoke
- **Lighting Cue:** Orange Fire Flicker Cooling to Cool Steam Mist
- **Sound Cue:** Crackling Flame -> High-Pressure Pump & Steam Hiss
- **Subtitle (2-line max):** `ELECTRICAL ROOM 111` / `90% knockdown. Critical servers protected.`
- **Voice Script:**
  1. Twin hose teams and sprinklers hit the fire together while QNX watches every air tank and heat zone.
  2. Live tracking keeps the rescue airlock clear and protects nearby critical servers.
  3. Heat drops rapidly as ninety percent of the blaze comes under control.
- **Judge Takeaway:** QNX coordinates crews, water, and airlock pressure under peak load.

### Chapter 09: Victim Rescue (`electrical-fire-ch-09`)
- **Scene Objective:** Complete victim extraction, ALS airway care, and hospital transfer
- **Expected Duration:** 14s (Ticks 32–35.9) | **Pause Duration:** 0.60s between sentences
- **Camera Cue:** `IncidentFocus` — Close-up Entry -> Extraction Follow -> Ambulance Handover
- **Animation Cue:** occupants, firefighters, ems
- **Lighting Cue:** Clean Emerald Airlock vs Warm Rescue Bay
- **Sound Cue:** SCBA Breathing Cadence + Stretcher Handover + EMS Ready
- **Subtitle (2-line max):** `ELECTRICAL ROOM 111` / `Victim rescued safely. Zero fatalities.`
- **Voice Script:**
  1. With flames beaten back, Rescue Alpha enters through the clean pressurized stairwell.
  2. QNX guides the team straight to the trapped technician and hands off care to waiting paramedics.
  3. Survivability recovers to ninety-two percent with zero fatalities.
- **Judge Takeaway:** Priority scheduling guarantees Priority-1 rescue never waits.

### Chapter 10: Recovery & Production Restart (`electrical-fire-ch-10`)
- **Scene Objective:** Verify zero hotspots, restore 480V power, and clear facility restart
- **Expected Duration:** 16s (Ticks 36–39) | **Pause Duration:** 0.70s between sentences
- **Camera Cue:** `Isometric` — Pull Back -> Whole-Facility Wide -> Final Settle
- **Animation Cue:** recovery, ventilation, fireCooling
- **Lighting Cue:** Balanced Recovery Daylight + All-Green Ready
- **Sound Cue:** Roof Exhaust Spindown + Black Box Seal Tone
- **Subtitle (2-line max):** `ELECTRICAL ROOM 111` / `Zero hotspots. Audit trail sealed.`
- **Voice Script:**
  1. Our scout robot confirms every hotspot is cool while roof exhaust clears the remaining smoke.
  2. QNX restores safe facility power and seals an unforgeable digital log of every decision.
  3. When every second counted, QNX did not just watch the crisis — it protected every life.
- **Judge Takeaway:** From anomaly to signed audit log, QNX protected every life.

---

## Scenario: Server Room Fire (`server-room-fire`)
- **Category:** Critical IT Infrastructure | **Origin Zone:** Server Facility 202
- **Summary:** Critical IT Infrastructure emergency orchestration scenario originating in Server Facility 202.

### Chapter 01: Normal Factory Operations (`server-room-fire-ch-01`)
- **Scene Objective:** Maintain baseline production & continuous sensor monitoring
- **Expected Duration:** 12s (Ticks 0–1.9) | **Pause Duration:** 0.35s between sentences
- **Camera Cue:** `Isometric` — Wide -> Medium Establishing -> Dolly Sweep
- **Animation Cue:** personnel, agvs, forklifts, robotArms
- **Lighting Cue:** Nominal Daylight + Cool Work Bay Fill
- **Sound Cue:** Subtle Server Hum & Conveyor Cadence
- **Subtitle (2-line max):** `SERVER FACILITY 202` / `Production nominal. QNX safety active.`
- **Voice Script:**
  1. Inside Astraforge AMC-01, robots, forklifts, and crew move in steady rhythm.
  2. Behind the scenes, QNX watches every sensor and power line without ever slowing down.
  3. Even under full production load, life-safety checks stay isolated and protected.
- **Judge Takeaway:** QNX keeps safety checks isolated from heavy factory load.

### Chapter 02: Heat Anomaly Detected (`server-room-fire-ch-02`)
- **Scene Objective:** Isolate localized anomaly at Server Facility 202
- **Expected Duration:** 13s (Ticks 2–3.9) | **Pause Duration:** 0.45s between sentences
- **Camera Cue:** `RoomFocus` — Push -> Room Focus -> Close-up Sensor Lock
- **Animation Cue:** heatMap, sensors
- **Lighting Cue:** Amber Heat Glow + Pulse on Origin Cell
- **Sound Cue:** Subtle Electrical Hum -> Soft Alert Chime
- **Subtitle (2-line max):** `SERVER FACILITY 202` / `Heat spike confirmed. Priority elevated.`
- **Voice Script:**
  1. Inside Server Facility 202, temperatures suddenly climb past normal limits.
  2. Multiple sensors confirm this is no glitch — something is overheating fast.
  3. QNX immediately raises alert priority so the building gains fourteen critical extra seconds.
- **Judge Takeaway:** Early deterministic warning buys 14 extra seconds.

### Chapter 03: Smoke & Gas Detected (`server-room-fire-ch-03`)
- **Scene Objective:** Cross-validate smoke, gas, and thermal signatures
- **Expected Duration:** 13s (Ticks 4–7.9) | **Pause Duration:** 0.45s between sentences
- **Camera Cue:** `IncidentFocus` — Close-up Thermal -> Plume Tracking Orbit
- **Animation Cue:** smoke, gas, sensors
- **Lighting Cue:** Amber Rim + Volumetric Smoke Haze
- **Sound Cue:** Ventilation Hiss + Three-Channel Confirm Chime
- **Subtitle (2-line max):** `SERVER FACILITY 202` / `Smoke and gas verified at 99%.`
- **Voice Script:**
  1. Within moments, optical smoke detectors and gas sensors trip together.
  2. Instead of sounding a blind panic alarm, QNX cross-checks three feeds and hits ninety-nine percent certainty.
  3. It predicts where smoke will travel next and prepares to lock the danger inside one room.
- **Judge Takeaway:** Three-sensor voting prevents costly false alarms.

### Chapter 04: AI Confirms Fire & QNX Takeover (`server-room-fire-ch-04`)
- **Scene Objective:** Activate facility alarm, E-Stop, and QNX deterministic dispatch
- **Expected Duration:** 14s (Ticks 8–13.9) | **Pause Duration:** 0.60s between sentences
- **Camera Cue:** `FloorIsolation` — Reveal -> Floor Isolation Push -> FD-12 Close-up
- **Animation Cue:** alarm, sprinklers, pressurization
- **Lighting Cue:** Emergency Crimson Strobe + Floor 2 Focus Glow
- **Sound Cue:** Control Room Klaxon -> Fire Door Pneumatic Lock
- **Subtitle (2-line max):** `SERVER FACILITY 202` / `QNX seals FD-12. HVAC shutdown active.`
- **Voice Script:**
  1. The emergency is confirmed, and several building systems demand the processor at the exact same instant.
  2. QNX immediately reorganizes execution so every life-critical task runs without delay.
  3. Fire Door FD-12 seals shut, airflow stops, robots halt safely, and clean rescue stairs pressurize.
- **Judge Takeaway:** When tasks collide, QNX guarantees life-critical execution first.

### Chapter 05: Factory Evacuation (`server-room-fire-ch-05`)
- **Scene Objective:** Evacuate all non-emergency personnel to Muster Zone A
- **Expected Duration:** 14s (Ticks 14–21.9) | **Pause Duration:** 0.50s between sentences
- **Camera Cue:** `GuidedTour` — Wide Corridor Tracking -> Muster Reveal
- **Animation Cue:** personnel, fireDoors, muster
- **Lighting Cue:** Green Illuminated Exit Flow vs Dark Smoked Wing
- **Sound Cue:** Footsteps + Crowd Egress Flow + Door Seals
- **Subtitle (2-line max):** `SERVER FACILITY 202` / `Corridor blocked. Green exit paths active.`
- **Voice Script:**
  1. Workers need a clear path out before smoke reaches the main hallways.
  2. Because Corridor B is blocked, QNX lights safe green paths toward Stair-A and saves Stair-B for firefighters.
  3. All ten workers reach the outside assembly zone safely without congestion.
- **Judge Takeaway:** Dynamic rerouting separates escaping staff from firefighters.

### Chapter 06: Fire Department Dispatched (`server-room-fire-ch-06`)
- **Scene Objective:** Stage suppression apparatus, ALS ambulance, and traffic cordon
- **Expected Duration:** 13s (Ticks 22–25.9) | **Pause Duration:** 0.50s between sentences
- **Camera Cue:** `VehicleFollow` — Exterior Wide -> Vehicle Tracking -> South Apron Hold
- **Animation Cue:** vehicles, police, ems
- **Lighting Cue:** Red/Blue Apparatus Beacons on South Apron
- **Sound Cue:** Approaching Fire Engine + Distance-Scaled Siren
- **Subtitle (2-line max):** `SERVER FACILITY 202` / `Fire and EMS staged. Ingress clear.`
- **Voice Script:**
  1. Fire engines, paramedics, and police arrive on the south apron within moments.
  2. Before stepping inside, commanders see the exact fire room, hazard class, and trapped worker.
  3. Police clear the gate lane so responders move in fast with zero guesswork.
- **Judge Takeaway:** Responders arrive knowing exact room, hazard, and victim spot.

### Chapter 07: Robot Reconnaissance (`server-room-fire-ch-07`)
- **Scene Objective:** Maintain live thermal mapping despite GAS-201 sensor degradation
- **Expected Duration:** 14s (Ticks 26–28.9) | **Pause Duration:** 0.45s between sentences
- **Camera Cue:** `MissionFocus` — Follow Scout Robot -> Stair-B Bypass Reveal
- **Animation Cue:** robotScout, routes, aiTrace
- **Lighting Cue:** Thermal Overlay Contrast + Fault Beacon Amber
- **Sound Cue:** Radio Telemetry Chirp + Robot Tread Servo
- **Subtitle (2-line max):** `SERVER FACILITY 202` / `Fault isolated. Scout guides safe bypass.`
- **Voice Script:**
  1. Rising heat knocks out a corridor gas sensor — a fault that could blind an ordinary system.
  2. QNX isolates that failed sensor cleanly while our scout robot streams live thermal vision ahead.
  3. QNX guides crews through the clean stairwell bypass, saving thirty-eight precious seconds.
- **Judge Takeaway:** Isolated sensor failure never crashes the command system.

### Chapter 08: Fire Suppression (`server-room-fire-ch-08`)
- **Scene Objective:** Contain fire origin and protect adjacent Server Facility 202
- **Expected Duration:** 14s (Ticks 29–31.9) | **Pause Duration:** 0.55s between sentences
- **Camera Cue:** `AutoFollow` — Interior Close-up -> Suppression Action Orbit -> Hold
- **Animation Cue:** firefighters, sprinklers, fire, smoke
- **Lighting Cue:** Orange Fire Flicker Cooling to Cool Steam Mist
- **Sound Cue:** Crackling Flame -> High-Pressure Pump & Steam Hiss
- **Subtitle (2-line max):** `SERVER FACILITY 202` / `90% knockdown. Critical servers protected.`
- **Voice Script:**
  1. Twin hose teams and sprinklers hit the fire together while QNX watches every air tank and heat zone.
  2. Live tracking keeps the rescue airlock clear and protects nearby critical servers.
  3. Heat drops rapidly as ninety percent of the blaze comes under control.
- **Judge Takeaway:** QNX coordinates crews, water, and airlock pressure under peak load.

### Chapter 09: Victim Rescue (`server-room-fire-ch-09`)
- **Scene Objective:** Complete victim extraction, ALS airway care, and hospital transfer
- **Expected Duration:** 14s (Ticks 32–35.9) | **Pause Duration:** 0.60s between sentences
- **Camera Cue:** `IncidentFocus` — Close-up Entry -> Extraction Follow -> Ambulance Handover
- **Animation Cue:** occupants, firefighters, ems
- **Lighting Cue:** Clean Emerald Airlock vs Warm Rescue Bay
- **Sound Cue:** SCBA Breathing Cadence + Stretcher Handover + EMS Ready
- **Subtitle (2-line max):** `SERVER FACILITY 202` / `Victim rescued safely. Zero fatalities.`
- **Voice Script:**
  1. With flames beaten back, Rescue Alpha enters through the clean pressurized stairwell.
  2. QNX guides the team straight to the trapped technician and hands off care to waiting paramedics.
  3. Survivability recovers to ninety-two percent with zero fatalities.
- **Judge Takeaway:** Priority scheduling guarantees Priority-1 rescue never waits.

### Chapter 10: Recovery & Production Restart (`server-room-fire-ch-10`)
- **Scene Objective:** Verify zero hotspots, restore 480V power, and clear facility restart
- **Expected Duration:** 16s (Ticks 36–39) | **Pause Duration:** 0.70s between sentences
- **Camera Cue:** `Isometric` — Pull Back -> Whole-Facility Wide -> Final Settle
- **Animation Cue:** recovery, ventilation, fireCooling
- **Lighting Cue:** Balanced Recovery Daylight + All-Green Ready
- **Sound Cue:** Roof Exhaust Spindown + Black Box Seal Tone
- **Subtitle (2-line max):** `SERVER FACILITY 202` / `Zero hotspots. Audit trail sealed.`
- **Voice Script:**
  1. Our scout robot confirms every hotspot is cool while roof exhaust clears the remaining smoke.
  2. QNX restores safe facility power and seals an unforgeable digital log of every decision.
  3. When every second counted, QNX did not just watch the crisis — it protected every life.
- **Judge Takeaway:** From anomaly to signed audit log, QNX protected every life.

---

## Scenario: Warehouse Fire (`warehouse-fire`)
- **Category:** High-Rack Storage | **Origin Zone:** Warehouse & Receiving
- **Summary:** High-Rack Storage emergency orchestration scenario originating in Warehouse & Receiving.

### Chapter 01: Normal Factory Operations (`warehouse-fire-ch-01`)
- **Scene Objective:** Maintain baseline production & continuous sensor monitoring
- **Expected Duration:** 12s (Ticks 0–1.9) | **Pause Duration:** 0.35s between sentences
- **Camera Cue:** `Isometric` — Wide -> Medium Establishing -> Dolly Sweep
- **Animation Cue:** personnel, agvs, forklifts, robotArms
- **Lighting Cue:** Nominal Daylight + Cool Work Bay Fill
- **Sound Cue:** Subtle Server Hum & Conveyor Cadence
- **Subtitle (2-line max):** `WAREHOUSE & RECEIVING` / `Production nominal. QNX safety active.`
- **Voice Script:**
  1. Inside Astraforge AMC-01, robots, forklifts, and crew move in steady rhythm.
  2. Behind the scenes, QNX watches every sensor and power line without ever slowing down.
  3. Even under full production load, life-safety checks stay isolated and protected.
- **Judge Takeaway:** QNX keeps safety checks isolated from heavy factory load.

### Chapter 02: Heat Anomaly Detected (`warehouse-fire-ch-02`)
- **Scene Objective:** Isolate localized anomaly at Warehouse & Receiving
- **Expected Duration:** 13s (Ticks 2–3.9) | **Pause Duration:** 0.45s between sentences
- **Camera Cue:** `RoomFocus` — Push -> Room Focus -> Close-up Sensor Lock
- **Animation Cue:** heatMap, sensors
- **Lighting Cue:** Amber Heat Glow + Pulse on Origin Cell
- **Sound Cue:** Subtle Electrical Hum -> Soft Alert Chime
- **Subtitle (2-line max):** `WAREHOUSE & RECEIVING` / `Heat spike confirmed. Priority elevated.`
- **Voice Script:**
  1. Inside Warehouse & Receiving, temperatures suddenly climb past normal limits.
  2. Multiple sensors confirm this is no glitch — something is overheating fast.
  3. QNX immediately raises alert priority so the building gains fourteen critical extra seconds.
- **Judge Takeaway:** Early deterministic warning buys 14 extra seconds.

### Chapter 03: Smoke & Gas Detected (`warehouse-fire-ch-03`)
- **Scene Objective:** Cross-validate smoke, gas, and thermal signatures
- **Expected Duration:** 13s (Ticks 4–7.9) | **Pause Duration:** 0.45s between sentences
- **Camera Cue:** `IncidentFocus` — Close-up Thermal -> Plume Tracking Orbit
- **Animation Cue:** smoke, gas, sensors
- **Lighting Cue:** Amber Rim + Volumetric Smoke Haze
- **Sound Cue:** Ventilation Hiss + Three-Channel Confirm Chime
- **Subtitle (2-line max):** `WAREHOUSE & RECEIVING` / `Smoke and gas verified at 99%.`
- **Voice Script:**
  1. Within moments, optical smoke detectors and gas sensors trip together.
  2. Instead of sounding a blind panic alarm, QNX cross-checks three feeds and hits ninety-nine percent certainty.
  3. It predicts where smoke will travel next and prepares to lock the danger inside one room.
- **Judge Takeaway:** Three-sensor voting prevents costly false alarms.

### Chapter 04: AI Confirms Fire & QNX Takeover (`warehouse-fire-ch-04`)
- **Scene Objective:** Activate facility alarm, E-Stop, and QNX deterministic dispatch
- **Expected Duration:** 14s (Ticks 8–13.9) | **Pause Duration:** 0.60s between sentences
- **Camera Cue:** `FloorIsolation` — Reveal -> Floor Isolation Push -> FD-12 Close-up
- **Animation Cue:** alarm, sprinklers, pressurization
- **Lighting Cue:** Emergency Crimson Strobe + Floor 2 Focus Glow
- **Sound Cue:** Control Room Klaxon -> Fire Door Pneumatic Lock
- **Subtitle (2-line max):** `WAREHOUSE & RECEIVING` / `QNX seals FD-12. HVAC shutdown active.`
- **Voice Script:**
  1. The emergency is confirmed, and several building systems demand the processor at the exact same instant.
  2. QNX immediately reorganizes execution so every life-critical task runs without delay.
  3. Fire Door FD-12 seals shut, airflow stops, robots halt safely, and clean rescue stairs pressurize.
- **Judge Takeaway:** When tasks collide, QNX guarantees life-critical execution first.

### Chapter 05: Factory Evacuation (`warehouse-fire-ch-05`)
- **Scene Objective:** Evacuate all non-emergency personnel to Muster Zone A
- **Expected Duration:** 14s (Ticks 14–21.9) | **Pause Duration:** 0.50s between sentences
- **Camera Cue:** `GuidedTour` — Wide Corridor Tracking -> Muster Reveal
- **Animation Cue:** personnel, fireDoors, muster
- **Lighting Cue:** Green Illuminated Exit Flow vs Dark Smoked Wing
- **Sound Cue:** Footsteps + Crowd Egress Flow + Door Seals
- **Subtitle (2-line max):** `WAREHOUSE & RECEIVING` / `Corridor blocked. Green exit paths active.`
- **Voice Script:**
  1. Workers need a clear path out before smoke reaches the main hallways.
  2. Because Corridor B is blocked, QNX lights safe green paths toward Stair-A and saves Stair-B for firefighters.
  3. All ten workers reach the outside assembly zone safely without congestion.
- **Judge Takeaway:** Dynamic rerouting separates escaping staff from firefighters.

### Chapter 06: Fire Department Dispatched (`warehouse-fire-ch-06`)
- **Scene Objective:** Stage suppression apparatus, ALS ambulance, and traffic cordon
- **Expected Duration:** 13s (Ticks 22–25.9) | **Pause Duration:** 0.50s between sentences
- **Camera Cue:** `VehicleFollow` — Exterior Wide -> Vehicle Tracking -> South Apron Hold
- **Animation Cue:** vehicles, police, ems
- **Lighting Cue:** Red/Blue Apparatus Beacons on South Apron
- **Sound Cue:** Approaching Fire Engine + Distance-Scaled Siren
- **Subtitle (2-line max):** `WAREHOUSE & RECEIVING` / `Fire and EMS staged. Ingress clear.`
- **Voice Script:**
  1. Fire engines, paramedics, and police arrive on the south apron within moments.
  2. Before stepping inside, commanders see the exact fire room, hazard class, and trapped worker.
  3. Police clear the gate lane so responders move in fast with zero guesswork.
- **Judge Takeaway:** Responders arrive knowing exact room, hazard, and victim spot.

### Chapter 07: Robot Reconnaissance (`warehouse-fire-ch-07`)
- **Scene Objective:** Maintain live thermal mapping despite GAS-201 sensor degradation
- **Expected Duration:** 14s (Ticks 26–28.9) | **Pause Duration:** 0.45s between sentences
- **Camera Cue:** `MissionFocus` — Follow Scout Robot -> Stair-B Bypass Reveal
- **Animation Cue:** robotScout, routes, aiTrace
- **Lighting Cue:** Thermal Overlay Contrast + Fault Beacon Amber
- **Sound Cue:** Radio Telemetry Chirp + Robot Tread Servo
- **Subtitle (2-line max):** `WAREHOUSE & RECEIVING` / `Fault isolated. Scout guides safe bypass.`
- **Voice Script:**
  1. Rising heat knocks out a corridor gas sensor — a fault that could blind an ordinary system.
  2. QNX isolates that failed sensor cleanly while our scout robot streams live thermal vision ahead.
  3. QNX guides crews through the clean stairwell bypass, saving thirty-eight precious seconds.
- **Judge Takeaway:** Isolated sensor failure never crashes the command system.

### Chapter 08: Fire Suppression (`warehouse-fire-ch-08`)
- **Scene Objective:** Contain fire origin and protect adjacent Server Facility 202
- **Expected Duration:** 14s (Ticks 29–31.9) | **Pause Duration:** 0.55s between sentences
- **Camera Cue:** `AutoFollow` — Interior Close-up -> Suppression Action Orbit -> Hold
- **Animation Cue:** firefighters, sprinklers, fire, smoke
- **Lighting Cue:** Orange Fire Flicker Cooling to Cool Steam Mist
- **Sound Cue:** Crackling Flame -> High-Pressure Pump & Steam Hiss
- **Subtitle (2-line max):** `WAREHOUSE & RECEIVING` / `90% knockdown. Critical servers protected.`
- **Voice Script:**
  1. Twin hose teams and sprinklers hit the fire together while QNX watches every air tank and heat zone.
  2. Live tracking keeps the rescue airlock clear and protects nearby critical servers.
  3. Heat drops rapidly as ninety percent of the blaze comes under control.
- **Judge Takeaway:** QNX coordinates crews, water, and airlock pressure under peak load.

### Chapter 09: Victim Rescue (`warehouse-fire-ch-09`)
- **Scene Objective:** Complete victim extraction, ALS airway care, and hospital transfer
- **Expected Duration:** 14s (Ticks 32–35.9) | **Pause Duration:** 0.60s between sentences
- **Camera Cue:** `IncidentFocus` — Close-up Entry -> Extraction Follow -> Ambulance Handover
- **Animation Cue:** occupants, firefighters, ems
- **Lighting Cue:** Clean Emerald Airlock vs Warm Rescue Bay
- **Sound Cue:** SCBA Breathing Cadence + Stretcher Handover + EMS Ready
- **Subtitle (2-line max):** `WAREHOUSE & RECEIVING` / `Victim rescued safely. Zero fatalities.`
- **Voice Script:**
  1. With flames beaten back, Rescue Alpha enters through the clean pressurized stairwell.
  2. QNX guides the team straight to the trapped technician and hands off care to waiting paramedics.
  3. Survivability recovers to ninety-two percent with zero fatalities.
- **Judge Takeaway:** Priority scheduling guarantees Priority-1 rescue never waits.

### Chapter 10: Recovery & Production Restart (`warehouse-fire-ch-10`)
- **Scene Objective:** Verify zero hotspots, restore 480V power, and clear facility restart
- **Expected Duration:** 16s (Ticks 36–39) | **Pause Duration:** 0.70s between sentences
- **Camera Cue:** `Isometric` — Pull Back -> Whole-Facility Wide -> Final Settle
- **Animation Cue:** recovery, ventilation, fireCooling
- **Lighting Cue:** Balanced Recovery Daylight + All-Green Ready
- **Sound Cue:** Roof Exhaust Spindown + Black Box Seal Tone
- **Subtitle (2-line max):** `WAREHOUSE & RECEIVING` / `Zero hotspots. Audit trail sealed.`
- **Voice Script:**
  1. Our scout robot confirms every hotspot is cool while roof exhaust clears the remaining smoke.
  2. QNX restores safe facility power and seals an unforgeable digital log of every decision.
  3. When every second counted, QNX did not just watch the crisis — it protected every life.
- **Judge Takeaway:** From anomaly to signed audit log, QNX protected every life.

---

## Scenario: Robot Collision (`robot-collision`)
- **Category:** Autonomous Cell Fault | **Origin Zone:** Robotics Cell Line A
- **Summary:** Autonomous Cell Fault emergency orchestration scenario originating in Robotics Cell Line A.

### Chapter 01: Normal Factory Operations (`robot-collision-ch-01`)
- **Scene Objective:** Maintain baseline production & continuous sensor monitoring
- **Expected Duration:** 12s (Ticks 0–1.9) | **Pause Duration:** 0.35s between sentences
- **Camera Cue:** `Isometric` — Wide -> Medium Establishing -> Dolly Sweep
- **Animation Cue:** personnel, agvs, forklifts, robotArms
- **Lighting Cue:** Nominal Daylight + Cool Work Bay Fill
- **Sound Cue:** Subtle Server Hum & Conveyor Cadence
- **Subtitle (2-line max):** `ROBOTICS CELL LINE A` / `Production nominal. QNX safety active.`
- **Voice Script:**
  1. Inside Astraforge AMC-01, robots, forklifts, and crew move in steady rhythm.
  2. Behind the scenes, QNX watches every sensor and power line without ever slowing down.
  3. Even under full production load, life-safety checks stay isolated and protected.
- **Judge Takeaway:** QNX keeps safety checks isolated from heavy factory load.

### Chapter 02: Heat Anomaly Detected (`robot-collision-ch-02`)
- **Scene Objective:** Isolate localized anomaly at Robotics Cell Line A
- **Expected Duration:** 13s (Ticks 2–3.9) | **Pause Duration:** 0.45s between sentences
- **Camera Cue:** `RoomFocus` — Push -> Room Focus -> Close-up Sensor Lock
- **Animation Cue:** heatMap, sensors
- **Lighting Cue:** Amber Heat Glow + Pulse on Origin Cell
- **Sound Cue:** Subtle Electrical Hum -> Soft Alert Chime
- **Subtitle (2-line max):** `ROBOTICS CELL LINE A` / `Heat spike confirmed. Priority elevated.`
- **Voice Script:**
  1. Inside Robotics Cell Line A, temperatures suddenly climb past normal limits.
  2. Multiple sensors confirm this is no glitch — something is overheating fast.
  3. QNX immediately raises alert priority so the building gains fourteen critical extra seconds.
- **Judge Takeaway:** Early deterministic warning buys 14 extra seconds.

### Chapter 03: Smoke & Gas Detected (`robot-collision-ch-03`)
- **Scene Objective:** Cross-validate smoke, gas, and thermal signatures
- **Expected Duration:** 13s (Ticks 4–7.9) | **Pause Duration:** 0.45s between sentences
- **Camera Cue:** `IncidentFocus` — Close-up Thermal -> Plume Tracking Orbit
- **Animation Cue:** smoke, gas, sensors
- **Lighting Cue:** Amber Rim + Volumetric Smoke Haze
- **Sound Cue:** Ventilation Hiss + Three-Channel Confirm Chime
- **Subtitle (2-line max):** `ROBOTICS CELL LINE A` / `Smoke and gas verified at 99%.`
- **Voice Script:**
  1. Within moments, optical smoke detectors and gas sensors trip together.
  2. Instead of sounding a blind panic alarm, QNX cross-checks three feeds and hits ninety-nine percent certainty.
  3. It predicts where smoke will travel next and prepares to lock the danger inside one room.
- **Judge Takeaway:** Three-sensor voting prevents costly false alarms.

### Chapter 04: AI Confirms Fire & QNX Takeover (`robot-collision-ch-04`)
- **Scene Objective:** Activate facility alarm, E-Stop, and QNX deterministic dispatch
- **Expected Duration:** 14s (Ticks 8–13.9) | **Pause Duration:** 0.60s between sentences
- **Camera Cue:** `FloorIsolation` — Reveal -> Floor Isolation Push -> FD-12 Close-up
- **Animation Cue:** alarm, sprinklers, pressurization
- **Lighting Cue:** Emergency Crimson Strobe + Floor 2 Focus Glow
- **Sound Cue:** Control Room Klaxon -> Fire Door Pneumatic Lock
- **Subtitle (2-line max):** `ROBOTICS CELL LINE A` / `QNX seals FD-12. HVAC shutdown active.`
- **Voice Script:**
  1. The emergency is confirmed, and several building systems demand the processor at the exact same instant.
  2. QNX immediately reorganizes execution so every life-critical task runs without delay.
  3. Fire Door FD-12 seals shut, airflow stops, robots halt safely, and clean rescue stairs pressurize.
- **Judge Takeaway:** When tasks collide, QNX guarantees life-critical execution first.

### Chapter 05: Factory Evacuation (`robot-collision-ch-05`)
- **Scene Objective:** Evacuate all non-emergency personnel to Muster Zone A
- **Expected Duration:** 14s (Ticks 14–21.9) | **Pause Duration:** 0.50s between sentences
- **Camera Cue:** `GuidedTour` — Wide Corridor Tracking -> Muster Reveal
- **Animation Cue:** personnel, fireDoors, muster
- **Lighting Cue:** Green Illuminated Exit Flow vs Dark Smoked Wing
- **Sound Cue:** Footsteps + Crowd Egress Flow + Door Seals
- **Subtitle (2-line max):** `ROBOTICS CELL LINE A` / `Corridor blocked. Green exit paths active.`
- **Voice Script:**
  1. Workers need a clear path out before smoke reaches the main hallways.
  2. Because Corridor B is blocked, QNX lights safe green paths toward Stair-A and saves Stair-B for firefighters.
  3. All ten workers reach the outside assembly zone safely without congestion.
- **Judge Takeaway:** Dynamic rerouting separates escaping staff from firefighters.

### Chapter 06: Fire Department Dispatched (`robot-collision-ch-06`)
- **Scene Objective:** Stage suppression apparatus, ALS ambulance, and traffic cordon
- **Expected Duration:** 13s (Ticks 22–25.9) | **Pause Duration:** 0.50s between sentences
- **Camera Cue:** `VehicleFollow` — Exterior Wide -> Vehicle Tracking -> South Apron Hold
- **Animation Cue:** vehicles, police, ems
- **Lighting Cue:** Red/Blue Apparatus Beacons on South Apron
- **Sound Cue:** Approaching Fire Engine + Distance-Scaled Siren
- **Subtitle (2-line max):** `ROBOTICS CELL LINE A` / `Fire and EMS staged. Ingress clear.`
- **Voice Script:**
  1. Fire engines, paramedics, and police arrive on the south apron within moments.
  2. Before stepping inside, commanders see the exact fire room, hazard class, and trapped worker.
  3. Police clear the gate lane so responders move in fast with zero guesswork.
- **Judge Takeaway:** Responders arrive knowing exact room, hazard, and victim spot.

### Chapter 07: Robot Reconnaissance (`robot-collision-ch-07`)
- **Scene Objective:** Maintain live thermal mapping despite GAS-201 sensor degradation
- **Expected Duration:** 14s (Ticks 26–28.9) | **Pause Duration:** 0.45s between sentences
- **Camera Cue:** `MissionFocus` — Follow Scout Robot -> Stair-B Bypass Reveal
- **Animation Cue:** robotScout, routes, aiTrace
- **Lighting Cue:** Thermal Overlay Contrast + Fault Beacon Amber
- **Sound Cue:** Radio Telemetry Chirp + Robot Tread Servo
- **Subtitle (2-line max):** `ROBOTICS CELL LINE A` / `Fault isolated. Scout guides safe bypass.`
- **Voice Script:**
  1. Rising heat knocks out a corridor gas sensor — a fault that could blind an ordinary system.
  2. QNX isolates that failed sensor cleanly while our scout robot streams live thermal vision ahead.
  3. QNX guides crews through the clean stairwell bypass, saving thirty-eight precious seconds.
- **Judge Takeaway:** Isolated sensor failure never crashes the command system.

### Chapter 08: Fire Suppression (`robot-collision-ch-08`)
- **Scene Objective:** Contain fire origin and protect adjacent Server Facility 202
- **Expected Duration:** 14s (Ticks 29–31.9) | **Pause Duration:** 0.55s between sentences
- **Camera Cue:** `AutoFollow` — Interior Close-up -> Suppression Action Orbit -> Hold
- **Animation Cue:** firefighters, sprinklers, fire, smoke
- **Lighting Cue:** Orange Fire Flicker Cooling to Cool Steam Mist
- **Sound Cue:** Crackling Flame -> High-Pressure Pump & Steam Hiss
- **Subtitle (2-line max):** `ROBOTICS CELL LINE A` / `90% knockdown. Critical servers protected.`
- **Voice Script:**
  1. Twin hose teams and sprinklers hit the fire together while QNX watches every air tank and heat zone.
  2. Live tracking keeps the rescue airlock clear and protects nearby critical servers.
  3. Heat drops rapidly as ninety percent of the blaze comes under control.
- **Judge Takeaway:** QNX coordinates crews, water, and airlock pressure under peak load.

### Chapter 09: Victim Rescue (`robot-collision-ch-09`)
- **Scene Objective:** Complete victim extraction, ALS airway care, and hospital transfer
- **Expected Duration:** 14s (Ticks 32–35.9) | **Pause Duration:** 0.60s between sentences
- **Camera Cue:** `IncidentFocus` — Close-up Entry -> Extraction Follow -> Ambulance Handover
- **Animation Cue:** occupants, firefighters, ems
- **Lighting Cue:** Clean Emerald Airlock vs Warm Rescue Bay
- **Sound Cue:** SCBA Breathing Cadence + Stretcher Handover + EMS Ready
- **Subtitle (2-line max):** `ROBOTICS CELL LINE A` / `Victim rescued safely. Zero fatalities.`
- **Voice Script:**
  1. With flames beaten back, Rescue Alpha enters through the clean pressurized stairwell.
  2. QNX guides the team straight to the trapped technician and hands off care to waiting paramedics.
  3. Survivability recovers to ninety-two percent with zero fatalities.
- **Judge Takeaway:** Priority scheduling guarantees Priority-1 rescue never waits.

### Chapter 10: Recovery & Production Restart (`robot-collision-ch-10`)
- **Scene Objective:** Verify zero hotspots, restore 480V power, and clear facility restart
- **Expected Duration:** 16s (Ticks 36–39) | **Pause Duration:** 0.70s between sentences
- **Camera Cue:** `Isometric` — Pull Back -> Whole-Facility Wide -> Final Settle
- **Animation Cue:** recovery, ventilation, fireCooling
- **Lighting Cue:** Balanced Recovery Daylight + All-Green Ready
- **Sound Cue:** Roof Exhaust Spindown + Black Box Seal Tone
- **Subtitle (2-line max):** `ROBOTICS CELL LINE A` / `Zero hotspots. Audit trail sealed.`
- **Voice Script:**
  1. Our scout robot confirms every hotspot is cool while roof exhaust clears the remaining smoke.
  2. QNX restores safe facility power and seals an unforgeable digital log of every decision.
  3. When every second counted, QNX did not just watch the crisis — it protected every life.
- **Judge Takeaway:** From anomaly to signed audit log, QNX protected every life.

---

## Scenario: Explosion (`explosion`)
- **Category:** Overpressure Event | **Origin Zone:** Thermal Testing Bay 201
- **Summary:** Overpressure Event emergency orchestration scenario originating in Thermal Testing Bay 201.

### Chapter 01: Normal Factory Operations (`explosion-ch-01`)
- **Scene Objective:** Maintain baseline production & continuous sensor monitoring
- **Expected Duration:** 12s (Ticks 0–1.9) | **Pause Duration:** 0.35s between sentences
- **Camera Cue:** `Isometric` — Wide -> Medium Establishing -> Dolly Sweep
- **Animation Cue:** personnel, agvs, forklifts, robotArms
- **Lighting Cue:** Nominal Daylight + Cool Work Bay Fill
- **Sound Cue:** Subtle Server Hum & Conveyor Cadence
- **Subtitle (2-line max):** `THERMAL TESTING BAY 201` / `Production nominal. QNX safety active.`
- **Voice Script:**
  1. Inside Astraforge AMC-01, robots, forklifts, and crew move in steady rhythm.
  2. Behind the scenes, QNX watches every sensor and power line without ever slowing down.
  3. Even under full production load, life-safety checks stay isolated and protected.
- **Judge Takeaway:** QNX keeps safety checks isolated from heavy factory load.

### Chapter 02: Heat Anomaly Detected (`explosion-ch-02`)
- **Scene Objective:** Isolate localized anomaly at Thermal Testing Bay 201
- **Expected Duration:** 13s (Ticks 2–3.9) | **Pause Duration:** 0.45s between sentences
- **Camera Cue:** `RoomFocus` — Push -> Room Focus -> Close-up Sensor Lock
- **Animation Cue:** heatMap, sensors
- **Lighting Cue:** Amber Heat Glow + Pulse on Origin Cell
- **Sound Cue:** Subtle Electrical Hum -> Soft Alert Chime
- **Subtitle (2-line max):** `THERMAL TESTING BAY 201` / `Heat spike confirmed. Priority elevated.`
- **Voice Script:**
  1. Inside Thermal Testing Bay 201, temperatures suddenly climb past normal limits.
  2. Multiple sensors confirm this is no glitch — something is overheating fast.
  3. QNX immediately raises alert priority so the building gains fourteen critical extra seconds.
- **Judge Takeaway:** Early deterministic warning buys 14 extra seconds.

### Chapter 03: Smoke & Gas Detected (`explosion-ch-03`)
- **Scene Objective:** Cross-validate smoke, gas, and thermal signatures
- **Expected Duration:** 13s (Ticks 4–7.9) | **Pause Duration:** 0.45s between sentences
- **Camera Cue:** `IncidentFocus` — Close-up Thermal -> Plume Tracking Orbit
- **Animation Cue:** smoke, gas, sensors
- **Lighting Cue:** Amber Rim + Volumetric Smoke Haze
- **Sound Cue:** Ventilation Hiss + Three-Channel Confirm Chime
- **Subtitle (2-line max):** `THERMAL TESTING BAY 201` / `Smoke and gas verified at 99%.`
- **Voice Script:**
  1. Within moments, optical smoke detectors and gas sensors trip together.
  2. Instead of sounding a blind panic alarm, QNX cross-checks three feeds and hits ninety-nine percent certainty.
  3. It predicts where smoke will travel next and prepares to lock the danger inside one room.
- **Judge Takeaway:** Three-sensor voting prevents costly false alarms.

### Chapter 04: AI Confirms Fire & QNX Takeover (`explosion-ch-04`)
- **Scene Objective:** Activate facility alarm, E-Stop, and QNX deterministic dispatch
- **Expected Duration:** 14s (Ticks 8–13.9) | **Pause Duration:** 0.60s between sentences
- **Camera Cue:** `FloorIsolation` — Reveal -> Floor Isolation Push -> FD-12 Close-up
- **Animation Cue:** alarm, sprinklers, pressurization
- **Lighting Cue:** Emergency Crimson Strobe + Floor 2 Focus Glow
- **Sound Cue:** Control Room Klaxon -> Fire Door Pneumatic Lock
- **Subtitle (2-line max):** `THERMAL TESTING BAY 201` / `QNX seals FD-12. HVAC shutdown active.`
- **Voice Script:**
  1. The emergency is confirmed, and several building systems demand the processor at the exact same instant.
  2. QNX immediately reorganizes execution so every life-critical task runs without delay.
  3. Fire Door FD-12 seals shut, airflow stops, robots halt safely, and clean rescue stairs pressurize.
- **Judge Takeaway:** When tasks collide, QNX guarantees life-critical execution first.

### Chapter 05: Factory Evacuation (`explosion-ch-05`)
- **Scene Objective:** Evacuate all non-emergency personnel to Muster Zone A
- **Expected Duration:** 14s (Ticks 14–21.9) | **Pause Duration:** 0.50s between sentences
- **Camera Cue:** `GuidedTour` — Wide Corridor Tracking -> Muster Reveal
- **Animation Cue:** personnel, fireDoors, muster
- **Lighting Cue:** Green Illuminated Exit Flow vs Dark Smoked Wing
- **Sound Cue:** Footsteps + Crowd Egress Flow + Door Seals
- **Subtitle (2-line max):** `THERMAL TESTING BAY 201` / `Corridor blocked. Green exit paths active.`
- **Voice Script:**
  1. Workers need a clear path out before smoke reaches the main hallways.
  2. Because Corridor B is blocked, QNX lights safe green paths toward Stair-A and saves Stair-B for firefighters.
  3. All ten workers reach the outside assembly zone safely without congestion.
- **Judge Takeaway:** Dynamic rerouting separates escaping staff from firefighters.

### Chapter 06: Fire Department Dispatched (`explosion-ch-06`)
- **Scene Objective:** Stage suppression apparatus, ALS ambulance, and traffic cordon
- **Expected Duration:** 13s (Ticks 22–25.9) | **Pause Duration:** 0.50s between sentences
- **Camera Cue:** `VehicleFollow` — Exterior Wide -> Vehicle Tracking -> South Apron Hold
- **Animation Cue:** vehicles, police, ems
- **Lighting Cue:** Red/Blue Apparatus Beacons on South Apron
- **Sound Cue:** Approaching Fire Engine + Distance-Scaled Siren
- **Subtitle (2-line max):** `THERMAL TESTING BAY 201` / `Fire and EMS staged. Ingress clear.`
- **Voice Script:**
  1. Fire engines, paramedics, and police arrive on the south apron within moments.
  2. Before stepping inside, commanders see the exact fire room, hazard class, and trapped worker.
  3. Police clear the gate lane so responders move in fast with zero guesswork.
- **Judge Takeaway:** Responders arrive knowing exact room, hazard, and victim spot.

### Chapter 07: Robot Reconnaissance (`explosion-ch-07`)
- **Scene Objective:** Maintain live thermal mapping despite GAS-201 sensor degradation
- **Expected Duration:** 14s (Ticks 26–28.9) | **Pause Duration:** 0.45s between sentences
- **Camera Cue:** `MissionFocus` — Follow Scout Robot -> Stair-B Bypass Reveal
- **Animation Cue:** robotScout, routes, aiTrace
- **Lighting Cue:** Thermal Overlay Contrast + Fault Beacon Amber
- **Sound Cue:** Radio Telemetry Chirp + Robot Tread Servo
- **Subtitle (2-line max):** `THERMAL TESTING BAY 201` / `Fault isolated. Scout guides safe bypass.`
- **Voice Script:**
  1. Rising heat knocks out a corridor gas sensor — a fault that could blind an ordinary system.
  2. QNX isolates that failed sensor cleanly while our scout robot streams live thermal vision ahead.
  3. QNX guides crews through the clean stairwell bypass, saving thirty-eight precious seconds.
- **Judge Takeaway:** Isolated sensor failure never crashes the command system.

### Chapter 08: Fire Suppression (`explosion-ch-08`)
- **Scene Objective:** Contain fire origin and protect adjacent Server Facility 202
- **Expected Duration:** 14s (Ticks 29–31.9) | **Pause Duration:** 0.55s between sentences
- **Camera Cue:** `AutoFollow` — Interior Close-up -> Suppression Action Orbit -> Hold
- **Animation Cue:** firefighters, sprinklers, fire, smoke
- **Lighting Cue:** Orange Fire Flicker Cooling to Cool Steam Mist
- **Sound Cue:** Crackling Flame -> High-Pressure Pump & Steam Hiss
- **Subtitle (2-line max):** `THERMAL TESTING BAY 201` / `90% knockdown. Critical servers protected.`
- **Voice Script:**
  1. Twin hose teams and sprinklers hit the fire together while QNX watches every air tank and heat zone.
  2. Live tracking keeps the rescue airlock clear and protects nearby critical servers.
  3. Heat drops rapidly as ninety percent of the blaze comes under control.
- **Judge Takeaway:** QNX coordinates crews, water, and airlock pressure under peak load.

### Chapter 09: Victim Rescue (`explosion-ch-09`)
- **Scene Objective:** Complete victim extraction, ALS airway care, and hospital transfer
- **Expected Duration:** 14s (Ticks 32–35.9) | **Pause Duration:** 0.60s between sentences
- **Camera Cue:** `IncidentFocus` — Close-up Entry -> Extraction Follow -> Ambulance Handover
- **Animation Cue:** occupants, firefighters, ems
- **Lighting Cue:** Clean Emerald Airlock vs Warm Rescue Bay
- **Sound Cue:** SCBA Breathing Cadence + Stretcher Handover + EMS Ready
- **Subtitle (2-line max):** `THERMAL TESTING BAY 201` / `Victim rescued safely. Zero fatalities.`
- **Voice Script:**
  1. With flames beaten back, Rescue Alpha enters through the clean pressurized stairwell.
  2. QNX guides the team straight to the trapped technician and hands off care to waiting paramedics.
  3. Survivability recovers to ninety-two percent with zero fatalities.
- **Judge Takeaway:** Priority scheduling guarantees Priority-1 rescue never waits.

### Chapter 10: Recovery & Production Restart (`explosion-ch-10`)
- **Scene Objective:** Verify zero hotspots, restore 480V power, and clear facility restart
- **Expected Duration:** 16s (Ticks 36–39) | **Pause Duration:** 0.70s between sentences
- **Camera Cue:** `Isometric` — Pull Back -> Whole-Facility Wide -> Final Settle
- **Animation Cue:** recovery, ventilation, fireCooling
- **Lighting Cue:** Balanced Recovery Daylight + All-Green Ready
- **Sound Cue:** Roof Exhaust Spindown + Black Box Seal Tone
- **Subtitle (2-line max):** `THERMAL TESTING BAY 201` / `Zero hotspots. Audit trail sealed.`
- **Voice Script:**
  1. Our scout robot confirms every hotspot is cool while roof exhaust clears the remaining smoke.
  2. QNX restores safe facility power and seals an unforgeable digital log of every decision.
  3. When every second counted, QNX did not just watch the crisis — it protected every life.
- **Judge Takeaway:** From anomaly to signed audit log, QNX protected every life.

---

## Scenario: Gas Leak (`gas-leak`)
- **Category:** Toxic Plume | **Origin Zone:** Synthesis Lab 305
- **Summary:** Toxic Plume emergency orchestration scenario originating in Synthesis Lab 305.

### Chapter 01: Normal Factory Operations (`gas-leak-ch-01`)
- **Scene Objective:** Maintain baseline production & continuous sensor monitoring
- **Expected Duration:** 12s (Ticks 0–1.9) | **Pause Duration:** 0.35s between sentences
- **Camera Cue:** `Isometric` — Wide -> Medium Establishing -> Dolly Sweep
- **Animation Cue:** personnel, agvs, forklifts, robotArms
- **Lighting Cue:** Nominal Daylight + Cool Work Bay Fill
- **Sound Cue:** Subtle Server Hum & Conveyor Cadence
- **Subtitle (2-line max):** `SYNTHESIS LAB 305` / `Production nominal. QNX safety active.`
- **Voice Script:**
  1. Inside Astraforge AMC-01, robots, forklifts, and crew move in steady rhythm.
  2. Behind the scenes, QNX watches every sensor and power line without ever slowing down.
  3. Even under full production load, life-safety checks stay isolated and protected.
- **Judge Takeaway:** QNX keeps safety checks isolated from heavy factory load.

### Chapter 02: Heat Anomaly Detected (`gas-leak-ch-02`)
- **Scene Objective:** Isolate localized anomaly at Synthesis Lab 305
- **Expected Duration:** 13s (Ticks 2–3.9) | **Pause Duration:** 0.45s between sentences
- **Camera Cue:** `RoomFocus` — Push -> Room Focus -> Close-up Sensor Lock
- **Animation Cue:** heatMap, sensors
- **Lighting Cue:** Amber Heat Glow + Pulse on Origin Cell
- **Sound Cue:** Subtle Electrical Hum -> Soft Alert Chime
- **Subtitle (2-line max):** `SYNTHESIS LAB 305` / `Heat spike confirmed. Priority elevated.`
- **Voice Script:**
  1. Inside Synthesis Lab 305, temperatures suddenly climb past normal limits.
  2. Multiple sensors confirm this is no glitch — something is overheating fast.
  3. QNX immediately raises alert priority so the building gains fourteen critical extra seconds.
- **Judge Takeaway:** Early deterministic warning buys 14 extra seconds.

### Chapter 03: Smoke & Gas Detected (`gas-leak-ch-03`)
- **Scene Objective:** Cross-validate smoke, gas, and thermal signatures
- **Expected Duration:** 13s (Ticks 4–7.9) | **Pause Duration:** 0.45s between sentences
- **Camera Cue:** `IncidentFocus` — Close-up Thermal -> Plume Tracking Orbit
- **Animation Cue:** smoke, gas, sensors
- **Lighting Cue:** Amber Rim + Volumetric Smoke Haze
- **Sound Cue:** Ventilation Hiss + Three-Channel Confirm Chime
- **Subtitle (2-line max):** `SYNTHESIS LAB 305` / `Smoke and gas verified at 99%.`
- **Voice Script:**
  1. Within moments, optical smoke detectors and gas sensors trip together.
  2. Instead of sounding a blind panic alarm, QNX cross-checks three feeds and hits ninety-nine percent certainty.
  3. It predicts where smoke will travel next and prepares to lock the danger inside one room.
- **Judge Takeaway:** Three-sensor voting prevents costly false alarms.

### Chapter 04: AI Confirms Fire & QNX Takeover (`gas-leak-ch-04`)
- **Scene Objective:** Activate facility alarm, E-Stop, and QNX deterministic dispatch
- **Expected Duration:** 14s (Ticks 8–13.9) | **Pause Duration:** 0.60s between sentences
- **Camera Cue:** `FloorIsolation` — Reveal -> Floor Isolation Push -> FD-12 Close-up
- **Animation Cue:** alarm, sprinklers, pressurization
- **Lighting Cue:** Emergency Crimson Strobe + Floor 2 Focus Glow
- **Sound Cue:** Control Room Klaxon -> Fire Door Pneumatic Lock
- **Subtitle (2-line max):** `SYNTHESIS LAB 305` / `QNX seals FD-12. HVAC shutdown active.`
- **Voice Script:**
  1. The emergency is confirmed, and several building systems demand the processor at the exact same instant.
  2. QNX immediately reorganizes execution so every life-critical task runs without delay.
  3. Fire Door FD-12 seals shut, airflow stops, robots halt safely, and clean rescue stairs pressurize.
- **Judge Takeaway:** When tasks collide, QNX guarantees life-critical execution first.

### Chapter 05: Factory Evacuation (`gas-leak-ch-05`)
- **Scene Objective:** Evacuate all non-emergency personnel to Muster Zone A
- **Expected Duration:** 14s (Ticks 14–21.9) | **Pause Duration:** 0.50s between sentences
- **Camera Cue:** `GuidedTour` — Wide Corridor Tracking -> Muster Reveal
- **Animation Cue:** personnel, fireDoors, muster
- **Lighting Cue:** Green Illuminated Exit Flow vs Dark Smoked Wing
- **Sound Cue:** Footsteps + Crowd Egress Flow + Door Seals
- **Subtitle (2-line max):** `SYNTHESIS LAB 305` / `Corridor blocked. Green exit paths active.`
- **Voice Script:**
  1. Workers need a clear path out before smoke reaches the main hallways.
  2. Because Corridor B is blocked, QNX lights safe green paths toward Stair-A and saves Stair-B for firefighters.
  3. All ten workers reach the outside assembly zone safely without congestion.
- **Judge Takeaway:** Dynamic rerouting separates escaping staff from firefighters.

### Chapter 06: Fire Department Dispatched (`gas-leak-ch-06`)
- **Scene Objective:** Stage suppression apparatus, ALS ambulance, and traffic cordon
- **Expected Duration:** 13s (Ticks 22–25.9) | **Pause Duration:** 0.50s between sentences
- **Camera Cue:** `VehicleFollow` — Exterior Wide -> Vehicle Tracking -> South Apron Hold
- **Animation Cue:** vehicles, police, ems
- **Lighting Cue:** Red/Blue Apparatus Beacons on South Apron
- **Sound Cue:** Approaching Fire Engine + Distance-Scaled Siren
- **Subtitle (2-line max):** `SYNTHESIS LAB 305` / `Fire and EMS staged. Ingress clear.`
- **Voice Script:**
  1. Fire engines, paramedics, and police arrive on the south apron within moments.
  2. Before stepping inside, commanders see the exact fire room, hazard class, and trapped worker.
  3. Police clear the gate lane so responders move in fast with zero guesswork.
- **Judge Takeaway:** Responders arrive knowing exact room, hazard, and victim spot.

### Chapter 07: Robot Reconnaissance (`gas-leak-ch-07`)
- **Scene Objective:** Maintain live thermal mapping despite GAS-201 sensor degradation
- **Expected Duration:** 14s (Ticks 26–28.9) | **Pause Duration:** 0.45s between sentences
- **Camera Cue:** `MissionFocus` — Follow Scout Robot -> Stair-B Bypass Reveal
- **Animation Cue:** robotScout, routes, aiTrace
- **Lighting Cue:** Thermal Overlay Contrast + Fault Beacon Amber
- **Sound Cue:** Radio Telemetry Chirp + Robot Tread Servo
- **Subtitle (2-line max):** `SYNTHESIS LAB 305` / `Fault isolated. Scout guides safe bypass.`
- **Voice Script:**
  1. Rising heat knocks out a corridor gas sensor — a fault that could blind an ordinary system.
  2. QNX isolates that failed sensor cleanly while our scout robot streams live thermal vision ahead.
  3. QNX guides crews through the clean stairwell bypass, saving thirty-eight precious seconds.
- **Judge Takeaway:** Isolated sensor failure never crashes the command system.

### Chapter 08: Fire Suppression (`gas-leak-ch-08`)
- **Scene Objective:** Contain fire origin and protect adjacent Server Facility 202
- **Expected Duration:** 14s (Ticks 29–31.9) | **Pause Duration:** 0.55s between sentences
- **Camera Cue:** `AutoFollow` — Interior Close-up -> Suppression Action Orbit -> Hold
- **Animation Cue:** firefighters, sprinklers, fire, smoke
- **Lighting Cue:** Orange Fire Flicker Cooling to Cool Steam Mist
- **Sound Cue:** Crackling Flame -> High-Pressure Pump & Steam Hiss
- **Subtitle (2-line max):** `SYNTHESIS LAB 305` / `90% knockdown. Critical servers protected.`
- **Voice Script:**
  1. Twin hose teams and sprinklers hit the fire together while QNX watches every air tank and heat zone.
  2. Live tracking keeps the rescue airlock clear and protects nearby critical servers.
  3. Heat drops rapidly as ninety percent of the blaze comes under control.
- **Judge Takeaway:** QNX coordinates crews, water, and airlock pressure under peak load.

### Chapter 09: Victim Rescue (`gas-leak-ch-09`)
- **Scene Objective:** Complete victim extraction, ALS airway care, and hospital transfer
- **Expected Duration:** 14s (Ticks 32–35.9) | **Pause Duration:** 0.60s between sentences
- **Camera Cue:** `IncidentFocus` — Close-up Entry -> Extraction Follow -> Ambulance Handover
- **Animation Cue:** occupants, firefighters, ems
- **Lighting Cue:** Clean Emerald Airlock vs Warm Rescue Bay
- **Sound Cue:** SCBA Breathing Cadence + Stretcher Handover + EMS Ready
- **Subtitle (2-line max):** `SYNTHESIS LAB 305` / `Victim rescued safely. Zero fatalities.`
- **Voice Script:**
  1. With flames beaten back, Rescue Alpha enters through the clean pressurized stairwell.
  2. QNX guides the team straight to the trapped technician and hands off care to waiting paramedics.
  3. Survivability recovers to ninety-two percent with zero fatalities.
- **Judge Takeaway:** Priority scheduling guarantees Priority-1 rescue never waits.

### Chapter 10: Recovery & Production Restart (`gas-leak-ch-10`)
- **Scene Objective:** Verify zero hotspots, restore 480V power, and clear facility restart
- **Expected Duration:** 16s (Ticks 36–39) | **Pause Duration:** 0.70s between sentences
- **Camera Cue:** `Isometric` — Pull Back -> Whole-Facility Wide -> Final Settle
- **Animation Cue:** recovery, ventilation, fireCooling
- **Lighting Cue:** Balanced Recovery Daylight + All-Green Ready
- **Sound Cue:** Roof Exhaust Spindown + Black Box Seal Tone
- **Subtitle (2-line max):** `SYNTHESIS LAB 305` / `Zero hotspots. Audit trail sealed.`
- **Voice Script:**
  1. Our scout robot confirms every hotspot is cool while roof exhaust clears the remaining smoke.
  2. QNX restores safe facility power and seals an unforgeable digital log of every decision.
  3. When every second counted, QNX did not just watch the crisis — it protected every life.
- **Judge Takeaway:** From anomaly to signed audit log, QNX protected every life.

---

## Scenario: Medical Emergency (`medical-emergency`)
- **Category:** Life Safety / Trauma | **Origin Zone:** Medical Bay 301
- **Summary:** Life Safety / Trauma emergency orchestration scenario originating in Medical Bay 301.

### Chapter 01: Normal Factory Operations (`medical-emergency-ch-01`)
- **Scene Objective:** Maintain baseline production & continuous sensor monitoring
- **Expected Duration:** 12s (Ticks 0–1.9) | **Pause Duration:** 0.35s between sentences
- **Camera Cue:** `Isometric` — Wide -> Medium Establishing -> Dolly Sweep
- **Animation Cue:** personnel, agvs, forklifts, robotArms
- **Lighting Cue:** Nominal Daylight + Cool Work Bay Fill
- **Sound Cue:** Subtle Server Hum & Conveyor Cadence
- **Subtitle (2-line max):** `MEDICAL BAY 301` / `Production nominal. QNX safety active.`
- **Voice Script:**
  1. Inside Astraforge AMC-01, robots, forklifts, and crew move in steady rhythm.
  2. Behind the scenes, QNX watches every sensor and power line without ever slowing down.
  3. Even under full production load, life-safety checks stay isolated and protected.
- **Judge Takeaway:** QNX keeps safety checks isolated from heavy factory load.

### Chapter 02: Heat Anomaly Detected (`medical-emergency-ch-02`)
- **Scene Objective:** Isolate localized anomaly at Medical Bay 301
- **Expected Duration:** 13s (Ticks 2–3.9) | **Pause Duration:** 0.45s between sentences
- **Camera Cue:** `RoomFocus` — Push -> Room Focus -> Close-up Sensor Lock
- **Animation Cue:** heatMap, sensors
- **Lighting Cue:** Amber Heat Glow + Pulse on Origin Cell
- **Sound Cue:** Subtle Electrical Hum -> Soft Alert Chime
- **Subtitle (2-line max):** `MEDICAL BAY 301` / `Heat spike confirmed. Priority elevated.`
- **Voice Script:**
  1. Inside Medical Bay 301, temperatures suddenly climb past normal limits.
  2. Multiple sensors confirm this is no glitch — something is overheating fast.
  3. QNX immediately raises alert priority so the building gains fourteen critical extra seconds.
- **Judge Takeaway:** Early deterministic warning buys 14 extra seconds.

### Chapter 03: Smoke & Gas Detected (`medical-emergency-ch-03`)
- **Scene Objective:** Cross-validate smoke, gas, and thermal signatures
- **Expected Duration:** 13s (Ticks 4–7.9) | **Pause Duration:** 0.45s between sentences
- **Camera Cue:** `IncidentFocus` — Close-up Thermal -> Plume Tracking Orbit
- **Animation Cue:** smoke, gas, sensors
- **Lighting Cue:** Amber Rim + Volumetric Smoke Haze
- **Sound Cue:** Ventilation Hiss + Three-Channel Confirm Chime
- **Subtitle (2-line max):** `MEDICAL BAY 301` / `Smoke and gas verified at 99%.`
- **Voice Script:**
  1. Within moments, optical smoke detectors and gas sensors trip together.
  2. Instead of sounding a blind panic alarm, QNX cross-checks three feeds and hits ninety-nine percent certainty.
  3. It predicts where smoke will travel next and prepares to lock the danger inside one room.
- **Judge Takeaway:** Three-sensor voting prevents costly false alarms.

### Chapter 04: AI Confirms Fire & QNX Takeover (`medical-emergency-ch-04`)
- **Scene Objective:** Activate facility alarm, E-Stop, and QNX deterministic dispatch
- **Expected Duration:** 14s (Ticks 8–13.9) | **Pause Duration:** 0.60s between sentences
- **Camera Cue:** `FloorIsolation` — Reveal -> Floor Isolation Push -> FD-12 Close-up
- **Animation Cue:** alarm, sprinklers, pressurization
- **Lighting Cue:** Emergency Crimson Strobe + Floor 2 Focus Glow
- **Sound Cue:** Control Room Klaxon -> Fire Door Pneumatic Lock
- **Subtitle (2-line max):** `MEDICAL BAY 301` / `QNX seals FD-12. HVAC shutdown active.`
- **Voice Script:**
  1. The emergency is confirmed, and several building systems demand the processor at the exact same instant.
  2. QNX immediately reorganizes execution so every life-critical task runs without delay.
  3. Fire Door FD-12 seals shut, airflow stops, robots halt safely, and clean rescue stairs pressurize.
- **Judge Takeaway:** When tasks collide, QNX guarantees life-critical execution first.

### Chapter 05: Factory Evacuation (`medical-emergency-ch-05`)
- **Scene Objective:** Evacuate all non-emergency personnel to Muster Zone A
- **Expected Duration:** 14s (Ticks 14–21.9) | **Pause Duration:** 0.50s between sentences
- **Camera Cue:** `GuidedTour` — Wide Corridor Tracking -> Muster Reveal
- **Animation Cue:** personnel, fireDoors, muster
- **Lighting Cue:** Green Illuminated Exit Flow vs Dark Smoked Wing
- **Sound Cue:** Footsteps + Crowd Egress Flow + Door Seals
- **Subtitle (2-line max):** `MEDICAL BAY 301` / `Corridor blocked. Green exit paths active.`
- **Voice Script:**
  1. Workers need a clear path out before smoke reaches the main hallways.
  2. Because Corridor B is blocked, QNX lights safe green paths toward Stair-A and saves Stair-B for firefighters.
  3. All ten workers reach the outside assembly zone safely without congestion.
- **Judge Takeaway:** Dynamic rerouting separates escaping staff from firefighters.

### Chapter 06: Fire Department Dispatched (`medical-emergency-ch-06`)
- **Scene Objective:** Stage suppression apparatus, ALS ambulance, and traffic cordon
- **Expected Duration:** 13s (Ticks 22–25.9) | **Pause Duration:** 0.50s between sentences
- **Camera Cue:** `VehicleFollow` — Exterior Wide -> Vehicle Tracking -> South Apron Hold
- **Animation Cue:** vehicles, police, ems
- **Lighting Cue:** Red/Blue Apparatus Beacons on South Apron
- **Sound Cue:** Approaching Fire Engine + Distance-Scaled Siren
- **Subtitle (2-line max):** `MEDICAL BAY 301` / `Fire and EMS staged. Ingress clear.`
- **Voice Script:**
  1. Fire engines, paramedics, and police arrive on the south apron within moments.
  2. Before stepping inside, commanders see the exact fire room, hazard class, and trapped worker.
  3. Police clear the gate lane so responders move in fast with zero guesswork.
- **Judge Takeaway:** Responders arrive knowing exact room, hazard, and victim spot.

### Chapter 07: Robot Reconnaissance (`medical-emergency-ch-07`)
- **Scene Objective:** Maintain live thermal mapping despite GAS-201 sensor degradation
- **Expected Duration:** 14s (Ticks 26–28.9) | **Pause Duration:** 0.45s between sentences
- **Camera Cue:** `MissionFocus` — Follow Scout Robot -> Stair-B Bypass Reveal
- **Animation Cue:** robotScout, routes, aiTrace
- **Lighting Cue:** Thermal Overlay Contrast + Fault Beacon Amber
- **Sound Cue:** Radio Telemetry Chirp + Robot Tread Servo
- **Subtitle (2-line max):** `MEDICAL BAY 301` / `Fault isolated. Scout guides safe bypass.`
- **Voice Script:**
  1. Rising heat knocks out a corridor gas sensor — a fault that could blind an ordinary system.
  2. QNX isolates that failed sensor cleanly while our scout robot streams live thermal vision ahead.
  3. QNX guides crews through the clean stairwell bypass, saving thirty-eight precious seconds.
- **Judge Takeaway:** Isolated sensor failure never crashes the command system.

### Chapter 08: Fire Suppression (`medical-emergency-ch-08`)
- **Scene Objective:** Contain fire origin and protect adjacent Server Facility 202
- **Expected Duration:** 14s (Ticks 29–31.9) | **Pause Duration:** 0.55s between sentences
- **Camera Cue:** `AutoFollow` — Interior Close-up -> Suppression Action Orbit -> Hold
- **Animation Cue:** firefighters, sprinklers, fire, smoke
- **Lighting Cue:** Orange Fire Flicker Cooling to Cool Steam Mist
- **Sound Cue:** Crackling Flame -> High-Pressure Pump & Steam Hiss
- **Subtitle (2-line max):** `MEDICAL BAY 301` / `90% knockdown. Critical servers protected.`
- **Voice Script:**
  1. Twin hose teams and sprinklers hit the fire together while QNX watches every air tank and heat zone.
  2. Live tracking keeps the rescue airlock clear and protects nearby critical servers.
  3. Heat drops rapidly as ninety percent of the blaze comes under control.
- **Judge Takeaway:** QNX coordinates crews, water, and airlock pressure under peak load.

### Chapter 09: Victim Rescue (`medical-emergency-ch-09`)
- **Scene Objective:** Complete victim extraction, ALS airway care, and hospital transfer
- **Expected Duration:** 14s (Ticks 32–35.9) | **Pause Duration:** 0.60s between sentences
- **Camera Cue:** `IncidentFocus` — Close-up Entry -> Extraction Follow -> Ambulance Handover
- **Animation Cue:** occupants, firefighters, ems
- **Lighting Cue:** Clean Emerald Airlock vs Warm Rescue Bay
- **Sound Cue:** SCBA Breathing Cadence + Stretcher Handover + EMS Ready
- **Subtitle (2-line max):** `MEDICAL BAY 301` / `Victim rescued safely. Zero fatalities.`
- **Voice Script:**
  1. With flames beaten back, Rescue Alpha enters through the clean pressurized stairwell.
  2. QNX guides the team straight to the trapped technician and hands off care to waiting paramedics.
  3. Survivability recovers to ninety-two percent with zero fatalities.
- **Judge Takeaway:** Priority scheduling guarantees Priority-1 rescue never waits.

### Chapter 10: Recovery & Production Restart (`medical-emergency-ch-10`)
- **Scene Objective:** Verify zero hotspots, restore 480V power, and clear facility restart
- **Expected Duration:** 16s (Ticks 36–39) | **Pause Duration:** 0.70s between sentences
- **Camera Cue:** `Isometric` — Pull Back -> Whole-Facility Wide -> Final Settle
- **Animation Cue:** recovery, ventilation, fireCooling
- **Lighting Cue:** Balanced Recovery Daylight + All-Green Ready
- **Sound Cue:** Roof Exhaust Spindown + Black Box Seal Tone
- **Subtitle (2-line max):** `MEDICAL BAY 301` / `Zero hotspots. Audit trail sealed.`
- **Voice Script:**
  1. Our scout robot confirms every hotspot is cool while roof exhaust clears the remaining smoke.
  2. QNX restores safe facility power and seals an unforgeable digital log of every decision.
  3. When every second counted, QNX did not just watch the crisis — it protected every life.
- **Judge Takeaway:** From anomaly to signed audit log, QNX protected every life.

---

## Scenario: Flood (`flood`)
- **Category:** Water Main Rupture | **Origin Zone:** Pump & Coolant Plant 108
- **Summary:** Water Main Rupture emergency orchestration scenario originating in Pump & Coolant Plant 108.

### Chapter 01: Normal Factory Operations (`flood-ch-01`)
- **Scene Objective:** Maintain baseline production & continuous sensor monitoring
- **Expected Duration:** 12s (Ticks 0–1.9) | **Pause Duration:** 0.35s between sentences
- **Camera Cue:** `Isometric` — Wide -> Medium Establishing -> Dolly Sweep
- **Animation Cue:** personnel, agvs, forklifts, robotArms
- **Lighting Cue:** Nominal Daylight + Cool Work Bay Fill
- **Sound Cue:** Subtle Server Hum & Conveyor Cadence
- **Subtitle (2-line max):** `PUMP & COOLANT PLANT 108` / `Production nominal. QNX safety active.`
- **Voice Script:**
  1. Inside Astraforge AMC-01, robots, forklifts, and crew move in steady rhythm.
  2. Behind the scenes, QNX watches every sensor and power line without ever slowing down.
  3. Even under full production load, life-safety checks stay isolated and protected.
- **Judge Takeaway:** QNX keeps safety checks isolated from heavy factory load.

### Chapter 02: Heat Anomaly Detected (`flood-ch-02`)
- **Scene Objective:** Isolate localized anomaly at Pump & Coolant Plant 108
- **Expected Duration:** 13s (Ticks 2–3.9) | **Pause Duration:** 0.45s between sentences
- **Camera Cue:** `RoomFocus` — Push -> Room Focus -> Close-up Sensor Lock
- **Animation Cue:** heatMap, sensors
- **Lighting Cue:** Amber Heat Glow + Pulse on Origin Cell
- **Sound Cue:** Subtle Electrical Hum -> Soft Alert Chime
- **Subtitle (2-line max):** `PUMP & COOLANT PLANT 108` / `Heat spike confirmed. Priority elevated.`
- **Voice Script:**
  1. Inside Pump & Coolant Plant 108, temperatures suddenly climb past normal limits.
  2. Multiple sensors confirm this is no glitch — something is overheating fast.
  3. QNX immediately raises alert priority so the building gains fourteen critical extra seconds.
- **Judge Takeaway:** Early deterministic warning buys 14 extra seconds.

### Chapter 03: Smoke & Gas Detected (`flood-ch-03`)
- **Scene Objective:** Cross-validate smoke, gas, and thermal signatures
- **Expected Duration:** 13s (Ticks 4–7.9) | **Pause Duration:** 0.45s between sentences
- **Camera Cue:** `IncidentFocus` — Close-up Thermal -> Plume Tracking Orbit
- **Animation Cue:** smoke, gas, sensors
- **Lighting Cue:** Amber Rim + Volumetric Smoke Haze
- **Sound Cue:** Ventilation Hiss + Three-Channel Confirm Chime
- **Subtitle (2-line max):** `PUMP & COOLANT PLANT 108` / `Smoke and gas verified at 99%.`
- **Voice Script:**
  1. Within moments, optical smoke detectors and gas sensors trip together.
  2. Instead of sounding a blind panic alarm, QNX cross-checks three feeds and hits ninety-nine percent certainty.
  3. It predicts where smoke will travel next and prepares to lock the danger inside one room.
- **Judge Takeaway:** Three-sensor voting prevents costly false alarms.

### Chapter 04: AI Confirms Fire & QNX Takeover (`flood-ch-04`)
- **Scene Objective:** Activate facility alarm, E-Stop, and QNX deterministic dispatch
- **Expected Duration:** 14s (Ticks 8–13.9) | **Pause Duration:** 0.60s between sentences
- **Camera Cue:** `FloorIsolation` — Reveal -> Floor Isolation Push -> FD-12 Close-up
- **Animation Cue:** alarm, sprinklers, pressurization
- **Lighting Cue:** Emergency Crimson Strobe + Floor 2 Focus Glow
- **Sound Cue:** Control Room Klaxon -> Fire Door Pneumatic Lock
- **Subtitle (2-line max):** `PUMP & COOLANT PLANT 108` / `QNX seals FD-12. HVAC shutdown active.`
- **Voice Script:**
  1. The emergency is confirmed, and several building systems demand the processor at the exact same instant.
  2. QNX immediately reorganizes execution so every life-critical task runs without delay.
  3. Fire Door FD-12 seals shut, airflow stops, robots halt safely, and clean rescue stairs pressurize.
- **Judge Takeaway:** When tasks collide, QNX guarantees life-critical execution first.

### Chapter 05: Factory Evacuation (`flood-ch-05`)
- **Scene Objective:** Evacuate all non-emergency personnel to Muster Zone A
- **Expected Duration:** 14s (Ticks 14–21.9) | **Pause Duration:** 0.50s between sentences
- **Camera Cue:** `GuidedTour` — Wide Corridor Tracking -> Muster Reveal
- **Animation Cue:** personnel, fireDoors, muster
- **Lighting Cue:** Green Illuminated Exit Flow vs Dark Smoked Wing
- **Sound Cue:** Footsteps + Crowd Egress Flow + Door Seals
- **Subtitle (2-line max):** `PUMP & COOLANT PLANT 108` / `Corridor blocked. Green exit paths active.`
- **Voice Script:**
  1. Workers need a clear path out before smoke reaches the main hallways.
  2. Because Corridor B is blocked, QNX lights safe green paths toward Stair-A and saves Stair-B for firefighters.
  3. All ten workers reach the outside assembly zone safely without congestion.
- **Judge Takeaway:** Dynamic rerouting separates escaping staff from firefighters.

### Chapter 06: Fire Department Dispatched (`flood-ch-06`)
- **Scene Objective:** Stage suppression apparatus, ALS ambulance, and traffic cordon
- **Expected Duration:** 13s (Ticks 22–25.9) | **Pause Duration:** 0.50s between sentences
- **Camera Cue:** `VehicleFollow` — Exterior Wide -> Vehicle Tracking -> South Apron Hold
- **Animation Cue:** vehicles, police, ems
- **Lighting Cue:** Red/Blue Apparatus Beacons on South Apron
- **Sound Cue:** Approaching Fire Engine + Distance-Scaled Siren
- **Subtitle (2-line max):** `PUMP & COOLANT PLANT 108` / `Fire and EMS staged. Ingress clear.`
- **Voice Script:**
  1. Fire engines, paramedics, and police arrive on the south apron within moments.
  2. Before stepping inside, commanders see the exact fire room, hazard class, and trapped worker.
  3. Police clear the gate lane so responders move in fast with zero guesswork.
- **Judge Takeaway:** Responders arrive knowing exact room, hazard, and victim spot.

### Chapter 07: Robot Reconnaissance (`flood-ch-07`)
- **Scene Objective:** Maintain live thermal mapping despite GAS-201 sensor degradation
- **Expected Duration:** 14s (Ticks 26–28.9) | **Pause Duration:** 0.45s between sentences
- **Camera Cue:** `MissionFocus` — Follow Scout Robot -> Stair-B Bypass Reveal
- **Animation Cue:** robotScout, routes, aiTrace
- **Lighting Cue:** Thermal Overlay Contrast + Fault Beacon Amber
- **Sound Cue:** Radio Telemetry Chirp + Robot Tread Servo
- **Subtitle (2-line max):** `PUMP & COOLANT PLANT 108` / `Fault isolated. Scout guides safe bypass.`
- **Voice Script:**
  1. Rising heat knocks out a corridor gas sensor — a fault that could blind an ordinary system.
  2. QNX isolates that failed sensor cleanly while our scout robot streams live thermal vision ahead.
  3. QNX guides crews through the clean stairwell bypass, saving thirty-eight precious seconds.
- **Judge Takeaway:** Isolated sensor failure never crashes the command system.

### Chapter 08: Fire Suppression (`flood-ch-08`)
- **Scene Objective:** Contain fire origin and protect adjacent Server Facility 202
- **Expected Duration:** 14s (Ticks 29–31.9) | **Pause Duration:** 0.55s between sentences
- **Camera Cue:** `AutoFollow` — Interior Close-up -> Suppression Action Orbit -> Hold
- **Animation Cue:** firefighters, sprinklers, fire, smoke
- **Lighting Cue:** Orange Fire Flicker Cooling to Cool Steam Mist
- **Sound Cue:** Crackling Flame -> High-Pressure Pump & Steam Hiss
- **Subtitle (2-line max):** `PUMP & COOLANT PLANT 108` / `90% knockdown. Critical servers protected.`
- **Voice Script:**
  1. Twin hose teams and sprinklers hit the fire together while QNX watches every air tank and heat zone.
  2. Live tracking keeps the rescue airlock clear and protects nearby critical servers.
  3. Heat drops rapidly as ninety percent of the blaze comes under control.
- **Judge Takeaway:** QNX coordinates crews, water, and airlock pressure under peak load.

### Chapter 09: Victim Rescue (`flood-ch-09`)
- **Scene Objective:** Complete victim extraction, ALS airway care, and hospital transfer
- **Expected Duration:** 14s (Ticks 32–35.9) | **Pause Duration:** 0.60s between sentences
- **Camera Cue:** `IncidentFocus` — Close-up Entry -> Extraction Follow -> Ambulance Handover
- **Animation Cue:** occupants, firefighters, ems
- **Lighting Cue:** Clean Emerald Airlock vs Warm Rescue Bay
- **Sound Cue:** SCBA Breathing Cadence + Stretcher Handover + EMS Ready
- **Subtitle (2-line max):** `PUMP & COOLANT PLANT 108` / `Victim rescued safely. Zero fatalities.`
- **Voice Script:**
  1. With flames beaten back, Rescue Alpha enters through the clean pressurized stairwell.
  2. QNX guides the team straight to the trapped technician and hands off care to waiting paramedics.
  3. Survivability recovers to ninety-two percent with zero fatalities.
- **Judge Takeaway:** Priority scheduling guarantees Priority-1 rescue never waits.

### Chapter 10: Recovery & Production Restart (`flood-ch-10`)
- **Scene Objective:** Verify zero hotspots, restore 480V power, and clear facility restart
- **Expected Duration:** 16s (Ticks 36–39) | **Pause Duration:** 0.70s between sentences
- **Camera Cue:** `Isometric` — Pull Back -> Whole-Facility Wide -> Final Settle
- **Animation Cue:** recovery, ventilation, fireCooling
- **Lighting Cue:** Balanced Recovery Daylight + All-Green Ready
- **Sound Cue:** Roof Exhaust Spindown + Black Box Seal Tone
- **Subtitle (2-line max):** `PUMP & COOLANT PLANT 108` / `Zero hotspots. Audit trail sealed.`
- **Voice Script:**
  1. Our scout robot confirms every hotspot is cool while roof exhaust clears the remaining smoke.
  2. QNX restores safe facility power and seals an unforgeable digital log of every decision.
  3. When every second counted, QNX did not just watch the crisis — it protected every life.
- **Judge Takeaway:** From anomaly to signed audit log, QNX protected every life.

---
