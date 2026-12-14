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

const SCENARIO_01_VOICE_SCRIPTS: readonly (readonly string[])[] = [
  [
    'The factory is running normally, with robots, machines, and workers operating together.',
    'Behind every operation, QNX quietly watches every critical safety system.',
    'Even at full production, the building is always ready for an emergency.'
  ],
  [
    'A battery inside Thermal Lab 201 suddenly begins to overheat.',
    'The rising temperature is detected within seconds.',
    'QNX immediately recognizes the danger before anyone inside can see it.'
  ],
  [
    'Smoke begins filling the laboratory as dangerous gases are released.',
    'Multiple sensors confirm the fire is real.',
    'QNX predicts where the smoke will spread next and prepares the building to respond.'
  ],
  [
    'The fire is now confirmed.',
    'QNX instantly locks the affected area, stops ventilation, and protects safe escape routes.',
    'Every life-saving system responds together without hesitation.'
  ],
  [
    'Workers immediately begin leaving the building.',
    'QNX guides everyone toward the safest exits while keeping firefighters a clear path inside.',
    'The evacuation remains calm, fast, and fully organized.'
  ],
  [
    'Firefighters and medical teams arrive already knowing exactly where to go.',
    'Every important detail has already been shared before they enter.',
    'They move directly toward the emergency without wasting valuable time.'
  ],
  [
    'A scout robot moves ahead where conditions are becoming too dangerous for people.',
    'Even after one sensor fails, the live picture never disappears.',
    'QNX keeps responders safely informed throughout the operation.'
  ],
  [
    'Fire crews begin attacking the flames from multiple directions.',
    'Water systems and firefighters work together to stop the fire from spreading.',
    'Within minutes, the fire begins to collapse under control.'
  ],
  [
    'Rescue teams safely reach the trapped technician.',
    'Medical crews are already waiting outside to provide immediate treatment.',
    'Everyone is evacuated safely with no loss of life.'
  ],
  [
    'The fire is completely extinguished and every remaining hotspot is inspected.',
    'QNX safely restores power only after the building is confirmed secure.',
    'From the first warning to the final recovery, every decision helped protect lives.'
  ]
];

const SCENARIO_02_VOICE_SCRIPTS: readonly (readonly string[])[] = [
  [
    'Production is running normally inside Chemical Lab 202, where automated systems handle sensitive industrial chemicals.',
    'Every storage tank, valve, and air sensor is monitored continuously by QNX without interrupting production.',
    'The factory operates efficiently while safety remains active in the background.'
  ],
  [
    'A pressure drop is detected inside one chemical transfer pipeline.',
    'Gas sensors confirm a hazardous chemical is escaping into the laboratory.',
    'Within milliseconds, QNX classifies the event and raises a high-priority containment alert.'
  ],
  [
    'Multiple gas sensors verify the leak while air quality begins to deteriorate.',
    'QNX confirms the hazard using independent sensor data instead of relying on a single detector.',
    'The system predicts how the toxic gas could spread through the facility.'
  ],
  [
    'QNX immediately seals Chemical Lab 202 to stop the leak from spreading.',
    'Ventilation is reconfigured to contain contaminated air inside the affected laboratory.',
    'Nearby production equipment enters a safe shutdown while emergency systems remain fully operational.'
  ],
  [
    'Employees are guided away from contaminated areas using safe evacuation routes.',
    'QNX continuously updates exit paths as air quality changes throughout the building.',
    'Everyone reaches the assembly area safely while the hazard remains isolated.'
  ],
  [
    'HazMat teams, firefighters, and emergency medical crews arrive with full situational awareness.',
    'Responders already know the chemical involved, its hazards, and the safest entry route.',
    'Valuable response time is saved before anyone enters the building.'
  ],
  [
    'Instead of sending people into the contaminated zone, a reconnaissance robot enters first.',
    'It maps gas concentration, confirms the leak location, and checks surrounding equipment.',
    'QNX provides responders with a live hazard map while keeping personnel out of danger.'
  ],
  [
    'Automated valves close to isolate the damaged pipeline.',
    'Exhaust systems safely remove contaminated air while filtration units begin purification.',
    'Gas levels steadily decrease as the laboratory returns to a safe condition.'
  ],
  [
    'Workers exposed to the chemical receive immediate medical assessment.',
    'Decontamination procedures begin before patients are transferred for further treatment.',
    'The incident is resolved without any loss of life or secondary contamination.'
  ],
  [
    'Air quality sensors confirm the laboratory is completely safe to re-enter.',
    'QNX restores factory operations only after every safety requirement has been verified.',
    'Every action is permanently recorded, providing a complete audit trail for future review.'
  ]
];

const SCENARIO_03_VOICE_SCRIPTS: readonly (readonly string[])[] = [
  [
    'Electrical Room 111 quietly powers every production line across the facility.',
    'Behind every machine, QNX continuously monitors power quality, temperature, and electrical health.',
    'While production runs normally, critical safety systems remain ready for any fault.'
  ],
  [
    'An abnormal rise in temperature is detected inside the main switchgear.',
    'Electrical sensors report unstable current, indicating an equipment failure.',
    'QNX immediately classifies the fault before it can develop into a larger emergency.'
  ],
  [
    'Smoke begins to escape as an arc flash ignites inside the switchgear cabinet.',
    'Multiple sensors confirm the event while thermal cameras locate the source precisely.',
    'QNX instantly identifies the affected electrical section and limits the danger to one room.'
  ],
  [
    'QNX disconnects power to the damaged electrical circuit within moments.',
    'Critical safety systems continue operating while non-essential equipment shuts down safely.',
    'The electrical fire is isolated without interrupting the entire factory.'
  ],
  [
    'Employees are directed away from Electrical Room 111 using the safest available exits.',
    'Hazardous electrical areas are automatically blocked from evacuation routes.',
    'Everyone reaches the assembly point safely while emergency crews prepare to enter.'
  ],
  [
    'Firefighters and emergency crews arrive knowing the exact electrical equipment involved.',
    'They receive live information about isolated circuits and remaining energized zones.',
    'Responders can begin work immediately without wasting valuable time.'
  ],
  [
    'Before firefighters enter, a robotic scout inspects the electrical room.',
    'It searches for remaining hotspots, damaged equipment, and hidden fire risks.',
    'QNX streams live thermal data so responders always know what lies ahead.'
  ],
  [
    'Firefighters suppress the electrical fire only after power isolation is confirmed.',
    'QNX continuously monitors temperatures to ensure the fire cannot reignite.',
    'Heat levels fall steadily as the equipment is brought under control.'
  ],
  [
    'Engineers verify that damaged equipment is completely de-energized.',
    'Final thermal inspections confirm no hidden hotspots remain.',
    'The electrical room is declared safe for maintenance and recovery.'
  ],
  [
    'After every inspection is complete, QNX restores power in carefully controlled stages.',
    'Production resumes while every electrical system continues to be monitored.',
    'A complete audit log records every action taken throughout the incident.'
  ]
];

const SCENARIO_04_VOICE_SCRIPTS: readonly (readonly string[])[] = [
  [
    'Everything is running normally across Server Facility 202 as production systems, industrial controllers, and data services operate together.',
    'Behind every machine, QNX continuously monitors power, temperature, and system health without interrupting operations.',
    'The factory performs at full capacity while critical safety systems remain ready for any emergency.'
  ],
  [
    'A rack inside Server Facility 202 begins heating faster than expected.',
    'Independent thermal sensors confirm the abnormal rise before equipment reaches a dangerous condition.',
    'QNX immediately elevates the event, giving the response system valuable time to act before the situation escalates.'
  ],
  [
    'Moments later, smoke sensors detect the first signs of combustion inside the server room.',
    'QNX confirms the emergency by validating thermal and smoke data together instead of trusting a single sensor.',
    'The fire is accurately located, allowing containment to begin before it spreads through the facility.'
  ],
  [
    'The fire is confirmed, and multiple emergency systems request immediate processor time together.',
    'QNX instantly prioritizes every life-critical operation without delaying any essential task.',
    'Power is isolated, ventilation shuts down, fire doors close, and the server room is safely contained.'
  ],
  [
    'Employees are guided away from the affected area before smoke reaches nearby workspaces.',
    'QNX continuously updates evacuation routes, directing everyone toward the safest available exits.',
    'Personnel reach the assembly point safely while emergency responders receive unrestricted access.'
  ],
  [
    'Fire engines, ambulance crews, and police units arrive already knowing where the fire started.',
    'Live building intelligence shows responders the exact room, equipment involved, and safest entry route.',
    'Instead of searching for information, crews begin responding immediately.'
  ],
  [
    'Before firefighters enter, a reconnaissance robot moves inside the server room.',
    'It streams live thermal images while identifying hotspots and safe access paths.',
    'QNX delivers this information directly to rescue teams, reducing risk before entry.'
  ],
  [
    'A clean-agent suppression system activates immediately to extinguish the electrical fire without damaging critical servers.',
    'Firefighters monitor the operation while QNX continuously tracks temperatures and system conditions.',
    'The flames are rapidly contained, preventing damage from spreading beyond the affected equipment.'
  ],
  [
    'Once conditions are safe, firefighters perform a final search of the server room.',
    'QNX confirms safe access routes and continuously monitors environmental conditions throughout the rescue.',
    'The facility is secured with no casualties and no further risk to responders.'
  ],
  [
    'Cooling systems restore stable operating temperatures while every affected area is carefully inspected.',
    'QNX verifies that power, environmental conditions, and safety systems have all returned to normal before restarting operations.',
    'Every event is permanently recorded, creating a complete audit trail from detection to recovery.'
  ]
];

const SCENARIO_05_VOICE_SCRIPTS: readonly (readonly string[])[] = [
  [
    'Warehouse operations are running smoothly as forklifts, automated vehicles, and workers move inventory across the facility.',
    'Behind every movement, QNX continuously monitors equipment, power systems, and safety sensors without slowing operations.',
    'The warehouse stays productive while critical safety systems remain ready for any emergency.'
  ],
  [
    'A storage rack begins showing an unusual rise in temperature.',
    'Multiple thermal sensors confirm the increase before visible flames appear.',
    'QNX immediately classifies the event as a developing fire risk and begins emergency coordination.'
  ],
  [
    'Smoke detectors activate as the first signs of fire spread through the storage aisle.',
    'QNX validates thermal and smoke data together to eliminate false alarms.',
    'The exact location of the fire is confirmed within seconds, allowing rapid containment.'
  ],
  [
    'The warehouse fire is confirmed as multiple emergency systems activate together.',
    'QNX immediately prioritizes every life-critical task without delaying any emergency response.',
    'Fire doors close, conveyor systems stop safely, and ventilation isolates the affected storage zone.'
  ],
  [
    'Workers are guided safely away from the burning storage area.',
    'QNX continuously updates evacuation routes as smoke spreads through nearby aisles.',
    'Everyone reaches the assembly point safely while firefighters receive a clear path inside.'
  ],
  [
    'Fire engines and emergency crews arrive with complete knowledge of the incident.',
    'Live building intelligence identifies the exact warehouse aisle, fire location, and safest access route.',
    'Response teams move directly toward the emergency without wasting valuable time.'
  ],
  [
    'A reconnaissance robot enters the warehouse before firefighters move deeper inside.',
    'It scans storage racks, maps heat intensity, and identifies safe approach paths around the fire.',
    'QNX continuously shares live thermal intelligence with every responding team.'
  ],
  [
    'Firefighters attack the warehouse fire while overhead sprinkler systems operate together.',
    'QNX monitors fire growth, water coverage, and surrounding temperatures in real time.',
    'The flames are rapidly contained before they spread across nearby storage racks.'
  ],
  [
    'Firefighters complete a final search across the warehouse after the fire is brought under control.',
    'QNX continuously verifies safe environmental conditions while guiding rescue teams through every storage aisle.',
    'The warehouse is cleared safely with no casualties and no remaining danger.'
  ],
  [
    'Thermal inspections confirm that every hotspot has been fully extinguished.',
    'QNX restores warehouse operations only after every safety system has been verified.',
    'Every decision made during the emergency is permanently recorded for future review and compliance.'
  ]
];

const SCENARIO_06_VOICE_SCRIPTS: readonly (readonly string[])[] = [
  [
    'Inside Astraforge AMC-01, robotic arms, autonomous vehicles, and engineers work together with perfect timing.',
    'Behind every movement, QNX continuously monitors every robot, safety sensor, and control network in real time.',
    'Even during full-speed production, every safety system remains isolated and ready to respond instantly.'
  ],
  [
    'Suddenly, one robotic arm begins moving outside its expected operating pattern inside Robotics Cell Line A.',
    'Position sensors, motor feedback, and controller diagnostics all confirm that the motion is abnormal.',
    'QNX immediately elevates the event before a minor fault can become a major accident.'
  ],
  [
    'Within seconds, neighboring robots report unexpected movement while proximity sensors detect an imminent collision.',
    'Instead of reacting to a single sensor, QNX validates the hazard using multiple independent safety channels.',
    'The system predicts the collision path and begins protecting surrounding equipment before impact occurs.'
  ],
  [
    'As multiple control requests arrive simultaneously, QNX immediately takes control of the emergency response.',
    'Emergency Stop commands receive the highest execution priority while non-critical production tasks are suspended.',
    'The affected robotic cell powers down safely, nearby machines stop in sequence, and safety barriers secure the area.'
  ],
  [
    'Workers near the robotic cell are immediately guided away from the restricted zone.',
    'QNX dynamically updates evacuation routes to keep personnel away from moving equipment.',
    'Every employee reaches a safe assembly area while emergency responders gain unrestricted access.'
  ],
  [
    'Factory emergency teams, medical responders, and maintenance engineers arrive fully informed before entering the scene.',
    'QNX provides the exact robot involved, collision location, equipment status, and worker locations.',
    'Responders begin their operation immediately without spending valuable time investigating the incident.'
  ],
  [
    'A scout robot enters the isolated work cell while responders remain outside the danger zone.',
    'Live cameras, thermal imaging, and equipment diagnostics confirm structural damage and verify that all motion has stopped.',
    'QNX continuously updates responders with real-time information while maintaining complete isolation of the affected cell.'
  ],
  [
    'Maintenance crews safely isolate damaged equipment while QNX supervises every electrical and mechanical lockout.',
    'Nearby production cells continue operating independently without affecting the emergency response.',
    'The damaged robotic system is fully secured while the rest of the factory remains operational.'
  ],
  [
    'Medical personnel reach the injured technician using the safest available access route.',
    'QNX confirms that every hazardous machine remains locked before rescue operations begin.',
    'The injured worker is safely transferred for treatment while the incident area remains completely secure.'
  ],
  [
    'Engineers inspect every robotic system before restarting production inside Robotics Cell Line A.',
    'QNX verifies every safety circuit, confirms system integrity, and records every action inside a tamper-proof audit log.',
    'Once every safety requirement has been satisfied, production resumes with confidence and complete traceability.'
  ]
];

const SCENARIO_07_VOICE_SCRIPTS: readonly (readonly string[])[] = [
  [
    'Inside Astraforge AMC-01, thermal testing equipment operates alongside engineers and automated production systems.',
    'QNX continuously supervises pressure vessels, temperature sensors, power systems, and safety interlocks across the testing bay.',
    'While experiments continue uninterrupted, every safety system remains isolated and prepared to react instantly.'
  ],
  [
    'During a thermal stress test, pressure and temperature inside a test chamber begin rising faster than expected.',
    'Independent sensors confirm the abnormal readings, eliminating the possibility of a faulty instrument.',
    'QNX immediately escalates the event, providing valuable time before conditions become critical.'
  ],
  [
    'Gas detectors, thermal cameras, and pressure sensors all indicate that the chamber is approaching a dangerous overpressure condition.',
    'Rather than relying on a single warning, QNX validates the threat using multiple independent safety systems.',
    'The platform predicts the blast risk and begins preparing the facility before the explosion occurs.'
  ],
  [
    'Within milliseconds, an overpressure explosion occurs inside Thermal Testing Bay 201.',
    'QNX immediately prioritizes life-critical tasks, activating emergency shutdowns while isolating damaged systems from the rest of the factory.',
    'Fire doors close, electrical power is isolated, ventilation is reconfigured, and emergency alarms activate in a fully deterministic sequence.'
  ],
  [
    'Workers are directed away from damaged corridors as debris and smoke limit normal evacuation routes.',
    'QNX dynamically calculates the safest available exits while preventing people from entering unstable areas.',
    'Every employee reaches the designated assembly point without interfering with incoming responders.'
  ],
  [
    'Firefighters, rescue teams, and emergency medical crews arrive with complete knowledge of the explosion site.',
    'QNX provides the exact blast location, structural status, hazardous materials, and the last known locations of affected workers.',
    'Responders begin rescue operations immediately instead of losing time assessing the situation.'
  ],
  [
    'A scout robot enters the damaged testing bay before rescue personnel move inside.',
    'Live thermal imaging, structural analysis, and environmental sensors identify remaining fire hazards and unstable equipment.',
    'QNX continuously updates responders with real-time hazard information while keeping personnel out of unnecessary danger.'
  ],
  [
    'Fire crews suppress remaining fires while engineers isolate damaged pressure systems and electrical equipment.',
    'QNX coordinates suppression systems, ventilation control, and structural monitoring simultaneously.',
    'Fire intensity rapidly decreases while nearby production areas remain fully protected.'
  ],
  [
    'Rescue teams safely reach injured workers after QNX verifies that secondary explosion risks have been eliminated.',
    'Medical crews stabilize victims while structural monitoring continues throughout the operation.',
    'Every casualty is evacuated safely without exposing responders to additional hazards.'
  ],
  [
    'Engineers inspect every pressure vessel, structural support, and safety system before restarting operations.',
    'QNX verifies the integrity of every critical subsystem and securely records every emergency decision in a tamper-proof audit log.',
    'Only after every safety requirement is satisfied does production safely resume.'
  ]
];

const SCENARIO_08_VOICE_SCRIPTS: readonly (readonly string[])[] = [
  [
    'Inside Synthesis Lab 305, chemical synthesis and automated production systems operate at full capacity.',
    'Behind every process, QNX continuously monitors gas lines, pressure valves, and air quality sensors without slowing production.',
    'Even under heavy factory load, every life-safety system stays isolated and ready to respond instantly.'
  ],
  [
    'A sudden pressure drop and rising gas concentration appear inside Synthesis Lab 305.',
    'Multiple independent sensors detect the abnormal readings before a visible plume can form.',
    'QNX immediately elevates task priority, gaining fourteen critical seconds of early warning.'
  ],
  [
    'Gas sensors, air quality monitors, and pressure detectors confirm a toxic release is underway.',
    'QNX cross-checks all three sensor feeds to reach ninety-nine percent confidence before declaring an emergency.',
    'The system immediately predicts where the toxic plume will drift next across the facility.'
  ],
  [
    'With the gas leak confirmed, multiple emergency systems request immediate control at the same instant.',
    'Through deterministic scheduling, QNX guarantees life-critical tasks execute first without delay.',
    'Isolation valves shut, fire doors seal, ventilation reconfigures, and nearby production stops safely.'
  ],
  [
    'Workers are guided away from contaminated corridors as the toxic plume expands.',
    'Green evacuation paths update dynamically in real time while a clean route is reserved for incoming responders.',
    'Every employee reaches the outdoor muster zone safely without crossing hazardous air.'
  ],
  [
    'HazMat teams, firefighters, paramedics, and police units arrive on scene with full situational awareness.',
    'Before entering, responders already know the exact room, gas type, hazard zone, and trapped victim location.',
    'Crews deploy immediately instead of losing critical minutes investigating.'
  ],
  [
    'A scout robot enters the contaminated wing first to map the toxic plume, oxygen levels, and gas concentration.',
    'When a corridor gas sensor degrades, QNX cleanly isolates the fault so the command view never fails.',
    'The robot continues supplying live intelligence, keeping responders safely informed.'
  ],
  [
    'Main isolation valves lock shut as exhaust fans establish negative pressure inside Synthesis Lab 305.',
    'High-capacity filtration units scrub contaminated air while QNX continuously tracks gas concentration.',
    'The toxic leak is fully contained while adjacent production areas remain safe and operational.'
  ],
  [
    'Rescue teams enter through the clean pressurized route and locate the exposed technician immediately.',
    'Paramedics begin immediate treatment outside before transferring the patient for hospital care.',
    'Every worker is accounted for and rescued safely with zero fatalities.'
  ],
  [
    'The scout robot verifies zero gas, safe oxygen levels, and a clean atmosphere throughout the laboratory.',
    'QNX restores normal ventilation, resumes production safely, and seals an immutable audit log of every action.',
    'When every second mattered, QNX transformed a toxic plume into a controlled recovery while protecting every life.'
  ]
];

const SCENARIO_09_VOICE_SCRIPTS: readonly (readonly string[])[] = [
  [
    'Inside Medical Bay 301, trained technicians maintain first-aid readiness and monitor workforce health while automated production lines run steadily across Astraforge AMC-01.',
    'Behind every daily operation, QNX continuously supervises biometric telemetry, emergency call stations, and critical life-safety infrastructure without interrupting factory workflows.',
    'Even while heavy machinery operates at full capacity, medical response channels remain isolated, responsive, and prepared for any sudden crisis.'
  ],
  [
    'Inside Medical Bay 301, a worker suddenly collapses with signs of cardiac arrest and acute trauma during a routine equipment check.',
    'A wearable biometric sensor, nearby staff, and an emergency call button trigger a high-priority medical alert within fractions of a second.',
    'QNX immediately elevates the medical incident above routine factory tasks, ensuring life-critical response begins without losing precious seconds.'
  ],
  [
    'Rather than relying on a single trigger, QNX cross-checks wearable heart-rate telemetry, emergency button input, and live camera analytics together.',
    'Biometric monitors and on-site staff confirmation verify the severe medical collapse while filtering out accidental button presses or false alerts.',
    'Within moments, the platform confirms the exact nature and location of the emergency so medical teams can act with certainty.'
  ],
  [
    'Once the medical emergency is confirmed, QNX initiates a coordinated facility response across alarms, access doors, and control room displays.',
    'The system highlights the nearest automated external defibrillator, unlocks priority corridor doors, and dispatches the internal medical response team.',
    'Nearby equipment pauses safely where needed so responders can move freely through Medical Bay 301 under deterministic timing.'
  ],
  [
    'Non-essential workers near Medical Bay 301 are guided calmly away from the incident zone to keep hallways clear for medical crews.',
    'QNX updates directional exit paths in real time while reserving the fastest unobstructed corridor exclusively for incoming emergency responders.',
    'Active crowd management prevents bottlenecks around the patient while keeping every surrounding team safe and accounted for.'
  ],
  [
    'The factory medical team, an advanced life-support ambulance, and external paramedics are dispatched simultaneously with complete live incident intelligence.',
    "Before entering the building, responders already receive the patient's exact location, vital status, facility floor layout, and fastest access route.",
    'Continuous live updates keep arriving crews informed at every turn, eliminating delays once they reach the factory gate.'
  ],
  [
    'An autonomous delivery robot immediately navigates toward Medical Bay 301 carrying an automated external defibrillator and a full emergency trauma kit.',
    'As it moves ahead of incoming paramedics, the robot clears pathway obstacles, streams live video, and delivers vital medical supplies.',
    "QNX coordinates the robot's route in real time, placing life-saving equipment beside the patient minutes before the ambulance crew arrives."
  ],
  [
    'Trained medical responders begin immediate cardiopulmonary resuscitation, defibrillator deployment, oxygen support, and trauma stabilization beside the collapsed worker.',
    'Continuous patient monitoring tracks heart rhythm and bleeding control while paramedics coordinate every step with the facility command room.',
    'Throughout treatment, QNX supervises surrounding environmental and equipment safety so the medical team can focus entirely on saving the patient.'
  ],
  [
    'Once vital signs stabilize, paramedics carefully transfer the patient onto a stretcher and load them into the waiting ambulance.',
    'Continuous monitoring continues inside the vehicle as QNX notifies the receiving hospital and transmits digital medical records ahead of arrival.',
    'With the patient safely en route to advanced trauma care, the rest of the factory returns to controlled operations.'
  ],
  [
    'With the medical emergency resolved, facility supervisors complete full personnel accountability and review every response step inside Medical Bay 301.',
    'Teams inspect medical kits, restock defibrillator stations, and validate surrounding equipment safety before QNX clears the area for normal work.',
    'Every action, timestamp, and clinical handoff is stored in a tamper-proof audit log before routine production safely resumes.'
  ]
];

const SCENARIO_10_VOICE_SCRIPTS: readonly (readonly string[])[] = [
  [
    'Inside Pump & Coolant Plant 108, high-capacity industrial pumps steadily circulate chilled coolant through pipelines feeding every production line across Astraforge AMC-01.',
    'Behind the scenes, QNX continuously monitors line pressure, flow rates, pump health, and electrical panel stability without interrupting normal manufacturing output.',
    'Even while thousands of liters move through the plant each minute, infrastructure protection channels remain isolated and ready for any rupture.'
  ],
  [
    'Without warning, a sudden pressure drop signals that a high-pressure coolant pipe or industrial water main has ruptured inside Pump & Coolant Plant 108.',
    'Pressure sensors, ultrasonic flow meters, and floor leak detectors identify the abnormal water discharge within milliseconds as thousands of liters begin spreading.',
    'QNX immediately elevates the incident priority above routine operations, gaining critical seconds before rising water reaches nearby electrical switchgear.'
  ],
  [
    'Rising floor water-level sensors, pressure transducers, flow meters, and pump telemetry all confirm an active, rapidly expanding flood inside the plant.',
    'Rather than reacting to a single faulty gauge, QNX cross-checks multiple independent water and pump feeds to verify the rupture cleanly.',
    "Within moments, the platform calculates the expected flood path and identifies every electrical panel and machine lying in harm's way."
  ],
  [
    'With flooding confirmed, QNX initiates immediate containment across Pump & Coolant Plant 108 while simultaneously alerting the facility control room.',
    'Main isolation valves slam shut, damaged coolant pumps power down, and at-risk electrical circuits disconnect before water reaches live distribution panels.',
    'Automated flood barriers deploy around adjacent production corridors, confining the water surge deterministically before it can damage sensitive factory machinery.'
  ],
  [
    'Technicians inside Pump & Coolant Plant 108 are immediately guided away from rising water toward dry, elevated facility walkways.',
    'QNX updates evacuation pathways dynamically in real time while locking down corridors where standing water creates severe electrical shock hazards.',
    'Every worker reaches the designated assembly zone safely while leaving ground-level access lanes clear for arriving maintenance and emergency crews.'
  ],
  [
    'Maintenance crews, facility engineers, and emergency responders are dispatched simultaneously with complete live intelligence from inside the flooded plant.',
    'Before stepping onto the floor, teams already receive the exact rupture location, affected pumps, flooded zones, equipment status, and safest access route.',
    'Continuous live incident updates keep crews informed as water levels shift, eliminating guesswork before mitigation work begins.'
  ],
  [
    'Where deep water and energized equipment make human entry unsafe, an autonomous inspection robot moves into Pump & Coolant Plant 108 first.',
    'Equipped with depth sensors and waterproof cameras, it measures water levels, inspects damaged piping, identifies equipment hazards, and streams live video.',
    'The robot verifies that main isolation valves remain tightly sealed, giving engineers clear visual proof before anyone enters the flooded room.'
  ],
  [
    'High-capacity drainage pumps activate automatically to divert standing water away from critical power distribution panels and coolant manifolds.',
    'Engineers isolate the ruptured pipeline section while auxiliary pumps remove residual water and stabilize coolant loops for the rest of the factory.',
    'As water recedes, QNX coordinates electrical equipment inspections in real time so adjacent production lines remain safely protected.'
  ],
  [
    'Facility repair teams replace the ruptured pipe segment and verify structural integrity across every pump mount and floor drain.',
    'Once moisture sensors confirm the room is dry, engineers test and safely restore electrical distribution panels step by step.',
    'All remaining water is cleared and every mechanical and electrical check passes before the plant is cleared for restart.'
  ],
  [
    'Before production resumes, QNX verifies zero remaining flood risk, confirms repaired pipeline pressure, and validates electrical safety across every panel.',
    'Coolant pumps complete controlled load testing while every valve, flow meter, and safety interlock passes full operational validation.',
    'Only after every action is recorded in a complete, tamper-proof audit log does the facility return to normal production.'
  ]
];

const SCENARIO_VOICE_SCRIPT_OVERRIDES: Readonly<Record<string, readonly (readonly string[])[]>> = {
  'battery-lab-fire': SCENARIO_01_VOICE_SCRIPTS,
  'chemical-leak': SCENARIO_02_VOICE_SCRIPTS,
  'electrical-fire': SCENARIO_03_VOICE_SCRIPTS,
  'server-room-fire': SCENARIO_04_VOICE_SCRIPTS,
  'warehouse-fire': SCENARIO_05_VOICE_SCRIPTS,
  'robot-collision': SCENARIO_06_VOICE_SCRIPTS,
  explosion: SCENARIO_07_VOICE_SCRIPTS,
  'gas-leak': SCENARIO_08_VOICE_SCRIPTS,
  'medical-emergency': SCENARIO_09_VOICE_SCRIPTS,
  flood: SCENARIO_10_VOICE_SCRIPTS
};

function buildChaptersForTemplate(tpl: ScenarioTemplate): readonly ScenarioChapter[] {
  const [fx, fy, fz] = tpl.focusCoord;
  const chapters: ScenarioChapter[] = [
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
        'Inside Astraforge AMC-01, robots, forklifts, and crew move in steady rhythm.',
        'Behind the scenes, QNX watches every sensor and power line without ever slowing down.',
        'Even under full production load, life-safety checks stay isolated and protected.'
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
        `Inside ${tpl.originZone}, temperatures suddenly climb past normal limits.`,
        'Multiple sensors confirm this is no glitch — something is overheating fast.',
        'QNX immediately raises alert priority so the building gains fourteen critical extra seconds.'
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
        'Within moments, optical smoke detectors and gas sensors trip together.',
        'Instead of sounding a blind panic alarm, QNX cross-checks three feeds and hits ninety-nine percent certainty.',
        'It predicts where smoke will travel next and prepares to lock the danger inside one room.'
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
        'The emergency is confirmed, and several building systems demand the processor at the exact same instant.',
        'QNX immediately reorganizes execution so every life-critical task runs without delay.',
        'Fire Door FD-12 seals shut, airflow stops, robots halt safely, and clean rescue stairs pressurize.'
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
        'Workers need a clear path out before smoke reaches the main hallways.',
        'Because Corridor B is blocked, QNX lights safe green paths toward Stair-A and saves Stair-B for firefighters.',
        'All ten workers reach the outside assembly zone safely without congestion.'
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
        'Fire engines, paramedics, and police arrive on the south apron within moments.',
        'Before stepping inside, commanders see the exact fire room, hazard class, and trapped worker.',
        'Police clear the gate lane so responders move in fast with zero guesswork.'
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
        'Rising heat knocks out a corridor gas sensor — a fault that could blind an ordinary system.',
        'QNX isolates that failed sensor cleanly while our scout robot streams live thermal vision ahead.',
        'QNX guides crews through the clean stairwell bypass, saving thirty-eight precious seconds.'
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
        'Twin hose teams and sprinklers hit the fire together while QNX watches every air tank and heat zone.',
        'Live tracking keeps the rescue airlock clear and protects nearby critical servers.',
        'Heat drops rapidly as ninety percent of the blaze comes under control.'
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
        'With flames beaten back, Rescue Alpha enters through the clean pressurized stairwell.',
        'QNX guides the team straight to the trapped technician and hands off care to waiting paramedics.',
        'Survivability recovers to ninety-two percent with zero fatalities.'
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
        'Our scout robot confirms every hotspot is cool while roof exhaust clears the remaining smoke.',
        'QNX restores safe facility power and seals an unforgeable digital log of every decision.',
        'When every second counted, QNX did not just watch the crisis — it protected every life.'
      ],
      voiceNarrationPlaceholder: `[Placeholder] Chapter 10: QNX validates recovery and archives the mission.`,
      completionCondition: 'Recovery 100% complete',
      transitionTarget: null
    }
  ];
  const voiceOverride = SCENARIO_VOICE_SCRIPT_OVERRIDES[tpl.id];
  if (voiceOverride) {
    return chapters.map((ch, idx) => ({
      ...ch,
      voiceScript: voiceOverride[idx] ?? ch.voiceScript
    }));
  }
  return chapters;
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
