export interface CameraShot {
  readonly position: readonly [number, number, number];
  readonly target: readonly [number, number, number];
}

export interface ChapterCameraSequence {
  readonly opening: CameraShot;
  readonly main: CameraShot;
  readonly closeUp: CameraShot;
  readonly wide: CameraShot;
  readonly ending: CameraShot;
}

export interface ChapterLeftOverlay {
  readonly objective: string;
  readonly reason: string;
  readonly expectedResult: string;
  readonly responsibleSystem: string;
  readonly aiConfidencePct: number;
}

export interface ChapterRightOverlay {
  readonly liveExplanation: string;
  readonly whyItHappened: string;
  readonly systemResponded: string;
  readonly aiDecision: string;
  readonly whatChanged: string;
  readonly safetyImpact: string;
}

export interface ScenarioChapter {
  readonly id: string;
  readonly index: number;
  readonly title: string;
  readonly subtitle: string;
  readonly description: string;
  readonly estimatedDurationS: number;
  readonly tickStart: number;
  readonly tickEnd: number;
  readonly focusFloorId: number | null;
  readonly cameraPreset: string;
  readonly cameraShots: ChapterCameraSequence;
  readonly animationTargets: readonly string[];
  readonly leftOverlay: ChapterLeftOverlay;
  readonly rightOverlay: ChapterRightOverlay;
  readonly voiceNarrationPlaceholder: string;
  readonly completionCondition: string;
  readonly transitionTarget: string | null;
}

export interface ScenarioDefinition {
  readonly id: string;
  readonly title: string;
  readonly category: string;
  readonly originZone: string;
  readonly summary: string;
  readonly chapters: readonly ScenarioChapter[];
}

interface ScenarioTemplate {
  readonly id: string;
  readonly title: string;
  readonly category: string;
  readonly originZone: string;
  readonly originSensor: string;
  readonly anomalyCause: string;
  readonly floorId: number;
  readonly focusCoord: readonly [number, number, number];
}

const SCENARIO_TEMPLATES: readonly ScenarioTemplate[] = [
  {
    id: 'battery-lab-fire',
    title: 'Fire in Battery Lab',
    category: 'Thermal Runaway',
    originZone: 'Thermal Lab 201',
    originSensor: 'THM-201 / SMK-201',
    anomalyCause: 'High-rate Li-Ion cell thermal runaway during load cycling',
    floorId: 2,
    focusCoord: [16, 8, 18]
  },
  {
    id: 'chemical-leak',
    title: 'Chemical Leak',
    category: 'Hazmat Containment',
    originZone: 'Chemical Lab 202',
    originSensor: 'GAS-201 / VOC-202',
    anomalyCause: 'Electrolyte solvent manifold seal rupture in secondary bund',
    floorId: 2,
    focusCoord: [48, 8, 17]
  },
  {
    id: 'electrical-fire',
    title: 'Electrical Fire',
    category: 'Arc-Flash & Switchgear',
    originZone: 'Electrical Room 111',
    originSensor: 'THM-111 / ARC-01',
    anomalyCause: '480V motor control busbar insulation breakdown',
    floorId: 1,
    focusCoord: [88, 2, 64]
  },
  {
    id: 'server-room-fire',
    title: 'Server Room Fire',
    category: 'Critical IT Infrastructure',
    originZone: 'Server Facility 202',
    originSensor: 'SMK-202 / THM-202',
    anomalyCause: 'UPS battery inverter thermal overload in Rack Cluster B',
    floorId: 2,
    focusCoord: [50, 8, 18]
  },
  {
    id: 'warehouse-fire',
    title: 'Warehouse Fire',
    category: 'High-Rack Storage',
    originZone: 'Warehouse & Receiving',
    originSensor: 'SMK-106 / RAD-107',
    anomalyCause: 'Packaging pallet ignition near East Receiving Bay',
    floorId: 1,
    focusCoord: [118, 2, 62]
  },
  {
    id: 'robot-collision',
    title: 'Robot Collision',
    category: 'Autonomous Cell Fault',
    originZone: 'Robotics Cell Line A',
    originSensor: 'PLC-A01 / RAD-203',
    anomalyCause: 'AGV-01 guidance offset into articulated assembly cell',
    floorId: 2,
    focusCoord: [82, 8, 18]
  },
  {
    id: 'explosion',
    title: 'Explosion',
    category: 'Overpressure Event',
    originZone: 'Thermal Testing Bay 201',
    originSensor: 'PRS-201 / GAS-201',
    anomalyCause: 'Pressurized cell enclosure overpressure venting',
    floorId: 2,
    focusCoord: [18, 8, 20]
  },
  {
    id: 'gas-leak',
    title: 'Gas Leak',
    category: 'Toxic Plume',
    originZone: 'Synthesis Lab 305',
    originSensor: 'GAS-305 / SMK-301',
    anomalyCause: 'Compressed CO/VOC header flange micro-leak on Level 2',
    floorId: 3,
    focusCoord: [90, 14, 18]
  },
  {
    id: 'medical-emergency',
    title: 'Medical Emergency',
    category: 'Life Safety / Trauma',
    originZone: 'Medical Bay 301',
    originSensor: 'CAM-302 / WEAR-01',
    anomalyCause: 'Technician acute inhalation & collapse requiring ALS extraction',
    floorId: 3,
    focusCoord: [20, 14, 20]
  },
  {
    id: 'flood',
    title: 'Flood',
    category: 'Water Main Rupture',
    originZone: 'Pump & Coolant Plant 108',
    originSensor: 'FLW-108 / LVL-108',
    anomalyCause: 'Chilled water main valve failure threatening switchgear',
    floorId: 1,
    focusCoord: [64, 2, 64]
  }
];

function buildChaptersForTemplate(tpl: ScenarioTemplate): readonly ScenarioChapter[] {
  const [fx, fy, fz] = tpl.focusCoord;
  return [
    {
      id: `${tpl.id}-ch-01`,
      index: 1,
      title: 'Normal Factory Operations',
      subtitle: 'Baseline shift activity across AMC-01',
      description: `ASTRAFORGE AMC-01 operating under normal Shift B production before the ${tpl.title} incident.`,
      estimatedDurationS: 8,
      tickStart: 0,
      tickEnd: 1.9,
      focusFloorId: null,
      cameraPreset: 'Isometric',
      cameraShots: {
        opening: { position: [195, 86, 165], target: [70, 6, 42] },
        main: { position: [170, 74, 140], target: [70, 6, 42] },
        closeUp: { position: [120, 46, 98], target: [78, 8, 36] },
        wide: { position: [188, 80, 152], target: [70, 6, 42] },
        ending: { position: [164, 68, 134], target: [70, 6, 42] }
      },
      animationTargets: ['personnel', 'agvs', 'forklifts', 'robotArms'],
      leftOverlay: {
        objective: 'Maintain baseline production & continuous sensor monitoring',
        reason: 'Nominal Shift B operations across Ground, Level 1, Level 2, and Level M',
        expectedResult: 'Zero alarms; steady 1,440 kW facility load and 100% sensor health',
        responsibleSystem: 'BMS & Baseline Telemetry',
        aiConfidencePct: 8
      },
      rightOverlay: {
        liveExplanation: `This is ASTRAFORGE AMC-01 operating under normal production before ${tpl.title}.`,
        whyItHappened:
          'Scheduled manufacturing shift with 10 active staff and 4 autonomous vehicles.',
        systemResponded: 'All 12 environmental sensors polling normally.',
        aiDecision: 'No intervention required; baseline monitoring active.',
        whatChanged: 'Production counters advancing smoothly with clear air quality.',
        safetyImpact: 'All zones green and clear.'
      },
      voiceNarrationPlaceholder: `[Placeholder] Chapter 1: This is ASTRAFORGE AMC-01 operating under normal production.`,
      completionCondition: 'Baseline shift tour completes',
      transitionTarget: `${tpl.id}-ch-02`
    },
    {
      id: `${tpl.id}-ch-02`,
      index: 2,
      title: 'Heat Anomaly Detected',
      subtitle: `Early telemetry spike in ${tpl.originZone}`,
      description: `${tpl.originSensor} detects abnormal localized rise in ${tpl.originZone}.`,
      estimatedDurationS: 7,
      tickStart: 2,
      tickEnd: 3.9,
      focusFloorId: tpl.floorId,
      cameraPreset: 'RoomFocus',
      cameraShots: {
        opening: { position: [140, 56, 110], target: [fx, fy, fz] },
        main: { position: [fx + 32, fy + 22, fz + 32], target: [fx, fy, fz] },
        closeUp: { position: [fx + 18, fy + 14, fz + 18], target: [fx, fy, fz] },
        wide: { position: [fx + 38, fy + 24, fz + 36], target: [fx, fy, fz] },
        ending: { position: [fx + 28, fy + 18, fz + 28], target: [fx, fy, fz] }
      },
      animationTargets: ['heatMap', 'sensors'],
      leftOverlay: {
        objective: `Isolate localized anomaly at ${tpl.originZone}`,
        reason: `${tpl.originSensor} exceeded baseline operating threshold`,
        expectedResult: 'Thermal camera locks hotspot and initiates multi-sensor correlation',
        responsibleSystem: 'Sensor Fusion Pre-Alarm',
        aiConfidencePct: 36
      },
      rightOverlay: {
        liveExplanation: `Sensor ${tpl.originSensor} detected abnormal escalation in ${tpl.originZone}.`,
        whyItHappened: tpl.anomalyCause,
        systemResponded: 'Thermal imaging and local heat map faded in for operator verification.',
        aiDecision: 'Elevated sensor polling rate and queued cross-validation check.',
        whatChanged: 'Temperature gradient turned amber; pre-alarm ring activated.',
        safetyImpact: 'Localized equipment stress; adjacent corridors remain clear.'
      },
      voiceNarrationPlaceholder: `[Placeholder] Chapter 2: Sensor ${tpl.originSensor} detected an abnormal anomaly in ${tpl.originZone}.`,
      completionCondition: 'Thermal anomaly isolated',
      transitionTarget: `${tpl.id}-ch-03`
    },
    {
      id: `${tpl.id}-ch-03`,
      index: 3,
      title: 'Smoke & Gas Detected',
      subtitle: 'Multi-sensor threshold exceedance',
      description: 'Smoke obscuration and CO/VOC pyrolysis plumes expand continuously.',
      estimatedDurationS: 7,
      tickStart: 4,
      tickEnd: 7.9,
      focusFloorId: tpl.floorId,
      cameraPreset: 'IncidentFocus',
      cameraShots: {
        opening: { position: [fx + 28, fy + 18, fz + 28], target: [fx, fy, fz] },
        main: { position: [fx + 34, fy + 20, fz + 30], target: [fx + 4, fy + 1, fz] },
        closeUp: { position: [fx + 20, fy + 12, fz + 20], target: [fx, fy + 1.5, fz] },
        wide: { position: [fx + 44, fy + 26, fz + 40], target: [fx + 8, fy + 1, fz] },
        ending: { position: [fx + 32, fy + 20, fz + 30], target: [fx + 6, fy + 1, fz] }
      },
      animationTargets: ['smoke', 'gas', 'sensors'],
      leftOverlay: {
        objective: 'Cross-validate smoke, gas, and thermal signatures',
        reason: 'Obscuration > 0.70 obs/m and CO > 410 ppm confirmed concurrently',
        expectedResult: 'Reject steam/EMI false alarms and raise AI confidence > 83%',
        responsibleSystem: 'SensorFusionEngine',
        aiConfidencePct: 83
      },
      rightOverlay: {
        liveExplanation: 'Smoke concentration and CO gas exceeded critical safety thresholds.',
        whyItHappened:
          'Sustained combustion off-gassing triggered optical smoke and CO gas detectors.',
        systemResponded: 'SMK-201, GAS-201, and THM-201 entered CrossValidated state.',
        aiDecision: 'False-alarm hypotheses rejected; escalating toward fire confirmation.',
        whatChanged: 'Visible smoke & gas plumes expand smoothly across the origin wing.',
        safetyImpact: 'Visibility decreasing in origin zone; occupants alerted.'
      },
      voiceNarrationPlaceholder: `[Placeholder] Chapter 3: Smoke concentration and gas sensors exceeded threshold.`,
      completionCondition: 'Multi-sensor cross-validation complete',
      transitionTarget: `${tpl.id}-ch-04`
    },
    {
      id: `${tpl.id}-ch-04`,
      index: 4,
      title: 'AI Confirms Fire & QNX Takeover',
      subtitle: 'Authoritative emergency mode activated',
      description:
        'AI fusion confirms the emergency, activates alarms, and transfers control to QNX SDP 8.0.',
      estimatedDurationS: 7,
      tickStart: 8,
      tickEnd: 13.9,
      focusFloorId: tpl.floorId,
      cameraPreset: 'FloorIsolation',
      cameraShots: {
        opening: { position: [fx + 30, fy + 20, fz + 28], target: [fx + 8, fy + 1, fz] },
        main: { position: [fx + 38, fy + 24, fz + 36], target: [fx + 14, fy + 1, fz + 8] },
        closeUp: { position: [fx + 22, fy + 14, fz + 22], target: [fx, fy + 1.5, fz] },
        wide: { position: [fx + 48, fy + 28, fz + 44], target: [fx + 18, fy + 1, fz + 10] },
        ending: { position: [fx + 36, fy + 22, fz + 34], target: [fx + 12, fy + 1, fz + 8] }
      },
      animationTargets: ['alarm', 'sprinklers', 'pressurization'],
      leftOverlay: {
        objective: 'Activate facility alarm, E-Stop, and QNX deterministic dispatch',
        reason: 'Bayesian fusion confidence reached 99% after false-alarm verification',
        expectedResult:
          'QNX Mission Core assumes authoritative control; sprinklers & +35 Pa stairs arm',
        responsibleSystem: 'QNX SDP 8.0 Mission Core',
        aiConfidencePct: 99
      },
      rightOverlay: {
        liveExplanation:
          'AI confirmed the fire and handed deterministic orchestration to QNX SDP 8.0.',
        whyItHappened: 'Three independent sensor modalities converged with 99% confidence.',
        systemResponded:
          'Facility strobes, deluge sprinklers, and Stair-B pressurization activated.',
        aiDecision: 'Issued Evacuation, Zone-1 Damper Isolation, and Fire Lift Recall advisories.',
        whatChanged: 'Command posture switched to QnxAuthoritative; machinery E-Stop engaged.',
        safetyImpact: 'Protects egress stairwells and halts robotic hazards automatically.'
      },
      voiceNarrationPlaceholder: `[Placeholder] Chapter 4: AI confirms the emergency and QNX takes authoritative control.`,
      completionCondition: 'QNX takeover & E-Stop verified',
      transitionTarget: `${tpl.id}-ch-05`
    },
    {
      id: `${tpl.id}-ch-05`,
      index: 5,
      title: 'Factory Evacuation',
      subtitle: 'Coordinated worker egress & fire door sealing',
      description:
        'Workers shut down stations, assist coworkers, seal fire doors, and muster at Zone A.',
      estimatedDurationS: 8,
      tickStart: 14,
      tickEnd: 21.9,
      focusFloorId: tpl.floorId,
      cameraPreset: 'GuidedTour',
      cameraShots: {
        opening: { position: [118, fy + 26, 98], target: [88, fy + 1, 58] },
        main: { position: [134, fy + 24, 96], target: [104, fy + 1, 66] },
        closeUp: { position: [126, fy + 18, 92], target: [108, fy + 1, 74] },
        wide: { position: [148, fy + 32, 112], target: [96, fy + 1, 58] },
        ending: { position: [132, fy + 24, 98], target: [104, fy + 1, 66] }
      },
      animationTargets: ['personnel', 'fireDoors', 'muster'],
      leftOverlay: {
        objective: 'Evacuate all non-emergency personnel to Muster Zone A',
        reason: 'Alarm active; fire doors sealing to isolate Zone-1 smoke spread',
        expectedResult: '10/10 factory staff, visitors, and wardens accounted for at Muster Zone A',
        responsibleSystem: 'Evacuation & Warden Protocol',
        aiConfidencePct: 98
      },
      rightOverlay: {
        liveExplanation:
          'Factory personnel continuously evacuate along pressurized exits to Muster Zone A.',
        whyItHappened:
          'E-Stop halted machinery; security escorted visitors and wardens swept zones.',
        systemResponded: 'Fire doors sealed Zone-1 portals; AGVs yielded safely in aisles.',
        aiDecision: 'Routed evacuees through pressurized Stair-A and East Exit corridors.',
        whatChanged: 'Muster Zone A fills smoothly as headcount reaches 10/10.',
        safetyImpact: 'All mobile workers cleared from hazard zones with zero collisions.'
      },
      voiceNarrationPlaceholder: `[Placeholder] Chapter 5: Workers shut down machinery and evacuate smoothly to the muster zone.`,
      completionCondition: 'Personnel reach Muster Zone A',
      transitionTarget: `${tpl.id}-ch-06`
    },
    {
      id: `${tpl.id}-ch-06`,
      index: 6,
      title: 'Fire Department Dispatched',
      subtitle: 'Exterior apparatus staging & police cordon',
      description:
        'Fire Engine 1, EMS Ambulance 4, and Police cordon secure the south campus apron.',
      estimatedDurationS: 7,
      tickStart: 22,
      tickEnd: 25.9,
      focusFloorId: null,
      cameraPreset: 'VehicleFollow',
      cameraShots: {
        opening: { position: [178, 32, 28], target: [120, 2, 72] },
        main: { position: [76, 26, 132], target: [64, 2, 92] },
        closeUp: { position: [44, 14, 114], target: [24, 1.5, 92] },
        wide: { position: [130, 34, 144], target: [70, 2, 92] },
        ending: { position: [96, 26, 128], target: [70, 4, 82] }
      },
      animationTargets: ['vehicles', 'police', 'ems'],
      leftOverlay: {
        objective: 'Stage suppression apparatus, ALS ambulance, and traffic cordon',
        reason: 'Box Alarm 901 confirmed; MetroTrauma Burn Bay 2 reserved',
        expectedResult: 'Unobstructed apparatus access and ALS trauma readiness on South Apron',
        responsibleSystem: 'Multi-Agency Dispatch Network',
        aiConfidencePct: 97
      },
      rightOverlay: {
        liveExplanation:
          'Fire Engine 1, EMS Rescue Ambulance 4, and Police Cordon coordinate outside.',
        whyItHappened: 'QNX Dispatch transmitted confirmed fire coordinates and victim telemetry.',
        systemResponded: 'POLICE-PERIM-01 cleared the SW gate; EMS-MEDIC-01 staged trauma care.',
        aiDecision: 'Synchronized ambulance ETA and hospital burn-bay reservation.',
        whatChanged: 'Emergency beacons active across South Staging Bays.',
        safetyImpact: 'Dedicated ingress/egress lanes established for rescue teams.'
      },
      voiceNarrationPlaceholder: `[Placeholder] Chapter 6: Fire apparatus, ambulance, and police units stage around the facility.`,
      completionCondition: 'Exterior cordon & EMS staging complete',
      transitionTarget: `${tpl.id}-ch-07`
    },
    {
      id: `${tpl.id}-ch-07`,
      index: 7,
      title: 'Robot Reconnaissance',
      subtitle: 'Autonomous thermal scout & AI route replanning',
      description:
        'RECON-BOT-01 enters Level 1 corridor, bypasses degraded GAS-201, and verifies safe routes.',
      estimatedDurationS: 7,
      tickStart: 26,
      tickEnd: 28.9,
      focusFloorId: tpl.floorId,
      cameraPreset: 'MissionFocus',
      cameraShots: {
        opening: { position: [96, 26, 128], target: [46, 8, 28] },
        main: { position: [68, 22, 54], target: [34, 7.5, 28] },
        closeUp: { position: [48, 14, 42], target: [34, 7.2, 28] },
        wide: { position: [84, 28, 66], target: [36, 7.5, 26] },
        ending: { position: [62, 20, 50], target: [32, 7.5, 26] }
      },
      animationTargets: ['robotScout', 'routes', 'aiTrace'],
      leftOverlay: {
        objective: 'Maintain live thermal mapping despite GAS-201 sensor degradation',
        reason: 'GAS-201 degraded under extreme heat; AI bypassed direct entry',
        expectedResult:
          'RECON-BOT-01 holds stand-off IR lock and saves 15s–38s on responder routes',
        responsibleSystem: 'AI Decision & Robotics Link',
        aiConfidencePct: 93
      },
      rightOverlay: {
        liveExplanation:
          'RECON-BOT-01 conducts autonomous thermal reconnaissance while AI replans routes.',
        whyItHappened: 'GAS-201 thermal stress triggered automatic robotic stand-off scouting.',
        systemResponded:
          'Robot telemetry linked at 42 Mbps; blocked North Portal bypassed via Stair-B.',
        aiDecision: 'Selected Pressurized Stair-B Spine (18% risk vs 94% North Portal, -38s ETA).',
        whatChanged: 'Safe navigation tubes updated dynamically on 3D and 2D maps.',
        safetyImpact: 'Zero blind firefighter entry into unverified thermal pockets.'
      },
      voiceNarrationPlaceholder: `[Placeholder] Chapter 7: Autonomous robot reconnaissance updates the hazard map and AI compares routes.`,
      completionCondition: 'Thermal recon & route replanning verified',
      transitionTarget: `${tpl.id}-ch-08`
    },
    {
      id: `${tpl.id}-ch-08`,
      index: 8,
      title: 'Fire Suppression',
      subtitle: 'Interior attack, deluge sprinklers & containment',
      description:
        'E1-LEAD and deluge sprinklers knock down peak HRR and protect Server Facility 202.',
      estimatedDurationS: 7,
      tickStart: 29,
      tickEnd: 31.9,
      focusFloorId: tpl.floorId,
      cameraPreset: 'AutoFollow',
      cameraShots: {
        opening: { position: [62, 20, 50], target: [26, 7.5, 24] },
        main: { position: [56, 20, 48], target: [24, 7.5, 22] },
        closeUp: { position: [42, 15, 38], target: [18, 7.5, 19] },
        wide: { position: [74, 26, 56], target: [30, 7.5, 22] },
        ending: { position: [58, 22, 48], target: [26, 7.5, 24] }
      },
      animationTargets: ['firefighters', 'sprinklers', 'fire', 'smoke'],
      leftOverlay: {
        objective: 'Contain fire origin and protect adjacent Server Facility 202',
        reason: 'Interior attack team staged with RIT-ALPHA backup and +35 Pa Stair-B',
        expectedResult: 'Fire front stabilized; E1-LEAD executes controlled egress after knockdown',
        responsibleSystem: 'Suppression Crew & Sprinkler Plant',
        aiConfidencePct: 95
      },
      rightOverlay: {
        liveExplanation:
          'Firefighters deploy interior suppression alongside active deluge sprinklers.',
        whyItHappened:
          'Coordinated hose-line attack and roof smoke extraction curb thermal spread.',
        systemResponded: 'L2-VENT bypassed SMK-301 conflict via CAM-302 optical verification.',
        aiDecision: 'Maintained continuous SCBA margin monitoring and clean retreat corridor.',
        whatChanged: 'E1-LEAD transitions cleanly along Stair-B spine as suppression hits 90%.',
        safetyImpact: 'Adjacent server and production wings preserved without structural breach.'
      },
      voiceNarrationPlaceholder: `[Placeholder] Chapter 8: Firefighters advance interior suppression while sprinklers contain the fire.`,
      completionCondition: 'Fire front stabilized for extraction',
      transitionTarget: `${tpl.id}-ch-09`
    },
    {
      id: `${tpl.id}-ch-09`,
      index: 9,
      title: 'Victim Rescue',
      subtitle: '8-stage extraction, ALS triage & hospital transfer',
      description:
        'E1-RESCUE extracts Occupant-01 from Lab 201 to South ALS Triage Bay for hospital transfer.',
      estimatedDurationS: 8,
      tickStart: 32,
      tickEnd: 35.9,
      focusFloorId: tpl.floorId,
      cameraPreset: 'IncidentFocus',
      cameraShots: {
        opening: { position: [58, 22, 48], target: [26, 7.5, 24] },
        main: { position: [102, 24, 84], target: [76, 3, 56] },
        closeUp: { position: [138, 16, 110], target: [118, 1, 90] },
        wide: { position: [148, 26, 120], target: [112, 2, 86] },
        ending: { position: [142, 22, 116], target: [118, 1, 90] }
      },
      animationTargets: ['occupants', 'firefighters', 'ems'],
      leftOverlay: {
        objective: 'Complete victim extraction, ALS airway care, and hospital transfer',
        reason: 'Occupant-01 cleared from Lab 201 to EMS-MEDIC-01 at South Triage Bay',
        expectedResult: '100% Rescue & Medical mission completion; MetroTrauma Burn Bay receiving',
        responsibleSystem: 'Rescue & EMS Triage Team',
        aiConfidencePct: 99
      },
      rightOverlay: {
        liveExplanation:
          'Trapped Occupant-01 is extracted, treated at ALS Triage, and dispatched to hospital.',
        whyItHappened:
          'E1-RESCUE reached Occupant-01 via pressurized Stair-B and stabilized airway.',
        systemResponded: 'EMS-MEDIC-01 initiated oxygen therapy and notified MetroTrauma-ER.',
        aiDecision: 'Completed Mission #1 Rescue and advanced child Mission #6 Medical to 100%.',
        whatChanged:
          'Occupant-01 lifecycle progressed Reached → Treated → Evacuated → HospitalTransfer.',
        safetyImpact: 'Zero fatalities; survivability restored from 25% critical to 92% stable.'
      },
      voiceNarrationPlaceholder: `[Placeholder] Chapter 9: The trapped occupant is rescued, treated at the ambulance bay, and dispatched to hospital.`,
      completionCondition: 'Victim evacuated & hospital transfer confirmed',
      transitionTarget: `${tpl.id}-ch-10`
    },
    {
      id: `${tpl.id}-ch-10`,
      index: 10,
      title: 'Recovery & Production Restart',
      subtitle: 'Cooling, ventilation, inspection & safe restart',
      description:
        'Post-incident cooling, smoke purge, robot sweep, power restoration, and worker return conclude the mission.',
      estimatedDurationS: 8,
      tickStart: 36,
      tickEnd: 39,
      focusFloorId: null,
      cameraPreset: 'Isometric',
      cameraShots: {
        opening: { position: [142, 22, 116], target: [96, 4, 62] },
        main: { position: [176, 72, 146], target: [70, 6, 42] },
        closeUp: { position: [130, 48, 108], target: [64, 7, 36] },
        wide: { position: [192, 82, 160], target: [70, 6, 42] },
        ending: { position: [184, 80, 154], target: [70, 6, 42] }
      },
      animationTargets: ['recovery', 'ventilation', 'fireCooling'],
      leftOverlay: {
        objective: 'Verify zero hotspots, restore 480V power, and clear facility restart',
        reason: 'Suppression complete; atmosphere and structural safety verified by RECON-BOT-01',
        expectedResult: '100% Recovery achieved; production lines and workers cleared to resume',
        responsibleSystem: 'Recovery & Safety Verification',
        aiConfidencePct: 100
      },
      rightOverlay: {
        liveExplanation:
          'Thermal cooling, smoke ventilation, robot inspection, and power restoration conclude the incident.',
        whyItHappened:
          'Automated exhaust cleared residual smoke while RECON-BOT-01 verified zero hotspots.',
        systemResponded:
          '480V main bus restored to 100%; 4 production lines and 10 workers cleared.',
        aiDecision: 'Signed deterministic Black Box FNV-1a audit log and archived incident.',
        whatChanged: 'Fire HRR & heat cells cooled 88%; Recovery status reached 100%.',
        safetyImpact: 'ASTRAFORGE AMC-01 returned to verified safe operational readiness.'
      },
      voiceNarrationPlaceholder: `[Placeholder] Chapter 10: Cooling, ventilation, inspection, and power restoration complete the mission.`,
      completionCondition: 'Recovery 100% complete',
      transitionTarget: null
    }
  ];
}

export const SCENARIO_CATALOG: readonly ScenarioDefinition[] = SCENARIO_TEMPLATES.map((tpl) => ({
  id: tpl.id,
  title: tpl.title,
  category: tpl.category,
  originZone: tpl.originZone,
  summary: `${tpl.category} emergency orchestration scenario originating in ${tpl.originZone}.`,
  chapters: buildChaptersForTemplate(tpl)
}));

export function getScenarioById(id: string): ScenarioDefinition {
  return SCENARIO_CATALOG.find((s) => s.id === id) ?? SCENARIO_CATALOG[0]!;
}
