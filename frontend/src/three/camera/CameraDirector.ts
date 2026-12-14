import type { VisualEventCue } from '../effects/VisualEventDirector';

export function easeInOutCubic(t: number): number {
  const x = Math.max(0, Math.min(1, t));
  return x < 0.5 ? 4 * x * x * x : 1 - Math.pow(-2 * x + 2, 3) / 2;
}

export interface DirectedCameraAdjustment {
  readonly offset: readonly [number, number, number];
  readonly dampingFactor: number;
  readonly shakeOffset: readonly [number, number, number];
}

export function evaluateCameraChoreography(
  elapsedTimeS: number,
  shotType: string,
  baseDampingWeight: number,
  visualEvent: VisualEventCue
): DirectedCameraAdjustment {
  const motionScale = shotType === 'Hold' ? 0.42 : shotType === 'Wide' ? 0.75 : 1.0;

  const breatheX = Math.sin(elapsedTimeS * 0.28) * 0.22 * motionScale;
  const breatheY = Math.cos(elapsedTimeS * 0.22) * 0.12 * motionScale;
  const dollyZ = Math.sin(elapsedTimeS * 0.19) * 0.16 * motionScale;

  // Deterministic high-frequency shake only during active shock/explosion events
  const amp = visualEvent.cameraShakeAmplitude;
  const shakeX = amp > 0 ? Math.sin(elapsedTimeS * 47.0) * amp : 0;
  const shakeY = amp > 0 ? Math.cos(elapsedTimeS * 53.0) * amp * 0.7 : 0;
  const shakeZ = amp > 0 ? Math.sin(elapsedTimeS * 41.0) * amp * 0.5 : 0;

  return {
    offset: [breatheX + shakeX, breatheY + shakeY, dollyZ + shakeZ],
    dampingFactor: easeInOutCubic(Math.min(1, baseDampingWeight)),
    shakeOffset: [shakeX, shakeY, shakeZ]
  };
}
