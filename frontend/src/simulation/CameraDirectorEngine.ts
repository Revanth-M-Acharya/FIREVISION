import type { BuildingModel } from '../types/snapshot';

export type DirectorBeat =
  | 'BaselineOverview'
  | 'DetectionFocus'
  | 'FireSpread'
  | 'RobotAndDispatch'
  | 'EvacuationMuster'
  | 'CriticalAiDecision'
  | 'RescueAndTriage'
  | 'RecoveryOverview';

export interface CameraDirectorShot {
  readonly beat: DirectorBeat;
  readonly label: string;
  readonly position: readonly [number, number, number];
  readonly target: readonly [number, number, number];
}

export function computeCameraDirectorShot(
  tick: number,
  building: BuildingModel
): CameraDirectorShot {
  const fp = building.floors[0]?.footprint ?? { x: 0, y: 0, widthM: 140, heightM: 84 };
  const cx = fp.x + fp.widthM / 2;
  const cz = fp.y + fp.heightM / 2;

  if (tick < 2) {
    return {
      beat: 'BaselineOverview',
      label: 'Baseline Factory Overview',
      position: [cx + 114, 80, cz + 112],
      target: [cx, 6, cz]
    };
  }
  if (tick < 8) {
    return {
      beat: 'DetectionFocus',
      label: 'Multi-Stage Detection (Lab 201)',
      position: [44, 24, 44],
      target: [16, 8, 18]
    };
  }
  if (tick < 13) {
    return {
      beat: 'FireSpread',
      label: 'Fire Spread & Server 202 Exposure',
      position: [74, 26, 48],
      target: [32, 8, 18]
    };
  }
  if (tick < 18) {
    return {
      beat: 'RobotAndDispatch',
      label: 'Robot Recon & Firefighter Dispatch',
      position: [72, 22, 56],
      target: [44, 7.5, 28]
    };
  }
  if (tick < 24) {
    return {
      beat: 'EvacuationMuster',
      label: 'Worker Evacuation → Muster Zone A',
      position: [184, 28, 22],
      target: [144, 2, -6]
    };
  }
  if (tick < 29) {
    return {
      beat: 'CriticalAiDecision',
      label: 'Critical AI Replan & Interior Attack',
      position: [62, 22, 52],
      target: [32, 8, 28]
    };
  }
  if (tick < 34) {
    return {
      beat: 'RescueAndTriage',
      label: 'Victim Extraction & EMS Triage Bay',
      position: [146, 20, 114],
      target: [118, 2, 88]
    };
  }
  return {
    beat: 'RecoveryOverview',
    label: 'Containment & Post-Incident Recovery',
    position: [cx + 104, 70, cz + 102],
    target: [cx, 6, cz]
  };
}
