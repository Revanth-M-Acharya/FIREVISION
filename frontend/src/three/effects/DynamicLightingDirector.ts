import type { VisualEventCue } from './VisualEventDirector';

export interface DynamicLightingPlan {
  readonly ambientIntensity: number;
  readonly keyLightIntensity: number;
  readonly fireGlowIntensity: number;
  readonly emergencyStrobeOn: boolean;
  readonly powerOutageActive: boolean;
  readonly generatorRecovered: boolean;
  readonly helmetLightIntensity: number;
}

export function evaluateDynamicLighting(
  scenarioId: string,
  chapterIndex: number,
  tick: number,
  fireCount: number,
  smokeAvgOpacity: number,
  visualEvent: VisualEventCue
): DynamicLightingPlan {
  const ch = chapterIndex + 1;
  const powerOutageActive =
    (scenarioId === 'electrical-fire' || scenarioId === 'explosion' || ch >= 4) && ch <= 8;
  const generatorRecovered = ch >= 9;

  const ambientBase = powerOutageActive ? 0.36 : generatorRecovered ? 0.72 : 0.68;
  const smokeAtten = Math.max(0.55, 1 - smokeAvgOpacity * 0.35);

  const strobePhase = Math.floor(tick * 2) % 2 === 0;
  const emergencyStrobeOn = ch >= 3 && ch <= 9 && strobePhase;

  const fireGlowIntensity =
    fireCount > 0
      ? Number((0.75 + Math.sin(tick * 3.1) * 0.2 + visualEvent.flashIntensity).toFixed(3))
      : 0;

  return {
    ambientIntensity: Number((ambientBase * smokeAtten).toFixed(3)),
    keyLightIntensity: Number(
      ((powerOutageActive ? 1.15 : 1.85) + visualEvent.flashIntensity * 0.5).toFixed(3)
    ),
    fireGlowIntensity,
    emergencyStrobeOn,
    powerOutageActive,
    generatorRecovered,
    helmetLightIntensity: powerOutageActive || smokeAvgOpacity > 0.35 ? 1.4 : 0.4
  };
}
