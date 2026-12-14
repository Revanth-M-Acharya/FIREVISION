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
  readonly qnxCapabilityHighlight: string;
  readonly voiceScript: readonly string[];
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
      description: `QNX continuously validates all 18 facility sensor channels across ASTRAFORGE AMC-01 prior to ${tpl.title}.`,
      estimatedDurationS: 12,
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
        liveExplanation: `QNX continuously validates all sensor channels, power buses, and personnel beacons across ASTRAFORGE AMC-01.`,
        whyItHappened:
          'Deterministic 250 Hz scheduling keeps all 18 building and safety services synchronized within a 2 ms budget.',
        systemResponded:
          'Zero sensor faults; adaptive partitioning protects life-safety telemetry.',
        aiDecision: 'QNX maintains nominal baseline while pre-arming fault isolation watchdogs.',
        whatChanged:
          'Production lines and autonomous vehicles operate smoothly under QNX supervision.',
        safetyImpact: '100% real-time deadlines met; facility verified safe.'
      },
      qnxCapabilityHighlight:
        'Deterministic 250 Hz scheduling & adaptive partitioning protect critical services.',
      voiceScript: [
        'QNX continuously validates all sensor channels, power buses, and personnel beacons across ASTRAFORGE AMC-01.',
        'Adaptive partitioning guarantees that safety telemetry never competes with factory workloads.',
        'Every real-time deadline is met under two milliseconds as the shift runs normally.'
      ],
      voiceNarrationPlaceholder: `[Placeholder] Chapter 1: QNX continuously validates all sensor channels.`,
      completionCondition: 'Baseline shift tour completes',
      transitionTarget: `${tpl.id}-ch-02`
    },
    {
      id: `${tpl.id}-ch-02`,
      index: 2,
      title: 'Heat Anomaly Detected',
      subtitle: `Early telemetry spike in ${tpl.originZone}`,
      description: `QNX detects inconsistent thermal signatures via ${tpl.originSensor} in ${tpl.originZone}.`,
      estimatedDurationS: 13,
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
        liveExplanation: `QNX has identified an abnormal rise in temperature inside ${tpl.originZone}. Multiple independent sensors now agree this is not a false alarm.`,
        whyItHappened: tpl.anomalyCause,
        systemResponded:
          'QNX elevated polling priority and locked thermal camera tracking onto the anomaly.',
        aiDecision: 'QNX is preparing to take authoritative control before hazard escalation.',
        whatChanged: 'Thermal gradient turned amber while QNX cross-checks adjacent rooms.',
        safetyImpact: 'Early deterministic warning gained 14 seconds of evacuation lead time.'
      },
      qnxCapabilityHighlight: 'Deterministic scheduling prevented a delayed thermal alarm.',
      voiceScript: [
        `QNX has identified an abnormal rise in temperature inside ${tpl.originZone}.`,
        'Multiple independent sensors now agree that this is not a false alarm.',
        'The system is elevating priority and preparing to take authoritative control.'
      ],
      voiceNarrationPlaceholder: `[Placeholder] Chapter 2: QNX detects inconsistent thermal signatures in ${tpl.originZone}.`,
      completionCondition: 'Thermal anomaly isolated',
      transitionTarget: `${tpl.id}-ch-03`
    },
    {
      id: `${tpl.id}-ch-03`,
      index: 3,
      title: 'Smoke & Gas Detected',
      subtitle: 'Multi-sensor threshold exceedance',
      description:
        'QNX performs deterministic sensor fusion across smoke, gas, thermal, and camera streams.',
      estimatedDurationS: 13,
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
        liveExplanation:
          'QNX fuses smoke, CO gas, and thermal camera streams into a single verified world model.',
        whyItHappened:
          '2oo3 sensor voting rejected steam and EMI noise, confirming genuine combustion off-gassing.',
        systemResponded:
          'QNX raised world-model confidence to 99% and predicted corridor contamination.',
        aiDecision:
          'QNX queued Zone-1 isolation and fire-door closure before smoke reaches Stair-B.',
        whatChanged: 'Volumetric smoke expands into the spine as QNX tracks concentration live.',
        safetyImpact: 'Zero false alarms; deterministic evidence chain locked for command.'
      },
      qnxCapabilityHighlight:
        'Priority inheritance prevented sensor fusion deadlock under burst load.',
      voiceScript: [
        'QNX performs deterministic sensor fusion across smoke, gas, and thermal camera channels.',
        'Two-out-of-three voting rejects false alarms and locks confidence at ninety-nine percent.',
        'QNX now predicts smoke migration and prepares compartment isolation.'
      ],
      voiceNarrationPlaceholder: `[Placeholder] Chapter 3: QNX performs deterministic sensor fusion.`,
      completionCondition: 'Multi-sensor cross-validation complete',
      transitionTarget: `${tpl.id}-ch-04`
    },
    {
      id: `${tpl.id}-ch-04`,
      index: 4,
      title: 'AI Confirms Fire & QNX Takeover',
      subtitle: 'Authoritative emergency mode activated',
      description:
        'QNX assumes command authority, locks HVAC, seals Fire Door FD-12, and halts 480V robotics.',
      estimatedDurationS: 14,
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
          'QNX has assumed authoritative emergency command. Zone-1 isolation, HVAC shutdown, and Fire Door FD-12 closure are executing.',
        whyItHappened:
          'Lithium thermal runaway confirmed; sealing FD-12 prevents corridor contamination within 42 seconds.',
        systemResponded:
          'QNX issued E-Stop to 480V robotics, recalled elevators, and pressurized Stair-B to +35 Pa.',
        aiDecision: 'Classified High Lithium Fire Risk and locked air handling to protect Level 2.',
        whatChanged: 'Emergency strobes pulse while fire doors seal the origin compartment.',
        safetyImpact: 'Cascade failure avoided; Stair-B clean airlock established.'
      },
      qnxCapabilityHighlight:
        'Fault containment & deterministic IPC avoided cascade HVAC/power failure.',
      voiceScript: [
        'QNX has assumed authoritative emergency command over the facility.',
        'To prevent smoke from contaminating the main spine within forty-two seconds, QNX seals Fire Door FD-12 and shuts down HVAC.',
        'Four-eighty-volt robotics are halted, elevators are recalled, and Stair-B is pressurized.'
      ],
      voiceNarrationPlaceholder: `[Placeholder] Chapter 4: QNX assumes command authority and isolates Zone 1.`,
      completionCondition: 'QNX takeover & E-Stop verified',
      transitionTarget: `${tpl.id}-ch-05`
    },
    {
      id: `${tpl.id}-ch-05`,
      index: 5,
      title: 'Factory Evacuation',
      subtitle: 'Coordinated worker egress & fire door sealing',
      description:
        'QNX computes the safest evacuation graph, clears bottlenecks, and guides workers to Muster Zone A.',
      estimatedDurationS: 14,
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
          'QNX computes the safest real-time evacuation graph and redirects workers around blocked corridors.',
        whyItHappened:
          'Corridor B thermal load exceeded safe egress; QNX dynamically rerouted civilians to Stair-A.',
        systemResponded: 'Animated green floor guides illuminated Stair-A and East Exit paths.',
        aiDecision:
          'Reserved West Staircase for incoming firefighters to eliminate counter-flow congestion.',
        whatChanged: 'Workers follow green evacuation arrows safely to Muster Zone A.',
        safetyImpact: '10/10 mobile personnel accounted for with zero egress collisions.'
      },
      qnxCapabilityHighlight:
        'IPC synchronized 18 building, lighting, and routing services in real time.',
      voiceScript: [
        'QNX computes the safest evacuation graph across all unobstructed exits.',
        'Because Corridor B is compromised, QNX illuminates green floor paths toward Stair-A and reserves the West Staircase for firefighters.',
        'All mobile personnel reach Muster Zone A without congestion.'
      ],
      voiceNarrationPlaceholder: `[Placeholder] Chapter 5: QNX computes the safest evacuation graph.`,
      completionCondition: 'Personnel reach Muster Zone A',
      transitionTarget: `${tpl.id}-ch-06`
    },
    {
      id: `${tpl.id}-ch-06`,
      index: 6,
      title: 'Fire Department Dispatched',
      subtitle: 'Exterior apparatus staging & police cordon',
      description:
        'QNX coordinates Fire Engine 1, EMS Ambulance 4, and Police perimeter units on the south apron.',
      estimatedDurationS: 13,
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
          'QNX coordinates external Fire, EMS, and Police units with live building telemetry before they step inside.',
        whyItHappened:
          'QNX transmitted confirmed fire coordinates, lithium hazard class, and trapped victim location.',
        systemResponded:
          'POLICE-PERIM-01 cleared the SW gate; EMS-MEDIC-01 staged ALS trauma care.',
        aiDecision: 'Synchronized ambulance ETA and reserved MetroTrauma Burn Bay 2.',
        whatChanged: 'Apparatus stage cleanly on the south apron with dedicated ingress lanes.',
        safetyImpact: 'Commanders arrive with full situational awareness instead of blind entry.'
      },
      qnxCapabilityHighlight:
        'RT latency remained below 2ms across multi-agency dispatch telemetry.',
      voiceScript: [
        'QNX coordinates arriving fire, ambulance, and police units before they enter the building.',
        'Responders receive the exact fire location, lithium hazard classification, and trapped victim coordinates.',
        'Dedicated ingress lanes are cleared on the south apron.'
      ],
      voiceNarrationPlaceholder: `[Placeholder] Chapter 6: QNX coordinates arriving responders.`,
      completionCondition: 'Exterior cordon & EMS staging complete',
      transitionTarget: `${tpl.id}-ch-07`
    },
    {
      id: `${tpl.id}-ch-07`,
      index: 7,
      title: 'Robot Reconnaissance',
      subtitle: 'Autonomous thermal scout & AI route replanning',
      description:
        'QNX maintains deterministic communication, isolates degraded GAS-201, and guides RECON-BOT-01.',
      estimatedDurationS: 14,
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
          'QNX isolates degraded sensor GAS-201 in its microkernel and maintains deterministic communication with RECON-BOT-01.',
        whyItHappened:
          'Extreme heat stressed GAS-201; microkernel fault isolation prevented the fault from crashing routing.',
        systemResponded:
          'QNX switched to robotic thermal overwatch and recalculated a pressurized Stair-B bypass.',
        aiDecision: 'Selected Stair-B Spine (18% risk vs 94% North Portal, saving 38 seconds).',
        whatChanged: 'Robot reconnaissance updates 3D safe navigation tubes in real time.',
        safetyImpact: 'Zero blind firefighter entry; fault contained without service interruption.'
      },
      qnxCapabilityHighlight: 'Microkernel isolated degraded GAS-201 fault with zero cascade.',
      voiceScript: [
        'QNX maintains deterministic communication even as heat degrades gas sensor GAS-201.',
        'Microkernel isolation contains the sensor fault while RECON-BOT-01 streams live thermal reconnaissance.',
        'QNX selects the pressurized Stair-B bypass, cutting thirty-eight seconds off responder entry.'
      ],
      voiceNarrationPlaceholder: `[Placeholder] Chapter 7: QNX maintains deterministic communication and guides robot scout.`,
      completionCondition: 'Thermal recon & route replanning verified',
      transitionTarget: `${tpl.id}-ch-08`
    },
    {
      id: `${tpl.id}-ch-08`,
      index: 8,
      title: 'Fire Suppression',
      subtitle: 'Interior attack, deluge sprinklers & containment',
      description:
        'QNX continuously re-evaluates thermal hazards while coordinating interior hoselines and deluge sprinklers.',
      estimatedDurationS: 14,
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
          'QNX continuously re-evaluates flashover risk while synchronizing interior attack crews and deluge sprinklers.',
        whyItHappened:
          'Coordinated 1,850 L/min deluge and twin hoselines curb thermal spread toward Server Room 202.',
        systemResponded: 'QNX monitored SCBA air margins and bypassed SMK-301 via CAM-302.',
        aiDecision: 'Maintained +35 Pa Stair-B clean airlock and verified safe retreat corridor.',
        whatChanged: 'Peak heat release rate drops steadily as suppression reaches 90%.',
        safetyImpact: 'Server Facility 202 and adjacent production lines preserved intact.'
      },
      qnxCapabilityHighlight:
        'Real-time deadlines 100% met under peak multi-crew suppression load.',
      voiceScript: [
        'QNX continuously re-evaluates flashover risk as firefighters and deluge sprinklers engage the seat of the fire.',
        'Every responder SCBA margin and thermal boundary is tracked deterministically.',
        'Heat release drops rapidly while Server Room 202 remains completely protected.'
      ],
      voiceNarrationPlaceholder: `[Placeholder] Chapter 8: QNX continuously re-evaluates hazards during suppression.`,
      completionCondition: 'Fire front stabilized for extraction',
      transitionTarget: `${tpl.id}-ch-09`
    },
    {
      id: `${tpl.id}-ch-09`,
      index: 9,
      title: 'Victim Rescue',
      subtitle: '8-stage extraction, ALS triage & hospital transfer',
      description:
        'QNX verifies suppression success and guides E1-RESCUE to extract Occupant-01 to EMS-MEDIC-01.',
      estimatedDurationS: 14,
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
          'QNX verifies suppression success and guides E1-RESCUE through the clear Stair-B airlock to extract Occupant-01.',
        whyItHappened:
          'QNX prioritized Occupant-01 as P1 Life Safety from tick 6 and kept Stair-B smoke-free.',
        systemResponded: 'EMS-MEDIC-01 initiated oxygen therapy and notified MetroTrauma Burn Bay.',
        aiDecision: 'Closed Rescue Mission #1 and Medical Mission #6 at 100% completion.',
        whatChanged:
          'Occupant-01 transitioned safely from trapped critical to stable hospital transfer.',
        safetyImpact: 'Zero fatalities; survivability restored from 25% critical to 92% stable.'
      },
      qnxCapabilityHighlight: 'Deterministic priority scheduling ensured P1 rescue never starved.',
      voiceScript: [
        'QNX verifies suppression success and guides Rescue Team Alpha through the pressurized Stair-B airlock.',
        'Trapped Occupant-01 is extracted and handed off directly to waiting EMS paramedics.',
        'Survivability is restored to ninety-two percent with zero fatalities.'
      ],
      voiceNarrationPlaceholder: `[Placeholder] Chapter 9: QNX verifies suppression and guides victim rescue.`,
      completionCondition: 'Victim evacuated & hospital transfer confirmed',
      transitionTarget: `${tpl.id}-ch-10`
    },
    {
      id: `${tpl.id}-ch-10`,
      index: 10,
      title: 'Recovery & Production Restart',
      subtitle: 'Cooling, ventilation, inspection & safe restart',
      description:
        'QNX validates thermal cooling, purges smoke, restores 480V power, and archives the signed Black Box log.',
      estimatedDurationS: 16,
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
          'QNX validates thermal cooling, clears residual smoke, restores 480V power, and archives the signed mission log.',
        whyItHappened:
          'RECON-BOT-01 thermal sweep confirmed zero hotspots while roof exhaust purged remaining smoke.',
        systemResponded:
          '480V main bus restored to 100%; 4 production lines and 10 workers cleared to return.',
        aiDecision:
          'QNX signed the deterministic Black Box FNV-1a audit log and completed the mission.',
        whatChanged: 'Heat cells cooled 88%; facility posture returned to verified safe readiness.',
        safetyImpact:
          'QNX understood, reasoned, coordinated, and guaranteed deterministic life safety.'
      },
      qnxCapabilityHighlight:
        '100% real-time deadlines met from detection through verified recovery.',
      voiceScript: [
        'QNX validates thermal cooling, purges residual smoke, and confirms zero hotspots with RECON-BOT-01.',
        'Four-eighty-volt power is restored and the Black Box audit trail is cryptographically sealed.',
        'QNX did not simply monitor the incident — QNX understood, reasoned, and guaranteed deterministic execution.'
      ],
      voiceNarrationPlaceholder: `[Placeholder] Chapter 10: QNX validates recovery and archives the mission.`,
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
