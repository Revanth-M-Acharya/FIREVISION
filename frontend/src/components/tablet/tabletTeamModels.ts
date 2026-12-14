import type { RadioTransmission } from '../../director/radio/radioTypes';
import type { ScenarioDefinition } from '../../director/ScenarioCatalog';
import { computeDynamicBuildingFireState } from '../../simulation/DynamicBuildingFireEngine';
import type { QnxOrchestrationState } from '../../simulation/QnxOrchestrationEngine';
import type { DigitalTwinSnapshot } from '../../types/snapshot';

export type TeamUnitId =
  | 'ALPHA TEAM'
  | 'BRAVO TEAM'
  | 'CHARLIE TEAM'
  | 'HAZMAT TEAM'
  | 'EMS TEAM'
  | 'POLICE'
  | 'SECURITY';

export type ResponderStatusKind =
  | 'READY'
  | 'MOVING'
  | 'SEARCHING'
  | 'CONTAINING'
  | 'SUPPRESSING'
  | 'RESCUING'
  | 'MEDICAL SUPPORT'
  | 'EVACUATING'
  | 'STANDBY'
  | 'OFFLINE';

export interface EmergencyResponder {
  readonly id: string;
  readonly callsign: string;
  readonly name: string;
  readonly rank: string;
  readonly role: string;
  readonly team: TeamUnitId;
  readonly floorId: number;
  readonly roomId: number;
  readonly roomLabel: string;
  readonly x: number;
  readonly z: number;
  readonly assignment: string;
  readonly currentObjective: string;
  readonly healthPct: number;
  readonly heartRateBpm: number;
  readonly bodyTempC: number;
  readonly scbaAirPct: number;
  readonly radioStatus: 'Clear' | 'TX Active' | 'Weak' | 'Offline';
  readonly equipment: readonly string[];
  readonly status: ResponderStatusKind;
  readonly etaS: number;
  readonly lastRadioTransmission: string;
  readonly lastSeenLabel: string;
  readonly missionTimeS: number;
  readonly missionHistory: readonly string[];
}

export type AssignmentQueueState =
  | 'Current Assignment'
  | 'Upcoming Assignment'
  | 'Completed Assignment'
  | 'Waiting'
  | 'Delayed'
  | 'Cancelled';

export interface TeamAssignmentItem {
  readonly id: string;
  readonly team: TeamUnitId;
  readonly title: string;
  readonly floorId: number;
  readonly zone: string;
  readonly queueState: AssignmentQueueState;
  readonly priority: string;
  readonly progressPct: number;
}

export type ResourceStockState = 'Available' | 'Reserved' | 'In Use' | 'Low Stock' | 'Unavailable';

export interface EmergencyResourceItem {
  readonly id: string;
  readonly name: string;
  readonly category: 'Medical' | 'Breathing' | 'Suppression' | 'HazMat' | 'Support';
  readonly available: number;
  readonly total: number;
  readonly unit: string;
  readonly status: ResourceStockState;
  readonly assignedTo: string;
}

export interface MedicalTimelineEntry {
  readonly id: string;
  readonly timeLabel: string;
  readonly summary: string;
  readonly severity: 'info' | 'warning' | 'critical' | 'success';
}

export interface MedicalOperationsState {
  readonly responderInjuries: number;
  readonly criticalPersonnel: number;
  readonly medicalTeamStatus: string;
  readonly treatmentProgressPct: number;
  readonly hospitalTransfers: number;
  readonly ambulanceStatus: string;
  readonly casualtyCount: number;
  readonly medicalTimeline: readonly MedicalTimelineEntry[];
}

export interface LiveTabletTelemetry {
  readonly personnelInside: number;
  readonly personnelEvacuated: number;
  readonly activeTeams: number;
  readonly criticalPersonnel: number;
  readonly avgAirRemainingPct: number;
  readonly medicalCases: number;
  readonly signalHealth: string;
  readonly qnxHealth: string;
  readonly sensorNetwork: string;
}

export interface TabletOperationsModel {
  readonly responders: readonly EmergencyResponder[];
  readonly assignments: readonly TeamAssignmentItem[];
  readonly resources: readonly EmergencyResourceItem[];
  readonly medical: MedicalOperationsState;
  readonly telemetry: LiveTabletTelemetry;
}

function clamp(val: number, min: number, max: number): number {
  return Math.max(min, Math.min(max, val));
}

function deriveStatusForPhase(
  team: TeamUnitId,
  tick: number,
  baseOffset: number
): ResponderStatusKind {
  if (tick < 2) return 'READY';
  if (tick < 8) return team === 'SECURITY' || team === 'POLICE' ? 'MOVING' : 'READY';
  if (team === 'SECURITY') return tick >= 14 && tick < 24 ? 'EVACUATING' : 'STANDBY';
  if (team === 'POLICE') return tick >= 12 ? 'CONTAINING' : 'MOVING';
  if (team === 'EMS TEAM') {
    if (tick >= 30) return 'MEDICAL SUPPORT';
    if (tick >= 18) return 'RESCUING';
    return 'STANDBY';
  }
  if (team === 'HAZMAT TEAM') {
    if (tick >= 29) return 'CONTAINING';
    if (tick >= 16) return 'SEARCHING';
    return 'MOVING';
  }
  if (team === 'CHARLIE TEAM') {
    if (tick >= 24) return 'SUPPRESSING';
    if (tick >= 14) return 'SEARCHING';
    return 'STANDBY';
  }
  if (tick >= 33) return 'RESCUING';
  if (tick >= 22 + (baseOffset % 2)) return 'SUPPRESSING';
  if (tick >= 14) return 'SEARCHING';
  return 'MOVING';
}

function channelForTeam(team: TeamUnitId): string {
  if (team === 'HAZMAT TEAM') return 'HAZMAT';
  if (team === 'EMS TEAM') return 'EMS';
  return team;
}

function roomLabelFor(snapshot: DigitalTwinSnapshot, roomId: number): string {
  return snapshot.building.rooms.find((r) => r.id === roomId)?.label ?? `Sector ${roomId}`;
}

export function buildTabletOperationsModel(
  snapshot: DigitalTwinSnapshot,
  scenario: ScenarioDefinition,
  chapterIndex: number,
  missionElapsedS: number,
  radioDelivered: readonly RadioTransmission[],
  qnx: QnxOrchestrationState
): TabletOperationsModel {
  const tick = snapshot.tick;
  const buildingFire = computeDynamicBuildingFireState(snapshot);

  const lastRadioByChannel = new Map<string, string>();
  for (const tx of radioDelivered) {
    lastRadioByChannel.set(tx.channel, `${tx.missionTimeLabel} — ${tx.transcript}`);
  }

  const f0 = snapshot.firefighters[0];
  const f1 = snapshot.firefighters[1];
  const f2 = snapshot.firefighters[2];

  const baseRoster: readonly {
    id: string;
    callsign: string;
    name: string;
    rank: string;
    role: string;
    team: TeamUnitId;
    floorId: number;
    roomId: number;
    baseX: number;
    baseZ: number;
    equipment: readonly string[];
    assignment: string;
    objective: string;
  }[] = [
    // ALPHA TEAM (4 Firefighters)
    {
      id: 'alpha-ff-01',
      callsign: 'ALPHA-01',
      name: 'Firefighter 01 (Lt. Miller)',
      rank: 'Lieutenant',
      role: 'Attack Nozzle Lead',
      team: 'ALPHA TEAM',
      floorId: f0?.floorId ?? (tick >= 10 ? 2 : 1),
      roomId: f0?.roomId ?? 201,
      baseX: f0 ? f0.position.x : 22 + Math.min(20, tick * 0.6),
      baseZ: f0 ? f0.position.z : 26,
      equipment: ['SCBA 300b', 'Thermal Imager', '38mm Fog Nozzle', 'UHF Radio'],
      assignment: `Primary Entry — ${scenario.originZone}`,
      objective: `Advance attack line into ${scenario.originZone}`
    },
    {
      id: 'alpha-ff-02',
      callsign: 'ALPHA-02',
      name: 'Firefighter 02 (J. Alvarez)',
      rank: 'Firefighter',
      role: 'Backup Hoseline',
      team: 'ALPHA TEAM',
      floorId: f0?.floorId ?? (tick >= 10 ? 2 : 1),
      roomId: f0?.roomId ?? 201,
      baseX: (f0 ? f0.position.x : 22 + Math.min(20, tick * 0.6)) - 2.4,
      baseZ: (f0 ? f0.position.z : 26) + 1.5,
      equipment: ['SCBA 300b', 'Halligan Bar', 'Hose Coupling', 'UHF Radio'],
      assignment: `Hoseline Support — ${scenario.originZone}`,
      objective: 'Manage hoseline slack and corridor thermal check'
    },
    {
      id: 'alpha-ff-03',
      callsign: 'ALPHA-03',
      name: 'Firefighter 03 (K. Patel)',
      rank: 'Firefighter',
      role: 'Forcible Entry / Vent',
      team: 'ALPHA TEAM',
      floorId: tick >= 12 ? 2 : 1,
      roomId: 204,
      baseX: 30 + Math.sin(tick * 0.15) * 3,
      baseZ: 34,
      equipment: ['SCBA 300b', 'Irons Set', 'CO Multi-Gas Meter', 'UHF Radio'],
      assignment: 'Stairwell A Forced Portal Check',
      objective: 'Verify egress door clearance on Level 2'
    },
    {
      id: 'alpha-ff-04',
      callsign: 'ALPHA-04',
      name: 'Firefighter 04 (D. Cho)',
      rank: 'Engineer',
      role: 'Standpipe Operator',
      team: 'ALPHA TEAM',
      floorId: 2,
      roomId: 202,
      baseX: 66,
      baseZ: 37,
      equipment: ['SCBA 300b', 'Wye Gate Valve', 'Pressure Gauge', 'UHF Radio'],
      assignment: 'Stair-B Standpipe Supply',
      objective: 'Maintain 7.5 bar riser pressure for attack crews'
    },
    // BRAVO TEAM (3 Firefighters)
    {
      id: 'bravo-ff-01',
      callsign: 'BRAVO-01',
      name: 'Firefighter 01 (Capt. Brooks)',
      rank: 'Captain',
      role: 'Search & Rescue Lead',
      team: 'BRAVO TEAM',
      floorId: f1?.floorId ?? 2,
      roomId: f1?.roomId ?? 201,
      baseX: f1 ? f1.position.x : 38,
      baseZ: f1 ? f1.position.z : 30,
      equipment: ['SCBA 300b', 'TIC Camera', 'Search Rope Bag', 'RIT Pack'],
      assignment: `Primary Victim Search — ${scenario.originZone}`,
      objective: 'Locate trapped personnel and guide extraction'
    },
    {
      id: 'bravo-ff-02',
      callsign: 'BRAVO-02',
      name: 'Firefighter 02 (R. Novak)',
      rank: 'Firefighter',
      role: 'Rescue Extraction',
      team: 'BRAVO TEAM',
      floorId: f1?.floorId ?? 2,
      roomId: f1?.roomId ?? 201,
      baseX: (f1 ? f1.position.x : 38) + 2.2,
      baseZ: (f1 ? f1.position.z : 30) - 1.8,
      equipment: ['SCBA 300b', 'Sked Stretcher', 'Escape Hood', 'UHF Radio'],
      assignment: 'Casualty Packaging & Carry',
      objective: 'Move rescued technician through pressurized Stair-B'
    },
    {
      id: 'bravo-ff-03',
      callsign: 'BRAVO-03',
      name: 'Firefighter 03 (M. Okafor)',
      rank: 'Firefighter',
      role: 'Exposure Protection',
      team: 'BRAVO TEAM',
      floorId: 2,
      roomId: 202,
      baseX: 49,
      baseZ: 20,
      equipment: ['SCBA 300b', 'Clean-Agent Ext', 'Laser Pyrometer'],
      assignment: 'Server Facility 202 Firewall Guard',
      objective: 'Prevent thermal spread into adjacent data racks'
    },
    // CHARLIE TEAM (2 Firefighters - RIT)
    {
      id: 'charlie-ff-01',
      callsign: 'CHARLIE-01',
      name: 'Firefighter 01 (Sgt. Hayes)',
      rank: 'Sergeant',
      role: 'RIT Safety Officer',
      team: 'CHARLIE TEAM',
      floorId: f2?.floorId ?? 1,
      roomId: f2?.roomId ?? 102,
      baseX: f2 ? f2.position.x : 64,
      baseZ: f2 ? f2.position.z : 38,
      equipment: ['RIT Air Cylinder', 'Stokes Basket', 'Thermal Beacon'],
      assignment: 'Rapid Intervention Team Staging',
      objective: 'Stand ready at Stair-B Staging for firefighter rescue'
    },
    {
      id: 'charlie-ff-02',
      callsign: 'CHARLIE-02',
      name: 'Firefighter 02 (L. Silva)',
      rank: 'Firefighter',
      role: 'Ventilation Support',
      team: 'CHARLIE TEAM',
      floorId: 3,
      roomId: 302,
      baseX: 54,
      baseZ: 24,
      equipment: ['SCBA 300b', 'Damper Override Key', 'PPV Blower'],
      assignment: 'Level 3 Roof Smoke Purge',
      objective: 'Verify exhaust extraction fan differential pressure'
    },
    // HAZMAT TEAM (2 Specialists)
    {
      id: 'hazmat-01',
      callsign: 'HAZMAT-01',
      name: 'Specialist 01 (Dr. N. Rao)',
      rank: 'HazMat Tech',
      role: 'Atmospheric / Chem Lead',
      team: 'HAZMAT TEAM',
      floorId: tick >= 18 ? 2 : 1,
      roomId: tick >= 18 ? 202 : 108,
      baseX: 42,
      baseZ: tick >= 18 ? 29 : 50,
      equipment: ['Level-A Suit', 'PID Gas Analyzer', 'Decontamination Kit'],
      assignment: 'Plume Containment & Air Sampling',
      objective: 'Measure ppm toxicity and establish decon corridor'
    },
    {
      id: 'hazmat-02',
      callsign: 'HAZMAT-02',
      name: 'Specialist 02 (T. Lindqvist)',
      rank: 'HazMat Tech',
      role: 'Valve & Leak Isolation',
      team: 'HAZMAT TEAM',
      floorId: 1,
      roomId: 108,
      baseX: 39,
      baseZ: 25,
      equipment: ['Level-A Suit', 'Pipe Clamp Kit', 'Torque Wrench'],
      assignment: 'Main Valve MV-108 Isolation',
      objective: 'Lock supply valves and verify zero backflow'
    },
    // EMS TEAM (2 Paramedics)
    {
      id: 'ems-01',
      callsign: 'EMS-01',
      name: 'Paramedic 01 (S. Kim)',
      rank: 'ALS Lead',
      role: 'Trauma Triage Officer',
      team: 'EMS TEAM',
      floorId: 1,
      roomId: 101,
      baseX: 116,
      baseZ: 88,
      equipment: ['ALS Jump Bag', 'Cardiac Monitor/AED', 'O2 Tank'],
      assignment: 'South Apron ALS Triage Bay',
      objective: 'Provide immediate airway & trauma care on extraction'
    },
    {
      id: 'ems-02',
      callsign: 'EMS-02',
      name: 'Paramedic 02 (A. Bennett)',
      rank: 'EMT-P',
      role: 'Transport Medic',
      team: 'EMS TEAM',
      floorId: 3,
      roomId: 301,
      baseX: 25,
      baseZ: 23,
      equipment: ['Vacuum Splint', 'Burn Dressing Kit', 'Mobile Stretcher'],
      assignment: 'Medical Bay 301 Readiness',
      objective: 'Prepare internal stabilization & ambulance handoff'
    },
    // POLICE (2 Officers)
    {
      id: 'police-01',
      callsign: 'POLICE-01',
      name: 'Officer 01 (M. Vance)',
      rank: 'Patrol Officer',
      role: 'Perimeter Cordon Lead',
      team: 'POLICE',
      floorId: 1,
      roomId: 101,
      baseX: 12,
      baseZ: 80,
      equipment: ['Crowd Barrier Tape', '700MHz Tactical Radio', 'Traffic Flares'],
      assignment: 'South-West Gate Traffic Lock',
      objective: 'Keep arterial lanes clear for emergency apparatus'
    },
    {
      id: 'police-02',
      callsign: 'POLICE-02',
      name: 'Officer 02 (H. Park)',
      rank: 'Patrol Officer',
      role: 'Muster Accountability',
      team: 'POLICE',
      floorId: 1,
      roomId: 101,
      baseX: 98,
      baseZ: 82,
      equipment: ['Roster Tablet', 'Bullhorn', 'Scene Logbook'],
      assignment: 'Muster Zone A Security',
      objective: 'Verify evacuated personnel outside building'
    },
    // SECURITY (2 Guards)
    {
      id: 'sec-01',
      callsign: 'SEC-01',
      name: 'Guard 01 (E. Torres)',
      rank: 'Shift Supervisor',
      role: 'Access Control / Lobby',
      team: 'SECURITY',
      floorId: 1,
      roomId: 101,
      baseX: 68,
      baseZ: 74,
      equipment: ['Master Keycard', 'Badge Scanner', 'Site Radio'],
      assignment: 'Main Reception Egress Sweeps',
      objective: 'Unlock crash bars and verify zero re-entry'
    },
    {
      id: 'sec-02',
      callsign: 'SEC-02',
      name: 'Guard 02 (B. Grant)',
      rank: 'Security Officer',
      role: 'Fire Warden Level 2',
      team: 'SECURITY',
      floorId: 2,
      roomId: 204,
      baseX: 74,
      baseZ: 34,
      equipment: ['Flashlight', 'High-Vis Vest', 'Site Radio'],
      assignment: 'East Corridor Evacuation Sweeps',
      objective: 'Direct staff cleanly toward Stair-A safe route'
    }
  ];

  const responders: EmergencyResponder[] = baseRoster.map((item, idx) => {
    const linkedFf = idx === 0 ? f0 : idx === 4 ? f1 : idx === 7 ? f2 : null;
    const status = deriveStatusForPhase(item.team, tick, idx);
    const stressFactor =
      status === 'SUPPRESSING' || status === 'RESCUING'
        ? 1.25
        : status === 'SEARCHING' || status === 'CONTAINING'
          ? 1.15
          : 1.0;

    const hr = linkedFf
      ? linkedFf.heartRateBpm
      : Math.round(76 + Math.min(48, tick * 1.1 * stressFactor) + (idx % 5) * 3);
    const scbaPct = linkedFf
      ? clamp(Math.round((linkedFf.scbaPressureBar / 300) * 100), 15, 100)
      : item.team === 'POLICE' || item.team === 'SECURITY' || item.team === 'EMS TEAM'
        ? 100
        : clamp(Math.round(100 - Math.max(0, tick - 8) * 1.35 - (idx % 3) * 3), 25, 100);
    const bodyTempC = Number(
      (36.8 + (stressFactor - 1) * 2.1 + Math.min(0.8, tick * 0.015)).toFixed(1)
    );
    const healthPct = clamp(Math.round(100 - Math.max(0, hr - 155) * 0.4), 72, 100);
    const chId = channelForTeam(item.team);
    const lastTx = lastRadioByChannel.get(chId) ?? `${item.callsign} standing by on ${chId} net.`;

    return {
      id: item.id,
      callsign: item.callsign,
      name: item.name,
      rank: item.rank,
      role: item.role,
      team: item.team,
      floorId: item.floorId,
      roomId: item.roomId,
      roomLabel: roomLabelFor(snapshot, item.roomId),
      x: Number(item.baseX.toFixed(1)),
      z: Number(item.baseZ.toFixed(1)),
      assignment: item.assignment,
      currentObjective: item.objective,
      healthPct,
      heartRateBpm: hr,
      bodyTempC,
      scbaAirPct: scbaPct,
      radioStatus:
        snapshot.feedStatus === 'Disconnected'
          ? 'Offline'
          : radioDelivered.some((t) => t.channel === chId && t.status === 'Delivered')
            ? 'TX Active'
            : 'Clear',
      equipment: item.equipment,
      status,
      etaS: tick >= 14 ? 0 : Math.max(0, Math.round((14 - tick) * 1.5)),
      lastRadioTransmission: lastTx,
      lastSeenLabel: `T+${missionElapsedS}s`,
      missionTimeS: missionElapsedS,
      missionHistory: [
        `00:00 Staged with ${item.team}`,
        ...(tick >= 8 ? [`00:12 Mobilized to Floor ${item.floorId}`] : []),
        ...(tick >= 16 ? [`00:24 Active on ${item.assignment}`] : [])
      ]
    };
  });

  // Read-only Assignment Queue covering every response team
  const assignments: TeamAssignmentItem[] = [
    {
      id: 'asg-alpha-1',
      team: 'ALPHA TEAM',
      title: `Hazard Suppression — ${scenario.originZone}`,
      floorId: 2,
      zone: scenario.originZone,
      queueState:
        chapterIndex >= 8
          ? 'Completed Assignment'
          : tick >= 12
            ? 'Current Assignment'
            : 'Upcoming Assignment',
      priority: 'CRITICAL',
      progressPct: clamp(Math.round(((tick - 10) / 22) * 100), 0, 100)
    },
    {
      id: 'asg-bravo-1',
      team: 'BRAVO TEAM',
      title: `Primary Search & Victim Extraction — ${scenario.originZone}`,
      floorId: 2,
      zone: scenario.originZone,
      queueState:
        tick >= 34 ? 'Completed Assignment' : tick >= 14 ? 'Current Assignment' : 'Waiting',
      priority: 'IMMEDIATE',
      progressPct: clamp(Math.round(((tick - 14) / 20) * 100), 0, 100)
    },
    {
      id: 'asg-charlie-1',
      team: 'CHARLIE TEAM',
      title: 'RIT Staging & Stair-B Positive Pressurization',
      floorId: 1,
      zone: 'Stairwell B Staging',
      queueState: tick >= 14 ? 'Current Assignment' : 'Waiting',
      priority: 'HIGH',
      progressPct: tick >= 14 ? 100 : 25
    },
    {
      id: 'asg-hazmat-1',
      team: 'HAZMAT TEAM',
      title: 'Air Sampling & Process Line Containment',
      floorId: 2,
      zone: scenario.originZone,
      queueState:
        chapterIndex >= 9
          ? 'Completed Assignment'
          : tick >= 16
            ? 'Current Assignment'
            : tick >= 8
              ? 'Delayed'
              : 'Upcoming Assignment',
      priority: 'HIGH',
      progressPct: clamp(Math.round(((tick - 14) / 18) * 100), 0, 100)
    },
    {
      id: 'asg-ems-1',
      team: 'EMS TEAM',
      title: 'ALS Triage & Trauma Transport Protocol',
      floorId: 1,
      zone: 'South ALS Triage Bay',
      queueState:
        tick >= 36
          ? 'Completed Assignment'
          : tick >= 22
            ? 'Current Assignment'
            : 'Upcoming Assignment',
      priority: 'HIGH',
      progressPct: clamp(Math.round(((tick - 22) / 14) * 100), 0, 100)
    },
    {
      id: 'asg-police-1',
      team: 'POLICE',
      title: 'Perimeter Roadway Cordon & Gate Access',
      floorId: 1,
      zone: 'South-West Gate',
      queueState: tick >= 10 ? 'Current Assignment' : 'Waiting',
      priority: 'MEDIUM',
      progressPct: tick >= 10 ? 100 : 15
    },
    {
      id: 'asg-sec-1',
      team: 'SECURITY',
      title: 'Occupant Egress Sweep & Muster Accountability',
      floorId: 1,
      zone: 'Muster Zone A',
      queueState:
        tick >= 24 ? 'Completed Assignment' : tick >= 9 ? 'Current Assignment' : 'Waiting',
      priority: 'HIGH',
      progressPct: clamp(Math.round(((tick - 9) / 15) * 100), 0, 100)
    },
    {
      id: 'asg-nonessential-0',
      team: 'SECURITY',
      title: 'Routine Loading Dock Badge Audit',
      floorId: 1,
      zone: 'Receiving Bay',
      queueState: tick >= 8 ? 'Cancelled' : 'Waiting',
      priority: 'ROUTINE',
      progressPct: 0
    }
  ];

  // Live Emergency Resources
  const resources: EmergencyResourceItem[] = [
    {
      id: 'res-med-kits',
      name: 'Medical Kits',
      category: 'Medical',
      available: tick >= 24 ? 7 : 12,
      total: 12,
      unit: 'kits',
      status: tick >= 24 ? 'In Use' : 'Available',
      assignedTo: 'EMS TEAM / Medical Bay 301'
    },
    {
      id: 'res-scba',
      name: 'SCBA Cylinders',
      category: 'Breathing',
      available: tick >= 26 ? 6 : 24,
      total: 24,
      unit: 'cyl',
      status: tick >= 28 ? 'Low Stock' : tick >= 14 ? 'In Use' : 'Available',
      assignedTo: 'ALPHA / BRAVO / CHARLIE'
    },
    {
      id: 'res-stretchers',
      name: 'Stretchers',
      category: 'Medical',
      available: tick >= 30 ? 2 : 6,
      total: 6,
      unit: 'units',
      status: tick >= 30 ? 'In Use' : 'Reserved',
      assignedTo: 'EMS TEAM / BRAVO'
    },
    {
      id: 'res-hoses',
      name: 'Fire Hoses (38mm / 65mm)',
      category: 'Suppression',
      available: tick >= 16 ? 8 : 16,
      total: 16,
      unit: 'lengths',
      status: tick >= 16 ? 'In Use' : 'Available',
      assignedTo: 'ALPHA TEAM'
    },
    {
      id: 'res-foam',
      name: 'Foam Tanks (AFFF/F-500)',
      category: 'Suppression',
      available: tick >= 20 ? 180 : 600,
      total: 600,
      unit: 'L',
      status: tick >= 28 ? 'Low Stock' : tick >= 18 ? 'In Use' : 'Reserved',
      assignedTo: 'Suppression Manifold'
    },
    {
      id: 'res-water',
      name: 'Water Supply (Cistern)',
      category: 'Suppression',
      available: buildingFire.sprinklersActive ? 78 : 100,
      total: 100,
      unit: '%',
      status: buildingFire.sprinklersActive ? 'In Use' : 'Available',
      assignedTo: 'Sprinklers & Standpipes'
    },
    {
      id: 'res-blankets',
      name: 'Fire Blankets',
      category: 'Support',
      available: tick >= 18 ? 10 : 14,
      total: 14,
      unit: 'units',
      status: tick >= 18 ? 'Reserved' : 'Available',
      assignedTo: 'SECURITY / Muster Zone'
    },
    {
      id: 'res-hazmat',
      name: 'HazMat Suits (Level A)',
      category: 'HazMat',
      available: tick >= 16 ? 4 : 8,
      total: 8,
      unit: 'suits',
      status: tick >= 16 ? 'In Use' : 'Available',
      assignedTo: 'HAZMAT TEAM'
    },
    {
      id: 'res-filters',
      name: 'Gas Filters (NIOSH CBRN)',
      category: 'HazMat',
      available: tick >= 28 ? 3 : 18,
      total: 18,
      unit: 'cartridges',
      status: tick >= 28 ? 'Low Stock' : tick >= 14 ? 'Reserved' : 'Available',
      assignedTo: 'HAZMAT / BRAVO'
    },
    {
      id: 'res-spare',
      name: 'Spare Equipment Cache',
      category: 'Support',
      available: snapshot.tick >= 38 ? 0 : 1,
      total: 1,
      unit: 'rig',
      status: snapshot.tick >= 38 ? 'Unavailable' : 'Reserved',
      assignedTo: 'South Apron Staging'
    }
  ];

  // Medical Operations State
  const trappedCount = snapshot.occupants.filter((o) => o.trapped).length;
  const criticalPersonnel = snapshot.occupants.filter(
    (o) => o.trapped || o.bucket === 'Critical' || o.bucket === 'High'
  ).length;
  const rescuedCount = snapshot.occupants.filter(
    (o) => o.bucket === 'AlreadyRescued' || tick >= 34
  ).length;

  const medical: MedicalOperationsState = {
    responderInjuries: 0,
    criticalPersonnel,
    medicalTeamStatus:
      tick >= 33
        ? 'ALS Treatment & Hospital Transport'
        : tick >= 22
          ? 'South Triage Bay Active'
          : 'Medical Bay 301 Standby',
    treatmentProgressPct: tick >= 35 ? 100 : tick >= 28 ? 65 : tick >= 16 ? 25 : 0,
    hospitalTransfers: tick >= 35 ? 1 : 0,
    ambulanceStatus:
      tick >= 36
        ? 'Unit EMS-4 En Route to Hospital'
        : tick >= 20
          ? 'Unit EMS-4 Staged on South Apron'
          : 'Dispatched (Inbound)',
    casualtyCount: criticalPersonnel,
    medicalTimeline: [
      {
        id: 'med-t0',
        timeLabel: '00:00',
        summary: 'Medical Bay 301 ALS kits verified ready',
        severity: 'info'
      },
      ...(tick >= 12
        ? [
            {
              id: 'med-t1',
              timeLabel: '00:18',
              summary: `${trappedCount || 1} critical occupant flagged in ${scenario.originZone}`,
              severity: 'critical' as const
            }
          ]
        : []),
      ...(tick >= 20
        ? [
            {
              id: 'med-t2',
              timeLabel: '00:30',
              summary: 'Ambulance Unit EMS-4 staged at South Apron triage lane',
              severity: 'warning' as const
            }
          ]
        : []),
      ...(tick >= 33
        ? [
            {
              id: 'med-t3',
              timeLabel: '00:50',
              summary: `${rescuedCount || 1} casualty extracted cleanly; ALS stabilization active`,
              severity: 'success' as const
            }
          ]
        : []),
      ...(tick >= 36
        ? [
            {
              id: 'med-t4',
              timeLabel: '00:54',
              summary: 'Patient transferred to receiving hospital with vitals stable',
              severity: 'success' as const
            }
          ]
        : [])
    ]
  };

  const evacuatedCount = snapshot.occupants.filter(
    (o) => o.bucket === 'AlreadySafe' || o.bucket === 'AlreadyRescued'
  ).length;
  const insideCount = Math.max(0, snapshot.occupants.length - evacuatedCount);
  const avgAir = Math.round(
    responders.reduce((acc, r) => acc + r.scbaAirPct, 0) / Math.max(1, responders.length)
  );
  const healthySensors = snapshot.sensors.filter((s) => s.health === 'Healthy').length;

  const telemetry: LiveTabletTelemetry = {
    personnelInside: insideCount,
    personnelEvacuated: evacuatedCount,
    activeTeams: 7,
    criticalPersonnel,
    avgAirRemainingPct: avgAir,
    medicalCases: criticalPersonnel,
    signalHealth: snapshot.feedStatus === 'Nominal' ? 'Mesh -58 dBm Nominal' : snapshot.feedStatus,
    qnxHealth: `${qnx.missionState.schedulerState} (${qnx.missionState.determinismStatus})`,
    sensorNetwork: `${healthySensors}/${snapshot.sensors.length} Sensors Online`
  };

  return {
    responders,
    assignments,
    resources,
    medical,
    telemetry
  };
}
