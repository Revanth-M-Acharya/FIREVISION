import type { DigitalTwinSnapshot, Point3D, SafeRoute } from '../types/snapshot';

export interface SprinklerZoneState {
  readonly id: string;
  readonly roomId: number;
  readonly floorId: number;
  readonly position: Point3D;
  readonly active: boolean;
  readonly flowLpm: number;
}

export interface FireDoorStatus {
  readonly id: string;
  readonly label: string;
  readonly floorId: number;
  readonly position: Point3D;
  readonly closed: boolean;
}

export interface DynamicBuildingFireState {
  readonly tick: number;
  readonly sprinklersActive: boolean;
  readonly smokeExtractionActive: boolean;
  readonly pressurizedStairwells: boolean;
  readonly fireDoorsClosed: boolean;
  readonly visibilityM: number;
  readonly fogDensity: number;
  readonly stairwellPressurePa: number;
  readonly extractionCfm: number;
  readonly blockedCorridorCount: number;
  readonly sprinklers: readonly SprinklerZoneState[];
  readonly fireDoors: readonly FireDoorStatus[];
  readonly effectiveRoutes: readonly SafeRoute[];
}

export function computeDynamicBuildingFireState(
  snapshot: DigitalTwinSnapshot
): DynamicBuildingFireState {
  const tick = snapshot.tick;
  const phase = Math.min(1, tick / 35);

  const sprinklersActive = tick >= 12;
  const pressurizedStairwells = tick >= 13;
  const smokeExtractionActive = tick >= 14;
  const fireDoorsClosed = tick >= 21;

  const avgSmokeOpacity =
    snapshot.smoke.reduce((s, p) => s + p.opacity, 0) / Math.max(1, snapshot.smoke.length);
  const extractionFactor = smokeExtractionActive ? 0.72 : 1.0;
  const visibilityM = Number(
    Math.max(4.5, 32 - avgSmokeOpacity * 24 * extractionFactor - phase * 6).toFixed(1)
  );
  const fogDensity = Number((0.0017 + avgSmokeOpacity * 0.0011 * extractionFactor).toFixed(5));

  const sprinklers: SprinklerZoneState[] = [
    {
      id: 'spr-201',
      roomId: 201,
      floorId: 2,
      position: { x: 16, y: 11.4, z: 18 },
      active: sprinklersActive,
      flowLpm: sprinklersActive ? 420 : 0
    },
    {
      id: 'spr-202',
      roomId: 202,
      floorId: 2,
      position: { x: 48, y: 11.4, z: 17 },
      active: sprinklersActive && tick >= 15,
      flowLpm: sprinklersActive && tick >= 15 ? 360 : 0
    }
  ];

  const fireDoors: FireDoorStatus[] = [
    {
      id: 'fd-201-n',
      label: 'Fire Door 201-North (Lab 201)',
      floorId: 2,
      position: { x: 16, y: 6.8, z: 34 },
      closed: fireDoorsClosed
    },
    {
      id: 'fd-202-s',
      label: 'Fire Door 202-South (Server Bay)',
      floorId: 2,
      position: { x: 48, y: 6.8, z: 34 },
      closed: fireDoorsClosed
    }
  ];

  // Dynamically adapt routes when corridor smoke & fire doors isolate Zone-1
  const effectiveRoutes: SafeRoute[] = snapshot.routes.map((route) => {
    if (route.id === 4 && tick >= 10) {
      return {
        ...route,
        kind: 'Blocked',
        maxHazard: Math.min(1, 0.85 + 0.12 * phase),
        label: 'Blocked Lab 201 North Portal (Fire Door Sealed)'
      };
    }
    if (route.id === 3 && tick >= 18) {
      return {
        ...route,
        kind: 'Caution',
        maxHazard: Number((0.45 + 0.15 * phase).toFixed(2)),
        label: '2F Search Route (Pressurized Stair-B Staging)'
      };
    }
    return route;
  });

  const blockedCorridorCount = effectiveRoutes.filter((r) => r.kind === 'Blocked').length;

  return {
    tick,
    sprinklersActive,
    smokeExtractionActive,
    pressurizedStairwells,
    fireDoorsClosed,
    visibilityM,
    fogDensity,
    stairwellPressurePa: pressurizedStairwells ? 35 : 0,
    extractionCfm: smokeExtractionActive ? 48500 : 0,
    blockedCorridorCount,
    sprinklers,
    fireDoors,
    effectiveRoutes
  };
}
