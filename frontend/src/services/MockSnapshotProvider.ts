import type {
  BuildingModel,
  CommandRecommendation,
  DigitalTwinSnapshot,
  FireHazardCell,
  FirefighterState,
  GasCloud,
  HeatCell,
  MissionAssignmentRecord,
  MissionItem,
  MissionTimelineEvent,
  OccupantState,
  SafeRoute,
  SensorState,
  SmokePlume
} from '../types/snapshot';
import { computeSnapshotIntegrityDigest } from './SnapshotAdapter';

function buildStaticFacility(): BuildingModel {
  return {
    schemaVersion: '1.0.0',
    id: 901,
    name: 'ASTRAFORGE ADVANCED MANUFACTURING COMPLEX (AMC-01)',
    classification: 'Industrial',
    siteName: 'AMC-01 Campus / QNX Twin',
    provenanceKind: 'SyntheticDemo',
    floors: [
      {
        id: 1,
        orderIndex: 0,
        label: 'G',
        kind: 'Ground',
        elevationM: 0,
        heightM: 4.8,
        footprint: { x: 0, y: 0, widthM: 96, heightM: 56 }
      },
      {
        id: 2,
        orderIndex: 1,
        label: '1',
        kind: 'Standard',
        elevationM: 5.4,
        heightM: 4.4,
        footprint: { x: 0, y: 0, widthM: 96, heightM: 56 }
      },
      {
        id: 3,
        orderIndex: 2,
        label: '2',
        kind: 'Standard',
        elevationM: 10.4,
        heightM: 4.2,
        footprint: { x: 0, y: 0, widthM: 96, heightM: 56 }
      },
      {
        id: 4,
        orderIndex: 3,
        label: 'M',
        kind: 'Mechanical',
        elevationM: 15.2,
        heightM: 3.8,
        footprint: { x: 8, y: 6, widthM: 80, heightM: 44 }
      }
    ],
    zones: [
      {
        id: 10,
        floorId: 1,
        name: 'Zone-G Assembly & Receiving',
        classification: 'FireCompartment',
        boundary: [
          { x: 0, y: 0 },
          { x: 48, y: 0 },
          { x: 48, y: 56 },
          { x: 0, y: 56 }
        ],
        isolated: false,
        hazardScore: 0.25,
        memberRooms: [101, 102, 103, 104, 105]
      },
      {
        id: 20,
        floorId: 2,
        name: 'Zone-1 Thermal Lab & Battery Mfg',
        classification: 'FireCompartment',
        boundary: [
          { x: 0, y: 0 },
          { x: 52, y: 0 },
          { x: 52, y: 34 },
          { x: 0, y: 34 }
        ],
        isolated: false,
        hazardScore: 0.84,
        memberRooms: [201, 202, 203, 204]
      },
      {
        id: 30,
        floorId: 3,
        name: 'Zone-2 Control, Medical & QC',
        classification: 'SmokeZone',
        boundary: [
          { x: 34, y: 0 },
          { x: 96, y: 0 },
          { x: 96, y: 56 },
          { x: 34, y: 56 }
        ],
        isolated: true,
        hazardScore: 0.42,
        memberRooms: [301, 302, 303, 304, 401, 402]
      }
    ],
    rooms: [
      {
        id: 101,
        floorId: 1,
        zoneId: 10,
        label: 'Visitor Reception & Security Office',
        type: 'Lobby',
        ceilingHeightM: 4.4,
        boundary: [
          { x: 2, y: 2 },
          { x: 20, y: 2 },
          { x: 20, y: 22 },
          { x: 2, y: 22 }
        ],
        hasWindow: true
      },
      {
        id: 102,
        floorId: 1,
        zoneId: 10,
        label: 'Emergency Operations Center',
        type: 'Security',
        ceilingHeightM: 4.4,
        boundary: [
          { x: 22, y: 2 },
          { x: 42, y: 2 },
          { x: 42, y: 22 },
          { x: 22, y: 22 }
        ],
        hasWindow: true
      },
      {
        id: 103,
        floorId: 1,
        zoneId: 10,
        label: 'Robotics Wing',
        type: 'Assembly',
        ceilingHeightM: 4.4,
        boundary: [
          { x: 44, y: 2 },
          { x: 68, y: 2 },
          { x: 68, y: 24 },
          { x: 44, y: 24 }
        ],
        hasWindow: true
      },
      {
        id: 104,
        floorId: 1,
        zoneId: 10,
        label: 'Receiving & Loading Dock',
        type: 'Logistics',
        ceilingHeightM: 4.4,
        boundary: [
          { x: 70, y: 2 },
          { x: 94, y: 2 },
          { x: 94, y: 24 },
          { x: 70, y: 24 }
        ]
      },
      {
        id: 105,
        floorId: 1,
        zoneId: 10,
        label: 'Electrical Vault & Switchgear',
        type: 'Utility',
        ceilingHeightM: 4.2,
        boundary: [
          { x: 2, y: 32 },
          { x: 22, y: 32 },
          { x: 22, y: 54 },
          { x: 2, y: 54 }
        ]
      },
      {
        id: 106,
        floorId: 1,
        zoneId: 10,
        label: 'Assembly Hall & Machine Bay',
        type: 'Assembly',
        ceilingHeightM: 4.5,
        boundary: [
          { x: 24, y: 32 },
          { x: 56, y: 32 },
          { x: 56, y: 54 },
          { x: 24, y: 54 }
        ],
        hasWindow: true
      },
      {
        id: 107,
        floorId: 1,
        zoneId: 10,
        label: 'Autonomous Warehouse & Shipping',
        type: 'Warehouse',
        ceilingHeightM: 4.5,
        boundary: [
          { x: 58, y: 32 },
          { x: 78, y: 32 },
          { x: 78, y: 54 },
          { x: 58, y: 54 }
        ]
      },
      {
        id: 108,
        floorId: 1,
        zoneId: 10,
        label: 'Generator & Fire Pump Room',
        type: 'Utility',
        ceilingHeightM: 4.2,
        boundary: [
          { x: 80, y: 32 },
          { x: 94, y: 32 },
          { x: 94, y: 54 },
          { x: 80, y: 54 }
        ]
      },
      {
        id: 201,
        floorId: 2,
        zoneId: 20,
        label: 'Thermal Laboratory 201',
        type: 'Laboratory',
        ceilingHeightM: 4.0,
        boundary: [
          { x: 2, y: 2 },
          { x: 26, y: 2 },
          { x: 26, y: 24 },
          { x: 2, y: 24 }
        ],
        hasWindow: true
      },
      {
        id: 202,
        floorId: 2,
        zoneId: 20,
        label: 'Server Facility 202',
        type: 'DataCenter',
        ceilingHeightM: 4.0,
        boundary: [
          { x: 28, y: 2 },
          { x: 50, y: 2 },
          { x: 50, y: 24 },
          { x: 28, y: 24 }
        ],
        hasWindow: true
      },
      {
        id: 203,
        floorId: 2,
        zoneId: 20,
        label: 'Battery Manufacturing 203',
        type: 'BatteryCell',
        ceilingHeightM: 4.0,
        boundary: [
          { x: 2, y: 32 },
          { x: 38, y: 32 },
          { x: 38, y: 54 },
          { x: 2, y: 54 }
        ],
        hasWindow: true
      },
      {
        id: 204,
        floorId: 2,
        zoneId: 20,
        label: 'Chemical Processing Lab',
        type: 'ChemicalLab',
        ceilingHeightM: 4.0,
        boundary: [
          { x: 52, y: 2 },
          { x: 74, y: 2 },
          { x: 74, y: 24 },
          { x: 52, y: 24 }
        ],
        hasWindow: true
      },
      {
        id: 205,
        floorId: 2,
        zoneId: 20,
        label: 'Quality Inspection Cleanroom',
        type: 'Inspection',
        ceilingHeightM: 4.0,
        boundary: [
          { x: 40, y: 32 },
          { x: 70, y: 32 },
          { x: 70, y: 54 },
          { x: 40, y: 54 }
        ],
        hasWindow: true
      },
      {
        id: 206,
        floorId: 2,
        zoneId: 20,
        label: 'Machine Hall & Maintenance',
        type: 'Mechanical',
        ceilingHeightM: 4.0,
        boundary: [
          { x: 76, y: 2 },
          { x: 94, y: 2 },
          { x: 94, y: 24 },
          { x: 76, y: 24 }
        ]
      },
      {
        id: 301,
        floorId: 3,
        zoneId: 30,
        label: 'Medical Bay 301',
        type: 'CareRoom',
        ceilingHeightM: 3.8,
        boundary: [
          { x: 2, y: 2 },
          { x: 28, y: 2 },
          { x: 28, y: 24 },
          { x: 2, y: 24 }
        ],
        hasWindow: true
      },
      {
        id: 302,
        floorId: 3,
        zoneId: 30,
        label: 'Central Control Room',
        type: 'Security',
        ceilingHeightM: 3.8,
        boundary: [
          { x: 30, y: 2 },
          { x: 64, y: 2 },
          { x: 64, y: 24 },
          { x: 30, y: 24 }
        ],
        hasWindow: true
      },
      {
        id: 303,
        floorId: 3,
        zoneId: 30,
        label: 'Conference & Rest Area',
        type: 'Office',
        ceilingHeightM: 3.8,
        boundary: [
          { x: 2, y: 32 },
          { x: 44, y: 32 },
          { x: 44, y: 54 },
          { x: 2, y: 54 }
        ],
        hasWindow: true
      },
      {
        id: 304,
        floorId: 3,
        zoneId: 30,
        label: 'Engineering & Pipe Gallery',
        type: 'Utility',
        ceilingHeightM: 3.8,
        boundary: [
          { x: 66, y: 2 },
          { x: 94, y: 2 },
          { x: 94, y: 24 },
          { x: 66, y: 24 }
        ],
        hasWindow: true
      },
      {
        id: 401,
        floorId: 4,
        zoneId: 30,
        label: 'Utility Plant & HVAC Penthouse',
        type: 'Mechanical',
        ceilingHeightM: 3.4,
        boundary: [
          { x: 14, y: 10 },
          { x: 52, y: 10 },
          { x: 52, y: 40 },
          { x: 14, y: 40 }
        ]
      },
      {
        id: 402,
        floorId: 4,
        zoneId: 30,
        label: 'Chiller & Pipe Shaft Penthouse',
        type: 'Utility',
        ceilingHeightM: 3.4,
        boundary: [
          { x: 56, y: 10 },
          { x: 82, y: 10 },
          { x: 82, y: 40 },
          { x: 56, y: 40 }
        ]
      }
    ],
    doors: [
      {
        id: 1,
        floorId: 1,
        position: { x: 21, y: 0, z: 12 },
        widthM: 1.8,
        heightM: 2.4,
        rotationY: 0,
        open: true,
        fireRated: false
      },
      {
        id: 2,
        floorId: 1,
        position: { x: 43, y: 0, z: 12 },
        widthM: 1.8,
        heightM: 2.4,
        rotationY: 0,
        open: true,
        fireRated: true
      },
      {
        id: 3,
        floorId: 1,
        position: { x: 69, y: 0, z: 12 },
        widthM: 2.2,
        heightM: 2.6,
        rotationY: 0,
        open: true,
        fireRated: true
      },
      {
        id: 4,
        floorId: 1,
        position: { x: 40, y: 0, z: 32 },
        widthM: 2.0,
        heightM: 2.4,
        rotationY: Math.PI / 2,
        open: true,
        fireRated: true
      },
      {
        id: 5,
        floorId: 2,
        position: { x: 27, y: 5.4, z: 12 },
        widthM: 1.6,
        heightM: 2.4,
        rotationY: 0,
        open: false,
        fireRated: true
      },
      {
        id: 6,
        floorId: 2,
        position: { x: 16, y: 5.4, z: 24 },
        widthM: 1.8,
        heightM: 2.4,
        rotationY: Math.PI / 2,
        open: true,
        fireRated: true
      },
      {
        id: 7,
        floorId: 2,
        position: { x: 51, y: 5.4, z: 12 },
        widthM: 1.6,
        heightM: 2.4,
        rotationY: 0,
        open: false,
        fireRated: true
      },
      {
        id: 8,
        floorId: 2,
        position: { x: 38, y: 5.4, z: 32 },
        widthM: 1.8,
        heightM: 2.4,
        rotationY: Math.PI / 2,
        open: true,
        fireRated: true
      },
      {
        id: 9,
        floorId: 3,
        position: { x: 29, y: 10.4, z: 12 },
        widthM: 1.6,
        heightM: 2.4,
        rotationY: 0,
        open: false,
        fireRated: true
      },
      {
        id: 10,
        floorId: 3,
        position: { x: 65, y: 10.4, z: 12 },
        widthM: 1.6,
        heightM: 2.4,
        rotationY: 0,
        open: true,
        fireRated: true
      }
    ],
    windows: [
      {
        id: 1,
        floorId: 1,
        position: { x: 11, y: 0, z: 2 },
        widthM: 6.0,
        heightM: 2.0,
        rotationY: Math.PI / 2,
        breached: false
      },
      {
        id: 2,
        floorId: 1,
        position: { x: 56, y: 0, z: 2 },
        widthM: 8.0,
        heightM: 2.0,
        rotationY: Math.PI / 2,
        breached: false
      },
      {
        id: 3,
        floorId: 2,
        position: { x: 14, y: 5.4, z: 2 },
        widthM: 6.0,
        heightM: 2.0,
        rotationY: Math.PI / 2,
        breached: true
      },
      {
        id: 4,
        floorId: 2,
        position: { x: 40, y: 5.4, z: 2 },
        widthM: 6.0,
        heightM: 2.0,
        rotationY: Math.PI / 2,
        breached: false
      },
      {
        id: 5,
        floorId: 3,
        position: { x: 14, y: 10.4, z: 2 },
        widthM: 6.0,
        heightM: 2.0,
        rotationY: Math.PI / 2,
        breached: false
      },
      {
        id: 6,
        floorId: 3,
        position: { x: 48, y: 10.4, z: 2 },
        widthM: 8.0,
        heightM: 2.0,
        rotationY: Math.PI / 2,
        breached: false
      }
    ],
    corridors: [
      {
        id: 201,
        floorId: 1,
        label: 'G-Main Industrial Spine',
        widthM: 4.5,
        start: { x: 2, y: 0, z: 28 },
        end: { x: 94, y: 0, z: 28 }
      },
      {
        id: 202,
        floorId: 2,
        label: '1F-Glass Skybridge Spine',
        widthM: 4.5,
        start: { x: 2, y: 5.4, z: 28 },
        end: { x: 94, y: 5.4, z: 28 }
      },
      {
        id: 203,
        floorId: 3,
        label: '2F-Control & Catwalk Spine',
        widthM: 4.5,
        start: { x: 2, y: 10.4, z: 28 },
        end: { x: 94, y: 10.4, z: 28 }
      },
      {
        id: 204,
        floorId: 4,
        label: 'M-Pipe Corridor',
        widthM: 3.4,
        start: { x: 12, y: 15.2, z: 25 },
        end: { x: 84, y: 15.2, z: 25 }
      }
    ],
    staircases: [
      {
        id: 301,
        label: 'Stair-A West Core',
        widthM: 3.2,
        position: { x: 76, y: 46 },
        enclosed: true,
        connectedFloors: [1, 2, 3, 4]
      },
      {
        id: 302,
        label: 'Stair-B Central Core',
        widthM: 3.2,
        position: { x: 48, y: 28 },
        enclosed: true,
        connectedFloors: [1, 2, 3, 4]
      },
      {
        id: 303,
        label: 'Stair-C East Fire Escape',
        widthM: 3.0,
        position: { x: 92, y: 46 },
        enclosed: false,
        connectedFloors: [1, 2, 3]
      }
    ],
    elevators: [
      {
        id: 401,
        label: 'Fire Lift 1 (West)',
        cabWidthM: 3.0,
        cabHeightM: 2.8,
        position: { x: 68, y: 46 },
        firefighterServiceCapable: true,
        servedFloors: [1, 2, 3, 4]
      },
      {
        id: 402,
        label: 'Freight Cargo Lift 2',
        cabWidthM: 3.6,
        cabHeightM: 3.0,
        position: { x: 84, y: 46 },
        firefighterServiceCapable: true,
        servedFloors: [1, 2, 3, 4]
      }
    ],
    exits: [
      {
        id: 501,
        floorId: 1,
        label: 'Exit North Gate',
        position: { x: 18, y: 0, z: 1 },
        widthM: 3.8,
        blocked: false
      },
      {
        id: 502,
        floorId: 1,
        label: 'Exit East Dock',
        position: { x: 95, y: 0, z: 28 },
        widthM: 3.8,
        blocked: false
      },
      {
        id: 503,
        floorId: 1,
        label: 'Exit South Plaza',
        position: { x: 48, y: 0, z: 55 },
        widthM: 4.2,
        blocked: false
      },
      {
        id: 504,
        floorId: 1,
        label: 'Exit West Security',
        position: { x: 1, y: 0, z: 28 },
        widthM: 3.6,
        blocked: false
      }
    ]
  };
}

export function buildSimulatedSnapshotAtTick(tick: number): DigitalTwinSnapshot {
  const building = buildStaticFacility();
  const baseTime = 1765620000000;
  const timestampMs = baseTime + tick * 1000;
  const phase = Math.min(1, tick / 35);

  const fires: FireHazardCell[] = [
    {
      id: 1,
      floorId: 2,
      roomId: 201,
      position: { x: 13, y: 5.4, z: 12 },
      intensity: 0.65 + 0.35 * phase,
      heatReleaseKw: 880 + Math.round(1120 * phase),
      radiusM: 3.4 + 1.8 * phase
    },
    {
      id: 2,
      floorId: 2,
      roomId: 202,
      position: { x: 38, y: 5.4, z: 11 },
      intensity: 0.3 + 0.55 * phase,
      heatReleaseKw: 340 + Math.round(620 * phase),
      radiusM: 2.4 + 1.4 * phase
    }
  ];

  const smoke: SmokePlume[] = [
    {
      id: 1,
      floorId: 2,
      roomId: 201,
      position: { x: 13, y: 6.4, z: 12 },
      opacity: 0.5 + 0.4 * phase,
      heightM: 3.8,
      radiusM: 7.5
    },
    {
      id: 2,
      floorId: 2,
      roomId: 202,
      position: { x: 38, y: 6.4, z: 12 },
      opacity: 0.35 + 0.42 * phase,
      heightM: 3.2,
      radiusM: 6.2
    },
    {
      id: 3,
      floorId: 3,
      roomId: 301,
      position: { x: 14, y: 11.4, z: 13 },
      opacity: 0.25 + 0.35 * phase,
      heightM: 3.0,
      radiusM: 6.5
    }
  ];

  const heatCells: HeatCell[] = [
    {
      id: 1,
      floorId: 2,
      roomId: 201,
      center: { x: 14, y: 5.55, z: 13 },
      widthM: 20,
      depthM: 18,
      temperatureC: Math.round(240 + 410 * phase),
      normalizedHeat: 0.55 + 0.42 * phase
    },
    {
      id: 2,
      floorId: 2,
      roomId: 202,
      center: { x: 39, y: 5.55, z: 13 },
      widthM: 18,
      depthM: 16,
      temperatureC: Math.round(95 + 190 * phase),
      normalizedHeat: 0.32 + 0.4 * phase
    },
    {
      id: 3,
      floorId: 2,
      roomId: 203,
      center: { x: 20, y: 5.55, z: 42 },
      widthM: 28,
      depthM: 18,
      temperatureC: Math.round(48 + 75 * phase),
      normalizedHeat: 0.18 + 0.22 * phase
    },
    {
      id: 4,
      floorId: 3,
      roomId: 301,
      center: { x: 15, y: 10.55, z: 13 },
      widthM: 22,
      depthM: 18,
      temperatureC: Math.round(42 + 65 * phase),
      normalizedHeat: 0.15 + 0.25 * phase
    }
  ];

  const gasClouds: GasCloud[] = [
    {
      id: 1,
      floorId: 2,
      roomId: 201,
      position: { x: 16, y: 6.2, z: 14 },
      coPpm: Math.round(320 + 680 * phase),
      density: 0.48 + 0.42 * phase,
      radiusM: 6.0
    },
    {
      id: 2,
      floorId: 3,
      roomId: 302,
      position: { x: 46, y: 11.2, z: 13 },
      coPpm: Math.round(80 + 210 * phase),
      density: 0.22 + 0.3 * phase,
      radiusM: 5.4
    }
  ];

  const sensors: SensorState[] = [
    {
      id: 1001,
      label: 'SMK-201',
      kind: 'Smoke',
      floorId: 2,
      roomId: 201,
      position: { x: 13, y: 9.0, z: 12 },
      value: Number((0.68 + 0.28 * phase).toFixed(2)),
      unit: 'obs/m',
      health: 'Healthy',
      confidence: 0.96,
      updatedAtMs: timestampMs
    },
    {
      id: 1002,
      label: 'THM-201',
      kind: 'ThermalCamera',
      floorId: 2,
      roomId: 201,
      position: { x: 6, y: 8.8, z: 6 },
      value: Math.round(310 + 360 * phase),
      unit: '°C',
      health: 'Healthy',
      confidence: 0.94,
      updatedAtMs: timestampMs
    },
    {
      id: 1003,
      label: 'GAS-201',
      kind: 'Gas',
      floorId: 2,
      roomId: 201,
      position: { x: 22, y: 8.2, z: 18 },
      value: Math.round(320 + 680 * phase),
      unit: 'ppm CO',
      health: tick > 25 ? 'Degraded' : 'Healthy',
      confidence: tick > 25 ? 0.72 : 0.92,
      updatedAtMs: timestampMs
    },
    {
      id: 1004,
      label: 'RAD-203',
      kind: 'Radar',
      floorId: 2,
      roomId: 203,
      position: { x: 20, y: 8.9, z: 42 },
      value: 3,
      unit: 'targets',
      health: 'Healthy',
      confidence: 0.91,
      updatedAtMs: timestampMs
    },
    {
      id: 1005,
      label: 'CAM-101',
      kind: 'Camera',
      floorId: 1,
      roomId: 101,
      position: { x: 11, y: 4.1, z: 12 },
      value: 1,
      unit: 'clear',
      health: 'Healthy',
      confidence: 0.98,
      updatedAtMs: timestampMs
    },
    {
      id: 1006,
      label: 'SMK-301',
      kind: 'Smoke',
      floorId: 3,
      roomId: 301,
      position: { x: 15, y: 13.6, z: 13 },
      value: Number((0.24 + 0.35 * phase).toFixed(2)),
      unit: 'obs/m',
      health: tick > 30 ? 'Conflicting' : 'Healthy',
      confidence: tick > 30 ? 0.65 : 0.9,
      updatedAtMs: timestampMs
    },
    {
      id: 1007,
      label: 'GAS-204',
      kind: 'Gas',
      floorId: 2,
      roomId: 204,
      position: { x: 62, y: 8.2, z: 14 },
      value: Math.round(90 + 180 * phase),
      unit: 'ppm VOC',
      health: 'Healthy',
      confidence: 0.93,
      updatedAtMs: timestampMs
    },
    {
      id: 1008,
      label: 'THM-103',
      kind: 'ThermalCamera',
      floorId: 1,
      roomId: 103,
      position: { x: 56, y: 4.2, z: 13 },
      value: 38,
      unit: '°C',
      health: 'Healthy',
      confidence: 0.97,
      updatedAtMs: timestampMs
    },
    {
      id: 1009,
      label: 'SMK-106',
      kind: 'Smoke',
      floorId: 1,
      roomId: 106,
      position: { x: 40, y: 4.2, z: 43 },
      value: 0.05,
      unit: 'obs/m',
      health: 'Healthy',
      confidence: 0.95,
      updatedAtMs: timestampMs
    },
    {
      id: 1010,
      label: 'CAM-302',
      kind: 'Camera',
      floorId: 3,
      roomId: 302,
      position: { x: 47, y: 13.4, z: 13 },
      value: 1,
      unit: 'active',
      health: 'Healthy',
      confidence: 0.99,
      updatedAtMs: timestampMs
    }
  ];

  const occupants: OccupantState[] = [
    {
      id: 1,
      label: 'Occupant-01 (Trapped)',
      floorId: 2,
      roomId: 201,
      position: { x: 19, y: 5.5, z: 16 },
      bucket: 'Trapped',
      priorityScore: 94.5,
      survivability: Math.max(0.25, 0.72 - 0.35 * phase),
      dangerIndex: 0.89,
      trapped: true
    },
    {
      id: 2,
      label: 'Occupant-02 (Critical)',
      floorId: 2,
      roomId: 202,
      position: { x: 40, y: 5.5, z: 15 },
      bucket: 'Critical',
      priorityScore: 86.2,
      survivability: Math.max(0.35, 0.8 - 0.3 * phase),
      dangerIndex: 0.78,
      trapped: false
    },
    {
      id: 3,
      label: 'Occupant-03 (High)',
      floorId: 2,
      roomId: 203,
      position: { x: 20 + phase * 8, y: 5.5, z: 42 },
      bucket: 'High',
      priorityScore: 67.4,
      survivability: 0.84,
      dangerIndex: 0.52,
      trapped: false
    },
    {
      id: 4,
      label: 'Occupant-04 (Missing)',
      floorId: 3,
      roomId: 301,
      position: { x: 16, y: 10.5, z: 14 },
      bucket: 'Missing',
      priorityScore: 73.0,
      survivability: 0.76,
      dangerIndex: 0.61,
      trapped: false
    },
    {
      id: 5,
      label: 'Occupant-05 (Medium)',
      floorId: 3,
      roomId: 302,
      position: { x: 48, y: 10.5, z: 16 },
      bucket: 'Medium',
      priorityScore: 42.1,
      survivability: 0.91,
      dangerIndex: 0.34,
      trapped: false
    },
    {
      id: 6,
      label: 'Occupant-06 (Safe)',
      floorId: 1,
      roomId: 101,
      position: { x: 12, y: 0.1, z: 8 },
      bucket: tick > 15 ? 'AlreadyRescued' : 'AlreadySafe',
      priorityScore: 0,
      survivability: 1.0,
      dangerIndex: 0.02,
      trapped: false
    }
  ];

  const advance = phase * 10;
  const firefighters: FirefighterState[] = [
    {
      id: 1,
      callsign: 'E1-LEAD',
      floorId: 2,
      roomId: 201,
      position: { x: 26 - advance * 0.5, y: 5.5, z: 28 - advance * 0.8 },
      state: tick > 28 ? 'Exiting' : 'InteriorAttack',
      scbaPressureBar: Math.round(285 - 70 * phase),
      scbaRemainingS: Math.round(1720 - 520 * phase),
      heartRateBpm: Math.round(118 + 34 * phase),
      missionId: 2,
      acknowledged: true
    },
    {
      id: 2,
      callsign: 'E1-RESCUE',
      floorId: 2,
      roomId: 201,
      position: { x: 29 - advance * 0.45, y: 5.5, z: 24 },
      state: 'SearchAndRescue',
      scbaPressureBar: Math.round(280 - 65 * phase),
      scbaRemainingS: Math.round(1680 - 480 * phase),
      heartRateBpm: Math.round(124 + 28 * phase),
      missionId: 1,
      acknowledged: true
    },
    {
      id: 3,
      callsign: 'L2-VENT',
      floorId: 3,
      roomId: 301,
      position: { x: 46 - advance * 0.6, y: 10.5, z: 28 },
      state: 'EnRoute',
      scbaPressureBar: Math.round(290 - 25 * phase),
      scbaRemainingS: Math.round(1800 - 180 * phase),
      heartRateBpm: Math.round(102 + 16 * phase),
      missionId: 4,
      acknowledged: true
    },
    {
      id: 4,
      callsign: 'RIT-ALPHA',
      floorId: 1,
      roomId: 102,
      position: { x: 32, y: 0.1, z: 16 },
      state: 'RITStandby',
      scbaPressureBar: 295,
      scbaRemainingS: 1850,
      heartRateBpm: 84,
      missionId: 5,
      acknowledged: true
    }
  ];

  const routes: SafeRoute[] = [
    {
      id: 1,
      label: 'Primary Rescue Path (Stair-B -> Thermal Lab 201)',
      missionId: 1,
      floorId: 2,
      kind: 'Mission',
      waypoints: [
        { x: 48, y: 0.5, z: 28 },
        { x: 48, y: 5.8, z: 28 },
        { x: 22, y: 5.8, z: 28 },
        { x: 19, y: 5.8, z: 16 }
      ],
      totalDistanceM: 48.5,
      estimatedTimeS: 42,
      maxHazard: 0.62
    },
    {
      id: 2,
      label: 'Occupant Egress Corridor (Safe)',
      missionId: 3,
      floorId: 2,
      kind: 'Safe',
      waypoints: [
        { x: 20, y: 5.8, z: 42 },
        { x: 76, y: 5.8, z: 42 },
        { x: 76, y: 5.8, z: 46 },
        { x: 76, y: 0.5, z: 46 },
        { x: 95, y: 0.5, z: 28 }
      ],
      totalDistanceM: 94.0,
      estimatedTimeS: 68,
      maxHazard: 0.18
    },
    {
      id: 3,
      label: '2F Search Route (Caution Smoke)',
      missionId: 4,
      floorId: 3,
      kind: 'Caution',
      waypoints: [
        { x: 48, y: 10.8, z: 28 },
        { x: 16, y: 10.8, z: 28 },
        { x: 16, y: 10.8, z: 14 }
      ],
      totalDistanceM: 46.0,
      estimatedTimeS: 48,
      maxHazard: 0.45
    },
    {
      id: 4,
      label: 'Blocked Lab North Portal',
      missionId: null,
      floorId: 2,
      kind: 'Blocked',
      waypoints: [
        { x: 13, y: 5.8, z: 12 },
        { x: 14, y: 5.8, z: 2 }
      ],
      totalDistanceM: 10.1,
      estimatedTimeS: 0,
      maxHazard: 0.94
    },
    {
      id: 5,
      label: 'Ground Logistics Staging Route',
      missionId: 5,
      floorId: 1,
      kind: 'Safe',
      waypoints: [
        { x: 18, y: 0.5, z: 2 },
        { x: 32, y: 0.5, z: 16 },
        { x: 48, y: 0.5, z: 28 }
      ],
      totalDistanceM: 38.4,
      estimatedTimeS: 29,
      maxHazard: 0.08
    }
  ];

  const missions: MissionItem[] = [
    {
      id: 1,
      parentMissionId: null,
      childMissionIds: [6],
      kind: 'Rescue',
      priority: 'ImmediateLifeSafety',
      status: tick > 32 ? 'Completed' : 'Executing',
      title: 'Extract trapped occupant in Thermal Lab 201',
      floorId: 2,
      roomId: 201,
      assigneeCallsign: 'E1-RESCUE',
      routeId: 1,
      progressRatio: Math.min(1, 0.2 + 0.8 * phase),
      confidence: 0.94,
      reason: 'Occupant-01 trapped under high heat & CO; Stair-A access open.',
      evidence: ['SMK-201 > 0.68 obs/m', 'THM-201 rising', 'VictimPriority=Trapped'],
      updatedAtMs: timestampMs
    },
    {
      id: 2,
      parentMissionId: null,
      childMissionIds: [],
      kind: 'Suppression',
      priority: 'Critical',
      status: 'Executing',
      title: 'Interior attack thermal origin in Lab 201',
      floorId: 2,
      roomId: 201,
      assigneeCallsign: 'E1-LEAD',
      routeId: 1,
      progressRatio: Math.min(0.95, 0.15 + 0.75 * phase),
      confidence: 0.92,
      reason: 'Sustained HRR > 680 kW threatens Server Wing 202.',
      evidence: ['Room 201 untenable', 'HRR escalated'],
      updatedAtMs: timestampMs
    },
    {
      id: 3,
      parentMissionId: null,
      childMissionIds: [],
      kind: 'Evacuation',
      priority: 'High',
      status: 'Accepted',
      title: 'Evacuate Conference 203 via Stair-A',
      floorId: 2,
      roomId: 203,
      assigneeCallsign: null,
      routeId: 2,
      progressRatio: 0.45,
      confidence: 0.91,
      reason: 'RAD-203 detects 3 occupants staging near south corridor.',
      evidence: ['RAD-203 targets=3', 'Corridor hazard < 0.25'],
      updatedAtMs: timestampMs
    },
    {
      id: 4,
      parentMissionId: null,
      childMissionIds: [],
      kind: 'Search',
      priority: 'Critical',
      status: 'Assigned',
      title: 'Primary search Medical Bay 301 for missing occupant',
      floorId: 3,
      roomId: 301,
      assigneeCallsign: 'L2-VENT',
      routeId: 3,
      progressRatio: 0.3,
      confidence: 0.86,
      reason: 'SMK-301 smoke migration; last known location Medical Bay 301.',
      evidence: ['Occupant-04=Missing', 'SMK-301 elevated'],
      updatedAtMs: timestampMs
    },
    {
      id: 5,
      parentMissionId: null,
      childMissionIds: [],
      kind: 'Monitor',
      priority: 'Medium',
      status: 'Executing',
      title: 'RIT standby readiness in Ground Staging Control',
      floorId: 1,
      roomId: 102,
      assigneeCallsign: 'RIT-ALPHA',
      routeId: null,
      progressRatio: 1.0,
      confidence: 0.99,
      reason: 'Mandatory RIT coverage for interior Floor 1 teams.',
      evidence: ['RIT=RIT-ALPHA', 'SCBA=295 bar'],
      updatedAtMs: timestampMs
    },
    {
      id: 6,
      parentMissionId: 1,
      childMissionIds: [],
      kind: 'Medical',
      priority: 'Critical',
      status: tick > 32 ? 'Executing' : 'Queued',
      title: 'Post-extraction airway & trauma stabilization (Occupant-01)',
      floorId: 1,
      roomId: 101,
      assigneeCallsign: null,
      routeId: null,
      progressRatio: tick > 32 ? 0.5 : 0.0,
      confidence: 0.9,
      reason: 'Follows Mission #1 rescue completion.',
      evidence: ['Depends on Mission #1', 'High CO exposure'],
      updatedAtMs: timestampMs
    }
  ];

  const assignments: MissionAssignmentRecord[] = [
    {
      id: 1,
      missionId: 1,
      primaryCallsign: 'E1-RESCUE',
      backupCallsigns: ['E1-LEAD'],
      ritCallsign: 'RIT-ALPHA',
      workloadScore: 0.48,
      scbaMarginS: 1080
    },
    {
      id: 2,
      missionId: 2,
      primaryCallsign: 'E1-LEAD',
      backupCallsigns: ['E1-RESCUE'],
      ritCallsign: 'RIT-ALPHA',
      workloadScore: 0.52,
      scbaMarginS: 1020
    },
    {
      id: 3,
      missionId: 4,
      primaryCallsign: 'L2-VENT',
      backupCallsigns: [],
      ritCallsign: 'RIT-ALPHA',
      workloadScore: 0.35,
      scbaMarginS: 1520
    }
  ];

  const recommendations: CommandRecommendation[] = [
    {
      id: 1,
      kind: 'EvacuateFloor',
      title: 'Advisory: Evacuate Floor 1 Standard Wing',
      reason: 'Thermal Lab 201 untenable and CO plume migrating along 1F-Spine.',
      floorId: 2,
      roomId: 201,
      priority: 'ImmediateLifeSafety',
      confidence: 0.94,
      evidence: ['THM-201 > 300C', 'GAS-201 > 320 ppm'],
      advisoryOnly: true,
      operatorDecision: 'Pending'
    },
    {
      id: 2,
      kind: 'SealZone',
      title: 'Advisory: Close fire dampers for Zone-1 Kitchen & Lab',
      reason: 'Isolating Zone-1 prevents smoke migration into Stair-A stairwell.',
      floorId: 2,
      roomId: 202,
      priority: 'High',
      confidence: 0.91,
      evidence: ['Zone-1 isolated=false', 'SMK-301 vertical smoke'],
      advisoryOnly: true,
      operatorDecision: 'Pending'
    },
    {
      id: 3,
      kind: 'CloseElevator',
      title: 'Advisory: Recall Fire Lift 1 & prohibit civilian lift use',
      reason: 'Active fire hazard detected on Level 1.',
      floorId: 2,
      roomId: 201,
      priority: 'High',
      confidence: 0.95,
      evidence: ['Floor 2 hazardScore > 0.40'],
      advisoryOnly: true,
      operatorDecision: 'Pending'
    }
  ];

  const timeline: MissionTimelineEvent[] = [
    {
      sequence: 1,
      tick: 0,
      timestampMs: baseTime,
      category: 'Sensor',
      missionId: null,
      severity: 'Warning',
      summary: 'SMK-201 & THM-201 alarm triggered in Thermal Lab 201',
      source: 'SensorFusionEngine',
      bsmVersion: 1,
      graphVersion: 1
    },
    {
      sequence: 2,
      tick: 4,
      timestampMs: baseTime + 4000,
      category: 'Hazard',
      missionId: null,
      severity: 'Critical',
      summary: 'Thermal Lab 201 classified untenable; Zone-1 risk escalated',
      source: 'HazardEngine',
      bsmVersion: 2,
      graphVersion: 1
    },
    {
      sequence: 3,
      tick: 6,
      timestampMs: baseTime + 6000,
      category: 'Mission',
      missionId: 1,
      severity: 'Critical',
      summary: 'Mission #1 Rescue planned & assigned to E1-RESCUE',
      source: 'MissionPlanner',
      bsmVersion: 2,
      graphVersion: 2
    },
    {
      sequence: 4,
      tick: 12,
      timestampMs: baseTime + 12000,
      category: 'Responder',
      missionId: 2,
      severity: 'Info',
      summary: 'E1-LEAD entered Floor 1 via Stair-A West',
      source: 'FirefighterTwin',
      bsmVersion: 3,
      graphVersion: 2
    },
    {
      sequence: 5,
      tick: tick,
      timestampMs,
      category: 'Replay',
      missionId: null,
      severity: tick > 25 ? 'Warning' : 'Info',
      summary: `Simulation snapshot tick=${tick} synced cleanly`,
      source: 'SimulationEngine',
      bsmVersion: 3 + Math.floor(tick / 10),
      graphVersion: 2
    }
  ];

  const unsigned: Omit<DigitalTwinSnapshot, 'checksumFnv1a'> = {
    incidentId: 'INC-2026-SIM-0901',
    simulated: true,
    sourceMode: 'MockSimulation',
    tick,
    timestampMs,
    feedAgeMs: 42,
    feedStatus: tick > 30 ? 'Degraded' : 'Nominal',
    versions: {
      contractVersion: '1.0.0',
      bsmVersion: 3 + Math.floor(tick / 10),
      graphVersion: 2,
      missionVersion: 1 + Math.floor(tick / 8),
      snapshotVersion: tick + 1
    },
    building,
    sensors,
    fires,
    smoke,
    heatCells,
    gasClouds,
    occupants,
    firefighters,
    routes,
    missions,
    assignments,
    recommendations,
    timeline,
    metrics: {
      missionGenerationMs: 5.4,
      incrementalReplanMs: 0.58,
      recommendationMs: 0.24,
      victimCount: occupants.length,
      responderCount: firefighters.length,
      missionCount: missions.length
    }
  };

  return {
    ...unsigned,
    checksumFnv1a: computeSnapshotIntegrityDigest(unsigned)
  };
}

export function generateScenarioArchive(totalTicks = 40): readonly DigitalTwinSnapshot[] {
  const frames: DigitalTwinSnapshot[] = [];
  for (let t = 0; t < totalTicks; t += 1) {
    frames.push(buildSimulatedSnapshotAtTick(t));
  }
  return frames;
}
