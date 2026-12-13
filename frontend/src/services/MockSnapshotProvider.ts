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
    name: 'Synthetic Emergency Operations Facility',
    classification: 'Institutional',
    siteName: 'Sector-Alpha / QNX Demo Twin',
    provenanceKind: 'SyntheticDemo',
    floors: [
      {
        id: 1,
        orderIndex: 0,
        label: 'G',
        kind: 'Ground',
        elevationM: 0,
        heightM: 4.0,
        footprint: { x: 0, y: 0, widthM: 48, heightM: 32 }
      },
      {
        id: 2,
        orderIndex: 1,
        label: '1',
        kind: 'Standard',
        elevationM: 4.5,
        heightM: 3.6,
        footprint: { x: 0, y: 0, widthM: 48, heightM: 32 }
      },
      {
        id: 3,
        orderIndex: 2,
        label: '2',
        kind: 'Standard',
        elevationM: 8.6,
        heightM: 3.6,
        footprint: { x: 0, y: 0, widthM: 48, heightM: 32 }
      },
      {
        id: 4,
        orderIndex: 3,
        label: 'M',
        kind: 'Mechanical',
        elevationM: 12.7,
        heightM: 3.4,
        footprint: { x: 4, y: 4, widthM: 40, heightM: 24 }
      }
    ],
    zones: [
      {
        id: 10,
        floorId: 1,
        name: 'Zone-G West Lobby',
        classification: 'FireCompartment',
        boundary: [
          { x: 0, y: 0 },
          { x: 24, y: 0 },
          { x: 24, y: 32 },
          { x: 0, y: 32 }
        ],
        isolated: false,
        hazardScore: 0.25,
        memberRooms: [101, 102]
      },
      {
        id: 20,
        floorId: 2,
        name: 'Zone-1 Kitchen & Lab',
        classification: 'FireCompartment',
        boundary: [
          { x: 0, y: 0 },
          { x: 28, y: 0 },
          { x: 28, y: 20 },
          { x: 0, y: 20 }
        ],
        isolated: false,
        hazardScore: 0.84,
        memberRooms: [201, 202]
      },
      {
        id: 30,
        floorId: 3,
        name: 'Zone-2 Ward East',
        classification: 'SmokeZone',
        boundary: [
          { x: 18, y: 0 },
          { x: 48, y: 0 },
          { x: 48, y: 32 },
          { x: 18, y: 32 }
        ],
        isolated: true,
        hazardScore: 0.42,
        memberRooms: [301, 302]
      }
    ],
    rooms: [
      {
        id: 101,
        floorId: 1,
        zoneId: 10,
        label: 'Main Lobby',
        type: 'Lobby',
        ceilingHeightM: 3.6,
        boundary: [
          { x: 2, y: 2 },
          { x: 18, y: 2 },
          { x: 18, y: 14 },
          { x: 2, y: 14 }
        ],
        hasWindow: true
      },
      {
        id: 102,
        floorId: 1,
        zoneId: 10,
        label: 'Staging Control',
        type: 'Security',
        ceilingHeightM: 3.6,
        boundary: [
          { x: 20, y: 2 },
          { x: 36, y: 2 },
          { x: 36, y: 14 },
          { x: 20, y: 14 }
        ]
      },
      {
        id: 103,
        floorId: 1,
        zoneId: 10,
        label: 'Electrical Vault',
        type: 'Utility',
        ceilingHeightM: 3.6,
        boundary: [
          { x: 2, y: 18 },
          { x: 18, y: 18 },
          { x: 18, y: 30 },
          { x: 2, y: 30 }
        ]
      },
      {
        id: 201,
        floorId: 2,
        zoneId: 20,
        label: 'Thermal Lab 201',
        type: 'Laboratory',
        ceilingHeightM: 3.2,
        boundary: [
          { x: 2, y: 2 },
          { x: 16, y: 2 },
          { x: 16, y: 14 },
          { x: 2, y: 14 }
        ],
        hasWindow: true
      },
      {
        id: 202,
        floorId: 2,
        zoneId: 20,
        label: 'Server Wing 202',
        type: 'DataCenter',
        ceilingHeightM: 3.2,
        boundary: [
          { x: 18, y: 2 },
          { x: 34, y: 2 },
          { x: 34, y: 14 },
          { x: 18, y: 14 }
        ],
        hasWindow: true
      },
      {
        id: 203,
        floorId: 2,
        zoneId: 20,
        label: 'Conference 203',
        type: 'Office',
        ceilingHeightM: 3.2,
        boundary: [
          { x: 2, y: 18 },
          { x: 24, y: 18 },
          { x: 24, y: 30 },
          { x: 2, y: 30 }
        ],
        hasWindow: true
      },
      {
        id: 301,
        floorId: 3,
        zoneId: 30,
        label: 'Medical Bay 301',
        type: 'CareRoom',
        ceilingHeightM: 3.2,
        boundary: [
          { x: 2, y: 2 },
          { x: 20, y: 2 },
          { x: 20, y: 14 },
          { x: 2, y: 14 }
        ],
        hasWindow: true
      },
      {
        id: 302,
        floorId: 3,
        zoneId: 30,
        label: 'Ward East 302',
        type: 'Office',
        ceilingHeightM: 3.2,
        boundary: [
          { x: 22, y: 2 },
          { x: 44, y: 2 },
          { x: 44, y: 14 },
          { x: 22, y: 14 }
        ],
        hasWindow: true
      },
      {
        id: 401,
        floorId: 4,
        zoneId: 30,
        label: 'HVAC Penthouse',
        type: 'Mechanical',
        ceilingHeightM: 3.0,
        boundary: [
          { x: 8, y: 6 },
          { x: 36, y: 6 },
          { x: 36, y: 22 },
          { x: 8, y: 22 }
        ]
      }
    ],
    doors: [
      {
        id: 1,
        floorId: 1,
        position: { x: 18, y: 0, z: 8 },
        widthM: 1.4,
        heightM: 2.2,
        rotationY: 0,
        open: true,
        fireRated: false
      },
      {
        id: 2,
        floorId: 2,
        position: { x: 16, y: 4.5, z: 8 },
        widthM: 1.2,
        heightM: 2.2,
        rotationY: 0,
        open: false,
        fireRated: true
      },
      {
        id: 3,
        floorId: 2,
        position: { x: 12, y: 4.5, z: 14 },
        widthM: 1.4,
        heightM: 2.2,
        rotationY: Math.PI / 2,
        open: true,
        fireRated: true
      },
      {
        id: 4,
        floorId: 3,
        position: { x: 20, y: 8.6, z: 8 },
        widthM: 1.2,
        heightM: 2.2,
        rotationY: 0,
        open: false,
        fireRated: true
      }
    ],
    windows: [
      {
        id: 1,
        floorId: 1,
        position: { x: 8, y: 0, z: 2 },
        widthM: 3.6,
        heightM: 1.6,
        rotationY: Math.PI / 2,
        breached: false
      },
      {
        id: 2,
        floorId: 2,
        position: { x: 8, y: 4.5, z: 2 },
        widthM: 3.6,
        heightM: 1.6,
        rotationY: Math.PI / 2,
        breached: true
      },
      {
        id: 3,
        floorId: 3,
        position: { x: 32, y: 8.6, z: 2 },
        widthM: 4.0,
        heightM: 1.6,
        rotationY: Math.PI / 2,
        breached: false
      }
    ],
    corridors: [
      {
        id: 201,
        floorId: 1,
        label: 'G-Spine',
        widthM: 2.8,
        start: { x: 2, y: 0, z: 16 },
        end: { x: 44, y: 0, z: 16 }
      },
      {
        id: 202,
        floorId: 2,
        label: '1F-Spine',
        widthM: 2.8,
        start: { x: 2, y: 4.5, z: 16 },
        end: { x: 44, y: 4.5, z: 16 }
      },
      {
        id: 203,
        floorId: 3,
        label: '2F-Spine',
        widthM: 2.8,
        start: { x: 2, y: 8.6, z: 16 },
        end: { x: 44, y: 8.6, z: 16 }
      }
    ],
    staircases: [
      {
        id: 301,
        label: 'Stair-A West',
        widthM: 2.4,
        position: { x: 39, y: 26 },
        enclosed: true,
        connectedFloors: [1, 2, 3, 4]
      },
      {
        id: 302,
        label: 'Stair-B East',
        widthM: 2.4,
        position: { x: 44, y: 26 },
        enclosed: true,
        connectedFloors: [1, 2, 3]
      }
    ],
    elevators: [
      {
        id: 401,
        label: 'Fire Lift 1',
        cabWidthM: 2.4,
        cabHeightM: 2.4,
        position: { x: 34, y: 26 },
        firefighterServiceCapable: true,
        servedFloors: [1, 2, 3, 4]
      }
    ],
    exits: [
      {
        id: 501,
        floorId: 1,
        label: 'Exit North',
        position: { x: 10, y: 0, z: 1 },
        widthM: 2.6,
        blocked: false
      },
      {
        id: 502,
        floorId: 1,
        label: 'Exit East',
        position: { x: 46, y: 0, z: 16 },
        widthM: 2.6,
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
      position: { x: 9, y: 4.5, z: 8 },
      intensity: 0.55 + 0.45 * phase,
      heatReleaseKw: 680 + Math.round(920 * phase),
      radiusM: 2.4 + 1.4 * phase
    },
    {
      id: 2,
      floorId: 2,
      roomId: 202,
      position: { x: 24, y: 4.5, z: 7 },
      intensity: 0.25 + 0.55 * phase,
      heatReleaseKw: 220 + Math.round(540 * phase),
      radiusM: 1.6 + 1.0 * phase
    }
  ];

  const smoke: SmokePlume[] = [
    {
      id: 1,
      floorId: 2,
      roomId: 201,
      position: { x: 9, y: 5.5, z: 8 },
      opacity: 0.45 + 0.4 * phase,
      heightM: 3.1,
      radiusM: 5.5
    },
    {
      id: 2,
      floorId: 2,
      roomId: 202,
      position: { x: 24, y: 5.5, z: 8 },
      opacity: 0.3 + 0.45 * phase,
      heightM: 2.8,
      radiusM: 4.5
    },
    {
      id: 3,
      floorId: 3,
      roomId: 301,
      position: { x: 11, y: 9.6, z: 8 },
      opacity: 0.2 + 0.35 * phase,
      heightM: 2.5,
      radiusM: 4.8
    }
  ];

  const heatCells: HeatCell[] = [
    {
      id: 1,
      floorId: 2,
      roomId: 201,
      center: { x: 9, y: 4.65, z: 8 },
      widthM: 12,
      depthM: 10,
      temperatureC: Math.round(240 + 410 * phase),
      normalizedHeat: 0.55 + 0.42 * phase
    },
    {
      id: 2,
      floorId: 2,
      roomId: 202,
      center: { x: 26, y: 4.65, z: 8 },
      widthM: 12,
      depthM: 10,
      temperatureC: Math.round(95 + 190 * phase),
      normalizedHeat: 0.32 + 0.4 * phase
    },
    {
      id: 3,
      floorId: 2,
      roomId: 203,
      center: { x: 13, y: 4.65, z: 24 },
      widthM: 16,
      depthM: 10,
      temperatureC: Math.round(48 + 75 * phase),
      normalizedHeat: 0.18 + 0.22 * phase
    },
    {
      id: 4,
      floorId: 3,
      roomId: 301,
      center: { x: 11, y: 8.75, z: 8 },
      widthM: 14,
      depthM: 10,
      temperatureC: Math.round(42 + 65 * phase),
      normalizedHeat: 0.15 + 0.25 * phase
    }
  ];

  const gasClouds: GasCloud[] = [
    {
      id: 1,
      floorId: 2,
      roomId: 201,
      position: { x: 11, y: 5.2, z: 9 },
      coPpm: Math.round(320 + 680 * phase),
      density: 0.45 + 0.45 * phase,
      radiusM: 4.2
    },
    {
      id: 2,
      floorId: 3,
      roomId: 302,
      position: { x: 28, y: 9.2, z: 8 },
      coPpm: Math.round(80 + 210 * phase),
      density: 0.22 + 0.3 * phase,
      radiusM: 3.6
    }
  ];

  const sensors: SensorState[] = [
    {
      id: 1001,
      label: 'SMK-201',
      kind: 'Smoke',
      floorId: 2,
      roomId: 201,
      position: { x: 9, y: 7.4, z: 8 },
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
      position: { x: 4, y: 7.1, z: 4 },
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
      position: { x: 14, y: 6.4, z: 12 },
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
      position: { x: 12, y: 7.3, z: 22 },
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
      position: { x: 10, y: 3.2, z: 6 },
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
      position: { x: 11, y: 11.4, z: 8 },
      value: Number((0.24 + 0.35 * phase).toFixed(2)),
      unit: 'obs/m',
      health: tick > 30 ? 'Conflicting' : 'Healthy',
      confidence: tick > 30 ? 0.65 : 0.9,
      updatedAtMs: timestampMs
    }
  ];

  const occupants: OccupantState[] = [
    {
      id: 1,
      label: 'Occupant-01 (Trapped)',
      floorId: 2,
      roomId: 201,
      position: { x: 13, y: 4.6, z: 11 },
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
      position: { x: 29, y: 4.6, z: 9 },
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
      position: { x: 12 + phase * 4, y: 4.6, z: 24 },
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
      position: { x: 12, y: 8.7, z: 9 },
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
      position: { x: 31, y: 8.7, z: 10 },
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
      position: { x: 10, y: 0.1, z: 4 },
      bucket: tick > 15 ? 'AlreadyRescued' : 'AlreadySafe',
      priorityScore: 0,
      survivability: 1.0,
      dangerIndex: 0.02,
      trapped: false
    }
  ];

  const advance = phase * 6;
  const firefighters: FirefighterState[] = [
    {
      id: 1,
      callsign: 'E1-LEAD',
      floorId: 2,
      roomId: 201,
      position: { x: 16 - advance * 0.4, y: 4.6, z: 16 - advance * 0.5 },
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
      position: { x: 18 - advance * 0.3, y: 4.6, z: 14 },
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
      position: { x: 24, y: 8.7, z: 16 },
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
      position: { x: 26, y: 0.1, z: 12 },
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
      label: 'Primary Rescue Path (Stair-A -> Lab 201)',
      missionId: 1,
      floorId: 2,
      kind: 'Mission',
      waypoints: [
        { x: 39, y: 0.5, z: 26 },
        { x: 39, y: 4.9, z: 26 },
        { x: 39, y: 4.9, z: 16 },
        { x: 16, y: 4.9, z: 16 },
        { x: 13, y: 4.9, z: 11 }
      ],
      totalDistanceM: 41.2,
      estimatedTimeS: 38,
      maxHazard: 0.62
    },
    {
      id: 2,
      label: 'Occupant Egress Corridor (Safe)',
      missionId: 3,
      floorId: 2,
      kind: 'Safe',
      waypoints: [
        { x: 14, y: 4.9, z: 24 },
        { x: 39, y: 4.9, z: 24 },
        { x: 39, y: 4.9, z: 26 },
        { x: 39, y: 0.5, z: 26 },
        { x: 46, y: 0.5, z: 16 }
      ],
      totalDistanceM: 48.0,
      estimatedTimeS: 44,
      maxHazard: 0.18
    },
    {
      id: 3,
      label: '3F Search Route (Caution Smoke)',
      missionId: 4,
      floorId: 3,
      kind: 'Caution',
      waypoints: [
        { x: 39, y: 9.0, z: 26 },
        { x: 39, y: 9.0, z: 16 },
        { x: 12, y: 9.0, z: 16 },
        { x: 12, y: 9.0, z: 9 }
      ],
      totalDistanceM: 39.5,
      estimatedTimeS: 46,
      maxHazard: 0.45
    },
    {
      id: 4,
      label: 'Blocked Lab North Portal',
      missionId: null,
      floorId: 2,
      kind: 'Blocked',
      waypoints: [
        { x: 9, y: 4.9, z: 8 },
        { x: 8, y: 4.9, z: 2 }
      ],
      totalDistanceM: 6.1,
      estimatedTimeS: 0,
      maxHazard: 0.94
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
