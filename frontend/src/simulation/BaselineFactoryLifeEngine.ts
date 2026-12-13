import type { BuildingModel, Point3D } from '../types/snapshot';

export type FactoryActorRole =
  | 'Reception'
  | 'Security'
  | 'ControlOperator'
  | 'WarehouseWorker'
  | 'Maintenance'
  | 'Engineer'
  | 'AssemblyWorker'
  | 'Inspector'
  | 'Researcher'
  | 'Visitor';

export type FactoryVehicleKind = 'AGV' | 'Forklift' | 'ServiceCart';

export interface FactoryPersonnelActor {
  readonly id: string;
  readonly name: string;
  readonly role: FactoryActorRole;
  readonly department: string;
  readonly floorId: number;
  readonly job: string;
  readonly destination: string;
  readonly scheduleSlot: string;
  readonly status: 'OnDuty' | 'InTransit' | 'Inspecting' | 'Escorted';
  readonly position: Point3D;
  readonly headingRad: number;
}

export interface FactoryVehicleActor {
  readonly id: string;
  readonly callsign: string;
  readonly kind: FactoryVehicleKind;
  readonly floorId: number;
  readonly job: string;
  readonly destination: string;
  readonly scheduleSlot: string;
  readonly payloadLabel: string;
  readonly status: 'Hauling' | 'Delivering' | 'Returning';
  readonly position: Point3D;
  readonly headingRad: number;
}

export interface FactoryOperationalMetrics {
  readonly shiftLabel: string;
  readonly productionUnitsCompleted: number;
  readonly powerDrawKw: number;
  readonly hvacAirflowCfm: number;
  readonly activePersonnelCount: number;
  readonly activeVehicleCount: number;
  readonly dockDeliveriesActive: number;
}

export interface BaselineFactoryState {
  readonly tick: number;
  readonly personnel: readonly FactoryPersonnelActor[];
  readonly vehicles: readonly FactoryVehicleActor[];
  readonly metrics: FactoryOperationalMetrics;
}

interface WaypointSpec {
  readonly role: FactoryActorRole;
  readonly id: string;
  readonly name: string;
  readonly department: string;
  readonly floorId: number;
  readonly job: string;
  readonly scheduleSlot: string;
  readonly destinations: readonly string[];
  readonly waypoints: readonly { readonly x: number; readonly z: number }[];
  readonly cycleTicks: number;
  readonly status: FactoryPersonnelActor['status'];
}

interface VehicleSpec {
  readonly id: string;
  readonly callsign: string;
  readonly kind: FactoryVehicleKind;
  readonly floorId: number;
  readonly job: string;
  readonly scheduleSlot: string;
  readonly payloadLabel: string;
  readonly destinations: readonly string[];
  readonly waypoints: readonly { readonly x: number; readonly z: number }[];
  readonly cycleTicks: number;
}

const PERSONNEL_SPECS: readonly WaypointSpec[] = [
  {
    id: 'staff-rec-01',
    name: 'Receptionist-01',
    role: 'Reception',
    department: 'Visitor Reception',
    floorId: 1,
    job: 'Visitor check-in & badge issuance',
    scheduleSlot: '08:00–16:00 Front Desk',
    destinations: ['Lobby Desk A', 'Badge Terminal B'],
    waypoints: [
      { x: 11, z: 14 },
      { x: 16, z: 14 }
    ],
    cycleTicks: 16,
    status: 'OnDuty'
  },
  {
    id: 'staff-sec-01',
    name: 'Security-Alpha',
    role: 'Security',
    department: 'Site Security',
    floorId: 1,
    job: 'Perimeter & access-door patrol',
    scheduleSlot: '08:00–12:00 West-South Loop',
    destinations: ['Security Checkpoint 102', 'South Lobby Gate', 'East Dock Gate'],
    waypoints: [
      { x: 34, z: 18 },
      { x: 34, z: 40 },
      { x: 96, z: 40 }
    ],
    cycleTicks: 24,
    status: 'Inspecting'
  },
  {
    id: 'staff-ctl-01',
    name: 'ControlOp-01',
    role: 'ControlOperator',
    department: 'Emergency Control Room',
    floorId: 1,
    job: 'SCADA & BMS telemetry monitoring',
    scheduleSlot: '08:00–16:00 Console Watch',
    destinations: ['SCADA Console 1', 'BMS Wall Display'],
    waypoints: [
      { x: 56, z: 15 },
      { x: 62, z: 17 }
    ],
    cycleTicks: 18,
    status: 'OnDuty'
  },
  {
    id: 'staff-wh-01',
    name: 'WarehouseLead-01',
    role: 'WarehouseWorker',
    department: 'Warehouse & Receiving',
    floorId: 1,
    job: 'Receiving dock pallet manifest check',
    scheduleSlot: '08:15–10:30 Dock Staging',
    destinations: ['Dock Bay 2', 'Warehouse Rack B4'],
    waypoints: [
      { x: 126, z: 44 },
      { x: 108, z: 62 }
    ],
    cycleTicks: 20,
    status: 'InTransit'
  },
  {
    id: 'staff-mnt-01',
    name: 'MaintenanceTech-01',
    role: 'Maintenance',
    department: 'Electrical & Generator Bay',
    floorId: 1,
    job: 'Switchgear thermal & pump pressure check',
    scheduleSlot: '08:00–09:30 Preventive PM',
    destinations: ['Pump Room 108', 'Electrical Switchgear 111'],
    waypoints: [
      { x: 64, z: 64 },
      { x: 88, z: 64 }
    ],
    cycleTicks: 22,
    status: 'Inspecting'
  },
  {
    id: 'staff-eng-01',
    name: 'Engineer-01',
    role: 'Engineer',
    department: 'Production Line A',
    floorId: 2,
    job: 'Cell-01 PLC & torque calibration',
    scheduleSlot: '08:00–11:00 Line A Audit',
    destinations: ['Cell A-01', 'Cell A-03'],
    waypoints: [
      { x: 76, z: 18 },
      { x: 96, z: 18 }
    ],
    cycleTicks: 18,
    status: 'Inspecting'
  },
  {
    id: 'staff-asm-02',
    name: 'AssemblyOp-02',
    role: 'AssemblyWorker',
    department: 'Production Line B & Packaging',
    floorId: 2,
    job: 'Sub-assembly pack & barcode verification',
    scheduleSlot: '08:00–12:00 Line B Cycle',
    destinations: ['Packaging Arch 1', 'Conveyor Outfeed'],
    waypoints: [
      { x: 112, z: 16 },
      { x: 128, z: 22 }
    ],
    cycleTicks: 16,
    status: 'OnDuty'
  },
  {
    id: 'staff-qa-01',
    name: 'Inspector-01',
    role: 'Inspector',
    department: 'Quality Inspection',
    floorId: 2,
    job: 'In-line dimensional QA sampling',
    scheduleSlot: '08:30–11:30 QA Sweep',
    destinations: ['QA Bench South', 'Mezzanine Approach'],
    waypoints: [
      { x: 92, z: 62 },
      { x: 118, z: 62 }
    ],
    cycleTicks: 20,
    status: 'Inspecting'
  },
  {
    id: 'staff-rnd-01',
    name: 'ResearchSci-01',
    role: 'Researcher',
    department: 'Battery & Electronics Lab',
    floorId: 3,
    job: 'Electrolyte cell impedance logging',
    scheduleSlot: '08:00–12:00 Lab Bay 305',
    destinations: ['Synthesis Vessel CV-01', 'Electronics Bench 305'],
    waypoints: [
      { x: 84, z: 22 },
      { x: 96, z: 22 }
    ],
    cycleTicks: 20,
    status: 'OnDuty'
  },
  {
    id: 'staff-vis-01',
    name: 'Visitor-01',
    role: 'Visitor',
    department: 'Visitor Escort Route',
    floorId: 1,
    job: 'Escorted facility orientation walk',
    scheduleSlot: '09:00–09:45 Site Tour',
    destinations: ['Reception Lobby', 'Observation Window'],
    waypoints: [
      { x: 15, z: 22 },
      { x: 22, z: 30 }
    ],
    cycleTicks: 24,
    status: 'Escorted'
  }
];

const VEHICLE_SPECS: readonly VehicleSpec[] = [
  {
    id: 'veh-agv-01',
    callsign: 'AGV-01',
    kind: 'AGV',
    floorId: 2,
    job: 'Autonomous battery pack shuttle',
    scheduleSlot: 'Continuous 1F Spine Loop',
    payloadLabel: 'Li-Ion Module Tray (420 kg)',
    destinations: ['Battery Cell 203', 'Production Line A', 'Packaging Outfeed'],
    waypoints: [
      { x: 26, z: 36.2 },
      { x: 76, z: 36.2 },
      { x: 118, z: 36.2 }
    ],
    cycleTicks: 24
  },
  {
    id: 'veh-agv-02',
    callsign: 'AGV-02',
    kind: 'AGV',
    floorId: 2,
    job: 'Automated kitting & tote transfer',
    scheduleSlot: 'Continuous South Material Loop',
    payloadLabel: 'CNC Harness Tote (185 kg)',
    destinations: ['Machine Shop', 'Inspection QA'],
    waypoints: [
      { x: 58, z: 44 },
      { x: 114, z: 44 }
    ],
    cycleTicks: 18
  },
  {
    id: 'veh-fl-01',
    callsign: 'FORKLIFT-01',
    kind: 'Forklift',
    floorId: 1,
    job: 'Receiving dock pallet transfer',
    scheduleSlot: '08:00–12:00 Dock Shuttle',
    payloadLabel: 'Raw Aluminum Billet Pallet',
    destinations: ['East Loading Dock', 'Warehouse Rack A2'],
    waypoints: [
      { x: 132, z: 54 },
      { x: 102, z: 54 }
    ],
    cycleTicks: 16
  },
  {
    id: 'veh-cart-01',
    callsign: 'LAB-CART-01',
    kind: 'ServiceCart',
    floorId: 3,
    job: 'Cleanroom sample & calibration cart',
    scheduleSlot: '08:30–11:00 R&D Corridor',
    payloadLabel: 'Sealed Thermal Sample Case',
    destinations: ['Control & Lab West', 'Battery Lab East'],
    waypoints: [
      { x: 46, z: 36.2 },
      { x: 96, z: 36.2 }
    ],
    cycleTicks: 20
  }
];

function interpolatePath(
  waypoints: readonly { readonly x: number; readonly z: number }[],
  destinations: readonly string[],
  tick: number,
  cycleTicks: number,
  elevationM: number
): { position: Point3D; headingRad: number; destination: string; ratio: number } {
  const n = waypoints.length;
  if (n < 2) {
    const p = waypoints[0] ?? { x: 0, z: 0 };
    return {
      position: { x: p.x, y: elevationM, z: p.z },
      headingRad: 0,
      destination: destinations[0] ?? 'Station',
      ratio: 0
    };
  }
  // Ping-pong deterministic schedule across waypoints
  const halfCycle = Math.max(2, Math.floor(cycleTicks / 2));
  const mod = tick % (halfCycle * 2);
  const forward = mod < halfCycle;
  const u = forward ? mod / halfCycle : 1 - (mod - halfCycle) / halfCycle;
  const segFloat = u * (n - 1);
  const segIdx = Math.min(n - 2, Math.floor(segFloat));
  const segT = segFloat - segIdx;
  const a = waypoints[segIdx];
  const b = waypoints[segIdx + 1];
  if (!a || !b) {
    const p = waypoints[0] ?? { x: 0, z: 0 };
    return {
      position: { x: p.x, y: elevationM, z: p.z },
      headingRad: 0,
      destination: destinations[0] ?? 'Station',
      ratio: 0
    };
  }
  const x = a.x + (b.x - a.x) * segT;
  const z = a.z + (b.z - a.z) * segT;
  const dx = forward ? b.x - a.x : a.x - b.x;
  const dz = forward ? b.z - a.z : a.z - b.z;
  const headingRad = Math.atan2(dx, dz);
  const destIdx = forward ? Math.min(destinations.length - 1, segIdx + 1) : segIdx;
  return {
    position: { x: Number(x.toFixed(2)), y: elevationM, z: Number(z.toFixed(2)) },
    headingRad,
    destination: destinations[destIdx] ?? destinations[0] ?? 'Station',
    ratio: u
  };
}

export function computeBaselineFactoryState(
  tick: number,
  building: BuildingModel
): BaselineFactoryState {
  const floorElev = new Map<number, number>();
  for (const f of building.floors) {
    floorElev.set(f.id, f.elevationM);
  }

  const personnel: FactoryPersonnelActor[] = PERSONNEL_SPECS.map((spec) => {
    const elev = floorElev.get(spec.floorId) ?? 0;
    const interp = interpolatePath(
      spec.waypoints,
      spec.destinations,
      tick,
      spec.cycleTicks,
      elev + 0.02
    );
    return {
      id: spec.id,
      name: spec.name,
      role: spec.role,
      department: spec.department,
      floorId: spec.floorId,
      job: spec.job,
      destination: interp.destination,
      scheduleSlot: spec.scheduleSlot,
      status: spec.status,
      position: interp.position,
      headingRad: interp.headingRad
    };
  });

  const vehicles: FactoryVehicleActor[] = VEHICLE_SPECS.map((spec) => {
    const elev = floorElev.get(spec.floorId) ?? 0;
    const interp = interpolatePath(
      spec.waypoints,
      spec.destinations,
      tick,
      spec.cycleTicks,
      elev + 0.02
    );
    const halfCycle = Math.max(2, Math.floor(spec.cycleTicks / 2));
    const forward = tick % (halfCycle * 2) < halfCycle;
    const status: FactoryVehicleActor['status'] =
      interp.ratio > 0.88 || interp.ratio < 0.12 ? 'Delivering' : forward ? 'Hauling' : 'Returning';
    return {
      id: spec.id,
      callsign: spec.callsign,
      kind: spec.kind,
      floorId: spec.floorId,
      job: spec.job,
      destination: interp.destination,
      scheduleSlot: spec.scheduleSlot,
      payloadLabel: spec.payloadLabel,
      status,
      position: interp.position,
      headingRad: interp.headingRad
    };
  });

  const metrics: FactoryOperationalMetrics = {
    shiftLabel: 'Shift B • Active Production',
    productionUnitsCompleted: 1480 + tick * 3,
    powerDrawKw: Math.round(1440 + Math.sin(tick * 0.45) * 38),
    hvacAirflowCfm: Math.round(64200 + Math.cos(tick * 0.3) * 450),
    activePersonnelCount: personnel.length,
    activeVehicleCount: vehicles.length,
    dockDeliveriesActive: 2
  };

  return { tick, personnel, vehicles, metrics };
}
