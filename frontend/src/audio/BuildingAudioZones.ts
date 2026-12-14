import type { FacilitySystemStates } from '../components/tablet/decisions/decisionTypes';
import type { DigitalTwinSnapshot } from '../types/snapshot';

export type BuildingAlarmKind =
  | 'fireAlarm'
  | 'gasAlarm'
  | 'structuralAlarm'
  | 'medicalAlarm'
  | 'evacuationAlarm'
  | 'powerFailure';

export type SpatialEmitterKind = 'fire' | 'alarm' | 'machinery' | 'vehicles' | 'explosions';

export interface SpatialAudioEmitter {
  readonly id: string;
  readonly kind: SpatialEmitterKind;
  readonly position: readonly [number, number, number];
  readonly intensity: number; // 0-1
}

export interface BuildingAudioZonePlan {
  readonly activeAlarms: readonly BuildingAlarmKind[];
  readonly emitters: readonly SpatialAudioEmitter[];
}

export function evaluateBuildingAudioZones(
  scenarioId: string,
  chapterIndex: number,
  snapshot: DigitalTwinSnapshot,
  facilitySystems: FacilitySystemStates
): BuildingAudioZonePlan {
  const ch = chapterIndex + 1;
  const activeAlarms: BuildingAlarmKind[] = [];

  if (ch >= 3 && (snapshot.fires.length > 0 || scenarioId.includes('fire'))) {
    activeAlarms.push('fireAlarm');
  }
  if (
    ch >= 3 &&
    (snapshot.gasClouds.some((g) => g.coPpm > 80) ||
      scenarioId.includes('gas') ||
      scenarioId === 'chemical-leak')
  ) {
    activeAlarms.push('gasAlarm');
  }
  if (ch >= 4 && scenarioId === 'explosion') {
    activeAlarms.push('structuralAlarm');
  }
  if (
    ch >= 2 &&
    (scenarioId === 'medical-emergency' || snapshot.occupants.some((o) => o.trapped))
  ) {
    activeAlarms.push('medicalAlarm');
  }
  if (ch >= 4 && ch <= 8) {
    activeAlarms.push('evacuationAlarm');
  }
  if (facilitySystems.powerIsolated || scenarioId === 'electrical-fire') {
    activeAlarms.push('powerFailure');
  }

  const emitters: SpatialAudioEmitter[] = [];

  for (const f of snapshot.fires.slice(0, 3)) {
    emitters.push({
      id: `emit-fire-${f.id}`,
      kind: 'fire',
      position: [f.position.x, f.position.y, f.position.z],
      intensity: Math.min(1, Math.max(0.2, f.heatReleaseKw / 900))
    });
  }

  if (activeAlarms.length > 0) {
    emitters.push({
      id: 'emit-alarm-core',
      kind: 'alarm',
      position: [24, 8, 22],
      intensity: ch >= 4 && ch <= 8 ? 0.75 : 0.4
    });
  }

  if (ch >= 1 && ch <= 5) {
    emitters.push({
      id: 'emit-machinery-1',
      kind: 'machinery',
      position: [58, 2, 48],
      intensity: facilitySystems.powerIsolated ? 0.1 : 0.45
    });
  }

  if (ch >= 5 && ch <= 9) {
    emitters.push({
      id: 'emit-vehicles-ext',
      kind: 'vehicles',
      position: [8, 1, 74],
      intensity: 0.55
    });
  }

  if (scenarioId === 'explosion' && ch >= 4 && ch <= 6) {
    emitters.push({
      id: 'emit-explosion-bay',
      kind: 'explosions',
      position: [18, 8, 20],
      intensity: 0.85
    });
  }

  return {
    activeAlarms,
    emitters
  };
}
