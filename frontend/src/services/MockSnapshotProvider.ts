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
    siteName: 'AMC-01 Industrial Campus / QNX Twin',
    provenanceKind: 'SyntheticDemo',
    floors: [
      {
        id: 1,
        orderIndex: 0,
        label: 'G',
        kind: 'Ground',
        elevationM: 0,
        heightM: 6.2,
        footprint: { x: 0, y: 0, widthM: 140, heightM: 84 }
      },
      {
        id: 2,
        orderIndex: 1,
        label: '1',
        kind: 'Standard',
        elevationM: 6.8,
        heightM: 5.8,
        footprint: { x: 0, y: 0, widthM: 140, heightM: 84 }
      },
      {
        id: 3,
        orderIndex: 2,
        label: '2',
        kind: 'Standard',
        elevationM: 13.2,
        heightM: 5.0,
        footprint: { x: 0, y: 0, widthM: 140, heightM: 84 }
      },
      {
        id: 4,
        orderIndex: 3,
        label: 'M',
        kind: 'Mechanical',
        elevationM: 18.8,
        heightM: 4.4,
        footprint: { x: 14, y: 10, widthM: 112, heightM: 64 }
      }
    ],
    zones: [
      {
        id: 10,
        floorId: 1,
        name: 'Zone-G Power, Pump & Receiving',
        classification: 'FireCompartment',
        boundary: [
          { x: 0, y: 0 },
          { x: 74, y: 0 },
          { x: 74, y: 84 },
          { x: 0, y: 84 }
        ],
        isolated: false,
        hazardScore: 0.25,
        memberRooms: [101, 102, 104, 105, 107, 108, 109, 110, 111, 112, 113]
      },
      {
        id: 20,
        floorId: 2,
        name: 'Zone-1 Thermal Lab, Battery & Production',
        classification: 'FireCompartment',
        boundary: [
          { x: 0, y: 0 },
          { x: 96, y: 0 },
          { x: 96, y: 48 },
          { x: 0, y: 48 }
        ],
        isolated: false,
        hazardScore: 0.84,
        memberRooms: [201, 202, 203, 205, 206, 207, 208, 209, 210, 211, 212]
      },
      {
        id: 30,
        floorId: 3,
        name: 'Zone-2 R&D Labs, Control & Medical',
        classification: 'SmokeZone',
        boundary: [
          { x: 38, y: 0 },
          { x: 140, y: 0 },
          { x: 140, y: 84 },
          { x: 38, y: 84 }
        ],
        isolated: true,
        hazardScore: 0.42,
        memberRooms: [301, 302, 303, 304, 305, 306, 307, 308, 401, 402, 403, 404]
      }
    ],
    rooms: [
      // Ground Floor: Reception, Security, Emergency Control, Fire Station, Loading Dock/Truck Bay, Maintenance, Pump, Electrical, Generator, Warehouse, Storage
      {
        id: 101,
        floorId: 1,
        zoneId: 10,
        label: 'Visitor Reception & Lobby',
        type: 'Lobby',
        ceilingHeightM: 5.6,
        boundary: [
          { x: 2, y: 2 },
          { x: 24, y: 2 },
          { x: 24, y: 34 },
          { x: 2, y: 34 }
        ],
        hasWindow: true
      },
      {
        id: 102,
        floorId: 1,
        zoneId: 10,
        label: 'Site Security Checkpoint',
        type: 'Security',
        ceilingHeightM: 5.6,
        boundary: [
          { x: 26, y: 2 },
          { x: 46, y: 2 },
          { x: 46, y: 34 },
          { x: 26, y: 34 }
        ],
        hasWindow: true
      },
      {
        id: 109,
        floorId: 1,
        zoneId: 10,
        label: 'Emergency Control Room',
        type: 'Security',
        ceilingHeightM: 5.6,
        boundary: [
          { x: 48, y: 2 },
          { x: 70, y: 2 },
          { x: 70, y: 34 },
          { x: 48, y: 34 }
        ],
        hasWindow: true
      },
      {
        id: 110,
        floorId: 1,
        zoneId: 10,
        label: 'Campus Fire Station Bay',
        type: 'Emergency',
        ceilingHeightM: 5.8,
        boundary: [
          { x: 72, y: 2 },
          { x: 96, y: 2 },
          { x: 96, y: 34 },
          { x: 72, y: 34 }
        ]
      },
      {
        id: 104,
        floorId: 1,
        zoneId: 10,
        label: 'Loading Dock & Truck Bay',
        type: 'Logistics',
        ceilingHeightM: 5.8,
        boundary: [
          { x: 98, y: 2 },
          { x: 138, y: 2 },
          { x: 138, y: 34 },
          { x: 98, y: 34 }
        ]
      },
      {
        id: 105,
        floorId: 1,
        zoneId: 10,
        label: 'Main Electrical Room',
        type: 'Utility',
        ceilingHeightM: 5.4,
        boundary: [
          { x: 2, y: 48 },
          { x: 26, y: 48 },
          { x: 26, y: 82 },
          { x: 2, y: 82 }
        ]
      },
      {
        id: 112,
        floorId: 1,
        zoneId: 10,
        label: 'Diesel Generator Vault',
        type: 'Utility',
        ceilingHeightM: 5.4,
        boundary: [
          { x: 28, y: 48 },
          { x: 52, y: 48 },
          { x: 52, y: 82 },
          { x: 28, y: 82 }
        ]
      },
      {
        id: 108,
        floorId: 1,
        zoneId: 10,
        label: 'Fire Pump Room',
        type: 'Utility',
        ceilingHeightM: 5.4,
        boundary: [
          { x: 54, y: 48 },
          { x: 76, y: 48 },
          { x: 76, y: 82 },
          { x: 54, y: 82 }
        ]
      },
      {
        id: 111,
        floorId: 1,
        zoneId: 10,
        label: 'Facility Maintenance Hall',
        type: 'Mechanical',
        ceilingHeightM: 5.4,
        boundary: [
          { x: 78, y: 48 },
          { x: 102, y: 48 },
          { x: 102, y: 82 },
          { x: 78, y: 82 }
        ]
      },
      {
        id: 107,
        floorId: 1,
        zoneId: 10,
        label: 'Autonomous Warehouse & Storage',
        type: 'Warehouse',
        ceilingHeightM: 5.8,
        boundary: [
          { x: 104, y: 48 },
          { x: 138, y: 48 },
          { x: 138, y: 82 },
          { x: 104, y: 82 }
        ]
      },

      // Level 1: Thermal Lab 201, Server Facility 202, Battery Mfg 203, Production Line A/B, Assembly Hall, Robotics Cells, Machine Shop, Inspection, Packaging, Material Flow
      {
        id: 201,
        floorId: 2,
        zoneId: 20,
        label: 'Thermal Lab 201',
        type: 'Laboratory',
        ceilingHeightM: 5.4,
        boundary: [
          { x: 2, y: 2 },
          { x: 34, y: 2 },
          { x: 34, y: 34 },
          { x: 2, y: 34 }
        ],
        hasWindow: true
      },
      {
        id: 202,
        floorId: 2,
        zoneId: 20,
        label: 'Server Facility 202',
        type: 'DataCenter',
        ceilingHeightM: 5.4,
        boundary: [
          { x: 36, y: 2 },
          { x: 64, y: 2 },
          { x: 64, y: 34 },
          { x: 36, y: 34 }
        ],
        hasWindow: true
      },
      {
        id: 209,
        floorId: 2,
        zoneId: 20,
        label: 'Production Line A',
        type: 'AssemblyLine',
        ceilingHeightM: 5.4,
        boundary: [
          { x: 66, y: 2 },
          { x: 102, y: 2 },
          { x: 102, y: 34 },
          { x: 66, y: 34 }
        ],
        hasWindow: true
      },
      {
        id: 210,
        floorId: 2,
        zoneId: 20,
        label: 'Production Line B & Packaging',
        type: 'Packaging',
        ceilingHeightM: 5.4,
        boundary: [
          { x: 104, y: 2 },
          { x: 138, y: 2 },
          { x: 138, y: 34 },
          { x: 104, y: 34 }
        ],
        hasWindow: true
      },
      {
        id: 203,
        floorId: 2,
        zoneId: 20,
        label: 'Battery Manufacturing & Robotics Cells',
        type: 'BatteryCell',
        ceilingHeightM: 5.4,
        boundary: [
          { x: 2, y: 48 },
          { x: 48, y: 48 },
          { x: 48, y: 82 },
          { x: 2, y: 82 }
        ],
        hasWindow: true
      },
      {
        id: 206,
        floorId: 2,
        zoneId: 20,
        label: 'Assembly Hall & Machine Shop',
        type: 'Assembly',
        ceilingHeightM: 5.4,
        boundary: [
          { x: 50, y: 48 },
          { x: 96, y: 48 },
          { x: 96, y: 82 },
          { x: 50, y: 82 }
        ],
        hasWindow: true
      },
      {
        id: 205,
        floorId: 2,
        zoneId: 20,
        label: 'Quality Inspection & Material Flow',
        type: 'Inspection',
        ceilingHeightM: 5.4,
        boundary: [
          { x: 98, y: 48 },
          { x: 138, y: 48 },
          { x: 138, y: 82 },
          { x: 98, y: 82 }
        ],
        hasWindow: true
      },

      // Level 2: Medical Bay 301, Central Control Room, Research Labs, Battery Lab, Electronics Lab, Testing Area, Server Room, Meeting Rooms
      {
        id: 301,
        floorId: 3,
        zoneId: 30,
        label: 'Medical Bay 301 & Decontamination',
        type: 'CareRoom',
        ceilingHeightM: 4.6,
        boundary: [
          { x: 2, y: 2 },
          { x: 34, y: 2 },
          { x: 34, y: 34 },
          { x: 2, y: 34 }
        ],
        hasWindow: true
      },
      {
        id: 302,
        floorId: 3,
        zoneId: 30,
        label: 'Central Control Room',
        type: 'Security',
        ceilingHeightM: 4.6,
        boundary: [
          { x: 36, y: 2 },
          { x: 72, y: 2 },
          { x: 72, y: 34 },
          { x: 36, y: 34 }
        ],
        hasWindow: true
      },
      {
        id: 305,
        floorId: 3,
        zoneId: 30,
        label: 'Battery & Electronics Lab',
        type: 'ChemicalLab',
        ceilingHeightM: 4.6,
        boundary: [
          { x: 74, y: 2 },
          { x: 106, y: 2 },
          { x: 106, y: 34 },
          { x: 74, y: 34 }
        ],
        hasWindow: true
      },
      {
        id: 304,
        floorId: 3,
        zoneId: 30,
        label: 'Research & Environmental Testing Area',
        type: 'Laboratory',
        ceilingHeightM: 4.6,
        boundary: [
          { x: 108, y: 2 },
          { x: 138, y: 2 },
          { x: 138, y: 34 },
          { x: 108, y: 34 }
        ],
        hasWindow: true
      },
      {
        id: 303,
        floorId: 3,
        zoneId: 30,
        label: 'Executive Meeting Rooms & Rest Wing',
        type: 'Office',
        ceilingHeightM: 4.6,
        boundary: [
          { x: 2, y: 48 },
          { x: 64, y: 48 },
          { x: 64, y: 82 },
          { x: 2, y: 82 }
        ],
        hasWindow: true
      },
      {
        id: 308,
        floorId: 3,
        zoneId: 30,
        label: 'Core Server Room & Redundancy Vault',
        type: 'DataCenter',
        ceilingHeightM: 4.6,
        boundary: [
          { x: 66, y: 48 },
          { x: 138, y: 48 },
          { x: 138, y: 82 },
          { x: 66, y: 82 }
        ],
        hasWindow: true
      },

      // Level M: Mechanical Floor, HVAC, Cooling Towers, Water Plant, Pipe Network, Electrical Distribution
      {
        id: 401,
        floorId: 4,
        zoneId: 30,
        label: 'HVAC & Air Handling Penthouse',
        type: 'Mechanical',
        ceilingHeightM: 4.0,
        boundary: [
          { x: 18, y: 14 },
          { x: 64, y: 14 },
          { x: 64, y: 40 },
          { x: 18, y: 40 }
        ]
      },
      {
        id: 402,
        floorId: 4,
        zoneId: 30,
        label: 'Cooling Towers & Water Treatment Plant',
        type: 'Utility',
        ceilingHeightM: 4.0,
        boundary: [
          { x: 68, y: 14 },
          { x: 120, y: 14 },
          { x: 120, y: 40 },
          { x: 68, y: 40 }
        ]
      },
      {
        id: 403,
        floorId: 4,
        zoneId: 30,
        label: 'Process Pipe Network & Manifold Deck',
        type: 'Mechanical',
        ceilingHeightM: 4.0,
        boundary: [
          { x: 18, y: 46 },
          { x: 64, y: 46 },
          { x: 64, y: 70 },
          { x: 18, y: 70 }
        ]
      },
      {
        id: 404,
        floorId: 4,
        zoneId: 30,
        label: 'Electrical Distribution Switchgear Loft',
        type: 'Utility',
        ceilingHeightM: 4.0,
        boundary: [
          { x: 68, y: 46 },
          { x: 120, y: 46 },
          { x: 120, y: 70 },
          { x: 68, y: 70 }
        ]
      }
    ],
    doors: [
      {
        id: 1,
        floorId: 1,
        position: { x: 25, y: 0, z: 18 },
        widthM: 2.2,
        heightM: 2.8,
        rotationY: 0,
        open: true,
        fireRated: false
      },
      {
        id: 2,
        floorId: 1,
        position: { x: 47, y: 0, z: 18 },
        widthM: 2.2,
        heightM: 2.8,
        rotationY: 0,
        open: true,
        fireRated: true
      },
      {
        id: 3,
        floorId: 1,
        position: { x: 97, y: 0, z: 18 },
        widthM: 3.4,
        heightM: 3.6,
        rotationY: 0,
        open: true,
        fireRated: true
      },
      {
        id: 4,
        floorId: 1,
        position: { x: 52, y: 0, z: 48 },
        widthM: 2.4,
        heightM: 2.8,
        rotationY: Math.PI / 2,
        open: true,
        fireRated: true
      },
      {
        id: 5,
        floorId: 2,
        position: { x: 35, y: 6.8, z: 18 },
        widthM: 2.0,
        heightM: 2.6,
        rotationY: 0,
        open: false,
        fireRated: true
      },
      {
        id: 6,
        floorId: 2,
        position: { x: 20, y: 6.8, z: 34 },
        widthM: 2.2,
        heightM: 2.6,
        rotationY: Math.PI / 2,
        open: true,
        fireRated: true
      },
      {
        id: 7,
        floorId: 2,
        position: { x: 65, y: 6.8, z: 18 },
        widthM: 2.4,
        heightM: 2.8,
        rotationY: 0,
        open: true,
        fireRated: true
      },
      {
        id: 8,
        floorId: 2,
        position: { x: 103, y: 6.8, z: 18 },
        widthM: 2.4,
        heightM: 2.8,
        rotationY: 0,
        open: true,
        fireRated: true
      },
      {
        id: 9,
        floorId: 3,
        position: { x: 35, y: 13.2, z: 18 },
        widthM: 2.0,
        heightM: 2.6,
        rotationY: 0,
        open: false,
        fireRated: true
      },
      {
        id: 10,
        floorId: 3,
        position: { x: 73, y: 13.2, z: 18 },
        widthM: 2.0,
        heightM: 2.6,
        rotationY: 0,
        open: true,
        fireRated: true
      }
    ],
    windows: [
      {
        id: 1,
        floorId: 1,
        position: { x: 12, y: 0, z: 2 },
        widthM: 8.0,
        heightM: 2.6,
        rotationY: Math.PI / 2,
        breached: false
      },
      {
        id: 2,
        floorId: 1,
        position: { x: 58, y: 0, z: 2 },
        widthM: 10.0,
        heightM: 2.6,
        rotationY: Math.PI / 2,
        breached: false
      },
      {
        id: 3,
        floorId: 2,
        position: { x: 16, y: 6.8, z: 2 },
        widthM: 8.0,
        heightM: 2.4,
        rotationY: Math.PI / 2,
        breached: true
      },
      {
        id: 4,
        floorId: 2,
        position: { x: 50, y: 6.8, z: 2 },
        widthM: 8.0,
        heightM: 2.4,
        rotationY: Math.PI / 2,
        breached: false
      },
      {
        id: 5,
        floorId: 2,
        position: { x: 84, y: 6.8, z: 2 },
        widthM: 10.0,
        heightM: 2.4,
        rotationY: Math.PI / 2,
        breached: false
      },
      {
        id: 6,
        floorId: 3,
        position: { x: 18, y: 13.2, z: 2 },
        widthM: 8.0,
        heightM: 2.2,
        rotationY: Math.PI / 2,
        breached: false
      },
      {
        id: 7,
        floorId: 3,
        position: { x: 54, y: 13.2, z: 2 },
        widthM: 10.0,
        heightM: 2.2,
        rotationY: Math.PI / 2,
        breached: false
      }
    ],
    corridors: [
      {
        id: 201,
        floorId: 1,
        label: 'G-Main Industrial Logistics Spine',
        widthM: 7.5,
        start: { x: 2, y: 0, z: 41 },
        end: { x: 138, y: 0, z: 41 }
      },
      {
        id: 202,
        floorId: 2,
        label: '1F-Glass Corridor & Production Spine',
        widthM: 7.5,
        start: { x: 2, y: 6.8, z: 41 },
        end: { x: 138, y: 6.8, z: 41 }
      },
      {
        id: 203,
        floorId: 3,
        label: '2F-R&D Control Bridge Spine',
        widthM: 7.5,
        start: { x: 2, y: 13.2, z: 41 },
        end: { x: 138, y: 13.2, z: 41 }
      },
      {
        id: 204,
        floorId: 4,
        label: 'M-Main Pipe & Service Gallery',
        widthM: 5.0,
        start: { x: 16, y: 18.8, z: 43 },
        end: { x: 122, y: 18.8, z: 43 }
      }
    ],
    staircases: [
      {
        id: 301,
        label: 'Stair-A West Core',
        widthM: 4.0,
        position: { x: 108, y: 74 },
        enclosed: true,
        connectedFloors: [1, 2, 3, 4]
      },
      {
        id: 302,
        label: 'Stair-B Central Atrium',
        widthM: 4.0,
        position: { x: 70, y: 41 },
        enclosed: true,
        connectedFloors: [1, 2, 3, 4]
      },
      {
        id: 303,
        label: 'Stair-C East Fire Escape',
        widthM: 3.6,
        position: { x: 136, y: 74 },
        enclosed: false,
        connectedFloors: [1, 2, 3]
      },
      {
        id: 304,
        label: 'Stair-D Maintenance & Roof Access',
        widthM: 3.6,
        position: { x: 108, y: 16 },
        enclosed: true,
        connectedFloors: [1, 2, 3, 4]
      }
    ],
    elevators: [
      {
        id: 401,
        label: 'Fire Lift 1 (West)',
        cabWidthM: 3.6,
        cabHeightM: 3.2,
        position: { x: 96, y: 74 },
        firefighterServiceCapable: true,
        servedFloors: [1, 2, 3, 4]
      },
      {
        id: 402,
        label: 'Freight Lift 2 (East)',
        cabWidthM: 4.4,
        cabHeightM: 3.6,
        position: { x: 120, y: 74 },
        firefighterServiceCapable: true,
        servedFloors: [1, 2, 3, 4]
      },
      {
        id: 403,
        label: 'Material Lift 3 (Center)',
        cabWidthM: 4.0,
        cabHeightM: 3.4,
        position: { x: 46, y: 41 },
        firefighterServiceCapable: true,
        servedFloors: [1, 2, 3, 4]
      }
    ],
    exits: [
      {
        id: 501,
        floorId: 1,
        label: 'Exit North Reception',
        position: { x: 14, y: 0, z: 1 },
        widthM: 4.8,
        blocked: false
      },
      {
        id: 502,
        floorId: 1,
        label: 'Exit East Freight Dock',
        position: { x: 139, y: 0, z: 41 },
        widthM: 5.0,
        blocked: false
      },
      {
        id: 503,
        floorId: 1,
        label: 'Exit South Fire Bay',
        position: { x: 84, y: 0, z: 83 },
        widthM: 5.2,
        blocked: false
      },
      {
        id: 504,
        floorId: 1,
        label: 'Exit West Electrical',
        position: { x: 1, y: 0, z: 41 },
        widthM: 4.4,
        blocked: false
      },
      {
        id: 505,
        floorId: 1,
        label: 'Exit South Assembly',
        position: { x: 38, y: 0, z: 83 },
        widthM: 4.8,
        blocked: false
      },
      {
        id: 506,
        floorId: 1,
        label: 'Exit North Logistics',
        position: { x: 118, y: 0, z: 1 },
        widthM: 5.2,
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
      position: { x: 16, y: 6.8, z: 18 },
      intensity: 0.65 + 0.35 * phase,
      heatReleaseKw: 880 + Math.round(1120 * phase),
      radiusM: 4.2 + 2.2 * phase
    },
    {
      id: 2,
      floorId: 2,
      roomId: 202,
      position: { x: 48, y: 6.8, z: 17 },
      intensity: 0.3 + 0.55 * phase,
      heatReleaseKw: 340 + Math.round(620 * phase),
      radiusM: 3.0 + 1.8 * phase
    }
  ];

  const smoke: SmokePlume[] = [
    {
      id: 1,
      floorId: 2,
      roomId: 201,
      position: { x: 16, y: 7.8, z: 18 },
      opacity: 0.5 + 0.4 * phase,
      heightM: 4.4,
      radiusM: 9.0
    },
    {
      id: 2,
      floorId: 2,
      roomId: 202,
      position: { x: 48, y: 7.8, z: 17 },
      opacity: 0.35 + 0.42 * phase,
      heightM: 3.8,
      radiusM: 7.2
    },
    {
      id: 3,
      floorId: 3,
      roomId: 301,
      position: { x: 18, y: 14.2, z: 18 },
      opacity: 0.25 + 0.35 * phase,
      heightM: 3.5,
      radiusM: 7.5
    }
  ];

  const heatCells: HeatCell[] = [
    {
      id: 1,
      floorId: 2,
      roomId: 201,
      center: { x: 18, y: 6.95, z: 18 },
      widthM: 28,
      depthM: 24,
      temperatureC: Math.round(240 + 410 * phase),
      normalizedHeat: 0.55 + 0.42 * phase
    },
    {
      id: 2,
      floorId: 2,
      roomId: 202,
      center: { x: 50, y: 6.95, z: 18 },
      widthM: 24,
      depthM: 22,
      temperatureC: Math.round(95 + 190 * phase),
      normalizedHeat: 0.32 + 0.4 * phase
    },
    {
      id: 3,
      floorId: 2,
      roomId: 203,
      center: { x: 25, y: 6.95, z: 65 },
      widthM: 36,
      depthM: 26,
      temperatureC: Math.round(48 + 75 * phase),
      normalizedHeat: 0.18 + 0.22 * phase
    },
    {
      id: 4,
      floorId: 3,
      roomId: 301,
      center: { x: 18, y: 13.35, z: 18 },
      widthM: 28,
      depthM: 24,
      temperatureC: Math.round(42 + 65 * phase),
      normalizedHeat: 0.15 + 0.25 * phase
    }
  ];

  const gasClouds: GasCloud[] = [
    {
      id: 1,
      floorId: 2,
      roomId: 201,
      position: { x: 20, y: 7.6, z: 20 },
      coPpm: Math.round(320 + 680 * phase),
      density: 0.48 + 0.42 * phase,
      radiusM: 7.5
    },
    {
      id: 2,
      floorId: 3,
      roomId: 302,
      position: { x: 54, y: 14.0, z: 18 },
      coPpm: Math.round(80 + 210 * phase),
      density: 0.22 + 0.3 * phase,
      radiusM: 6.5
    }
  ];

  const sensors: SensorState[] = [
    {
      id: 1001,
      label: 'SMK-201',
      kind: 'Smoke',
      floorId: 2,
      roomId: 201,
      position: { x: 16, y: 11.4, z: 18 },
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
      position: { x: 8, y: 11.0, z: 8 },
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
      position: { x: 28, y: 10.2, z: 24 },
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
      position: { x: 25, y: 11.2, z: 64 },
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
      position: { x: 14, y: 5.0, z: 18 },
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
      position: { x: 18, y: 17.0, z: 18 },
      value: Number((0.24 + 0.35 * phase).toFixed(2)),
      unit: 'obs/m',
      health: tick > 30 ? 'Conflicting' : 'Healthy',
      confidence: tick > 30 ? 0.65 : 0.9,
      updatedAtMs: timestampMs
    },
    {
      id: 1007,
      label: 'GAS-305',
      kind: 'Gas',
      floorId: 3,
      roomId: 305,
      position: { x: 90, y: 17.0, z: 18 },
      value: Math.round(90 + 180 * phase),
      unit: 'ppm VOC',
      health: 'Healthy',
      confidence: 0.93,
      updatedAtMs: timestampMs
    },
    {
      id: 1008,
      label: 'THM-209',
      kind: 'ThermalCamera',
      floorId: 2,
      roomId: 209,
      position: { x: 84, y: 11.2, z: 18 },
      value: 41,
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
      roomId: 107,
      position: { x: 120, y: 5.0, z: 65 },
      value: 0.04,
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
      position: { x: 54, y: 17.0, z: 18 },
      value: 1,
      unit: 'active',
      health: 'Healthy',
      confidence: 0.99,
      updatedAtMs: timestampMs
    },
    {
      id: 1011,
      label: 'THM-210',
      kind: 'ThermalCamera',
      floorId: 2,
      roomId: 210,
      position: { x: 122, y: 11.2, z: 18 },
      value: 36,
      unit: '°C',
      health: 'Healthy',
      confidence: 0.96,
      updatedAtMs: timestampMs
    },
    {
      id: 1012,
      label: 'GAS-108',
      kind: 'Gas',
      floorId: 1,
      roomId: 108,
      position: { x: 64, y: 4.8, z: 64 },
      value: 18,
      unit: 'ppm CO',
      health: 'Healthy',
      confidence: 0.98,
      updatedAtMs: timestampMs
    }
  ];

  const occupants: OccupantState[] = [
    {
      id: 1,
      label: 'Occupant-01 (Trapped)',
      floorId: 2,
      roomId: 201,
      position: { x: 24, y: 6.9, z: 22 },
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
      position: { x: 50, y: 6.9, z: 20 },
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
      position: { x: 25 + phase * 14, y: 6.9, z: 62 },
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
      position: { x: 20, y: 13.3, z: 20 },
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
      position: { x: 56, y: 13.3, z: 22 },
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
      position: { x: 14, y: 0.1, z: 12 },
      bucket: tick > 15 ? 'AlreadyRescued' : 'AlreadySafe',
      priorityScore: 0,
      survivability: 1.0,
      dangerIndex: 0.02,
      trapped: false
    }
  ];

  const advance = phase * 16;
  const firefighters: FirefighterState[] = [
    {
      id: 1,
      callsign: 'E1-LEAD',
      floorId: 2,
      roomId: 201,
      position: { x: 38 - advance * 0.7, y: 6.9, z: 38 - advance * 0.9 },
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
      position: { x: 42 - advance * 0.65, y: 6.9, z: 34 },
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
      position: { x: 64 - advance * 0.9, y: 13.3, z: 38 },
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
      roomId: 109,
      position: { x: 56, y: 0.1, z: 24 },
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
        { x: 70, y: 0.6, z: 41 },
        { x: 70, y: 7.3, z: 41 },
        { x: 30, y: 7.3, z: 41 },
        { x: 24, y: 7.3, z: 22 }
      ],
      totalDistanceM: 72.5,
      estimatedTimeS: 54,
      maxHazard: 0.62
    },
    {
      id: 2,
      label: 'Battery & Production Egress Corridor (Safe)',
      missionId: 3,
      floorId: 2,
      kind: 'Safe',
      waypoints: [
        { x: 25, y: 7.3, z: 62 },
        { x: 108, y: 7.3, z: 62 },
        { x: 108, y: 7.3, z: 74 },
        { x: 108, y: 0.6, z: 74 },
        { x: 139, y: 0.6, z: 41 }
      ],
      totalDistanceM: 146.0,
      estimatedTimeS: 92,
      maxHazard: 0.18
    },
    {
      id: 3,
      label: '2F Search Route (Caution Smoke)',
      missionId: 4,
      floorId: 3,
      kind: 'Caution',
      waypoints: [
        { x: 70, y: 13.7, z: 41 },
        { x: 20, y: 13.7, z: 41 },
        { x: 20, y: 13.7, z: 20 }
      ],
      totalDistanceM: 76.0,
      estimatedTimeS: 62,
      maxHazard: 0.45
    },
    {
      id: 4,
      label: 'Blocked Lab North Portal',
      missionId: null,
      floorId: 2,
      kind: 'Blocked',
      waypoints: [
        { x: 16, y: 7.3, z: 18 },
        { x: 16, y: 7.3, z: 2 }
      ],
      totalDistanceM: 16.0,
      estimatedTimeS: 0,
      maxHazard: 0.94
    },
    {
      id: 5,
      label: 'Ground Fire Station to Central Atrium Route',
      missionId: 5,
      floorId: 1,
      kind: 'Safe',
      waypoints: [
        { x: 84, y: 0.6, z: 18 },
        { x: 84, y: 0.6, z: 41 },
        { x: 70, y: 0.6, z: 41 }
      ],
      totalDistanceM: 37.0,
      estimatedTimeS: 26,
      maxHazard: 0.08
    },
    {
      id: 6,
      label: 'East Production Line B Evacuation Spine',
      missionId: 3,
      floorId: 2,
      kind: 'Safe',
      waypoints: [
        { x: 120, y: 7.3, z: 18 },
        { x: 120, y: 7.3, z: 41 },
        { x: 136, y: 7.3, z: 74 },
        { x: 136, y: 0.6, z: 74 }
      ],
      totalDistanceM: 78.2,
      estimatedTimeS: 51,
      maxHazard: 0.14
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
      reason: 'Occupant-01 trapped under high heat & CO; Stair-B access open.',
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
      reason: 'Sustained HRR > 880 kW threatens Server Facility 202.',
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
      title: 'Evacuate Battery Manufacturing 203 via Stair-A',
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
      title: 'RIT standby readiness in Ground Fire Bay',
      floorId: 1,
      roomId: 109,
      assigneeCallsign: 'RIT-ALPHA',
      routeId: 5,
      progressRatio: 1.0,
      confidence: 0.99,
      reason: 'Mandatory RIT coverage for interior Level 1 teams.',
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
      title: 'Advisory: Evacuate Level 1 Assembly & Thermal Wing',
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
      title: 'Advisory: Close fire dampers for Zone-1 Thermal & Battery Mfg',
      reason: 'Isolating Zone-1 prevents smoke migration into Stair-B stairwell.',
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
      title: 'Advisory: Recall Fire Lift 1 & prohibit freight lift civilian use',
      reason: 'Active thermal hazard detected on Level 1.',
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
