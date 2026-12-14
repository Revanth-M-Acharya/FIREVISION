import type { DigitalTwinSnapshot } from '../../types/snapshot';

export type CinematicEventKind =
  | 'None'
  | 'Flashover'
  | 'Explosion'
  | 'VictimLocated'
  | 'StructuralCollapse'
  | 'GasLeak'
  | 'PowerRestoration'
  | 'SuppressionComplete'
  | 'MissionCompleted';

export interface VisualEventCue {
  readonly activeEvent: CinematicEventKind;
  readonly cameraShakeAmplitude: number;
  readonly flashIntensity: number;
  readonly particleMultiplier: number;
  readonly shockwaveRadiusM: number;
  readonly focusOrigin: readonly [number, number, number] | null;
}

export function evaluateVisualEventDirector(
  scenarioId: string,
  chapterIndex: number,
  chapterProgress: number,
  snapshot: DigitalTwinSnapshot
): VisualEventCue {
  const ch = chapterIndex + 1;
  const firstFire = snapshot.fires[0];
  const focusOrigin: readonly [number, number, number] | null = firstFire
    ? [firstFire.position.x, firstFire.position.y, firstFire.position.z]
    : null;

  if (ch >= 10 && chapterProgress >= 0.85) {
    return {
      activeEvent: 'MissionCompleted',
      cameraShakeAmplitude: 0,
      flashIntensity: 0,
      particleMultiplier: 0.4,
      shockwaveRadiusM: 0,
      focusOrigin
    };
  }

  if (scenarioId === 'explosion' && ch >= 4 && ch <= 5) {
    const decay = Math.max(0, 1 - chapterProgress * 1.4);
    return {
      activeEvent: 'Explosion',
      cameraShakeAmplitude: Number((0.45 * decay).toFixed(3)),
      flashIntensity: Number((1.8 * decay).toFixed(3)),
      particleMultiplier: 1.6,
      shockwaveRadiusM: Math.round(chapterProgress * 28),
      focusOrigin
    };
  }

  if (ch === 6 && chapterProgress < 0.6 && snapshot.fires.some((f) => f.heatReleaseKw > 350)) {
    return {
      activeEvent: 'Flashover',
      cameraShakeAmplitude: 0.12,
      flashIntensity: 0.65,
      particleMultiplier: 1.4,
      shockwaveRadiusM: 8,
      focusOrigin
    };
  }

  if (ch === 7 && snapshot.occupants.some((o) => o.trapped)) {
    return {
      activeEvent: 'VictimLocated',
      cameraShakeAmplitude: 0,
      flashIntensity: 0.15,
      particleMultiplier: 1.0,
      shockwaveRadiusM: 0,
      focusOrigin
    };
  }

  if ((scenarioId === 'gas-leak' || scenarioId === 'chemical-leak') && ch >= 3 && ch <= 5) {
    return {
      activeEvent: 'GasLeak',
      cameraShakeAmplitude: 0,
      flashIntensity: 0.1,
      particleMultiplier: 1.25,
      shockwaveRadiusM: 0,
      focusOrigin
    };
  }

  if (ch === 8) {
    return {
      activeEvent: 'SuppressionComplete',
      cameraShakeAmplitude: 0,
      flashIntensity: 0,
      particleMultiplier: 0.9,
      shockwaveRadiusM: 0,
      focusOrigin
    };
  }

  if (ch === 9) {
    return {
      activeEvent: 'PowerRestoration',
      cameraShakeAmplitude: 0,
      flashIntensity: 0.25,
      particleMultiplier: 0.5,
      shockwaveRadiusM: 0,
      focusOrigin
    };
  }

  return {
    activeEvent: 'None',
    cameraShakeAmplitude: 0,
    flashIntensity: 0,
    particleMultiplier: 1.0,
    shockwaveRadiusM: 0,
    focusOrigin
  };
}
