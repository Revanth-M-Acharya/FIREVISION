import type { SmokePlume } from '../../types/snapshot';

export type SmokeDensityTier = 'Light' | 'Medium' | 'Dense';

export interface SmokeVisualFrame {
  readonly id: number;
  readonly floorId: number;
  readonly densityTier: SmokeDensityTier;
  readonly colorHex: string;
  readonly opacity: number;
  readonly ceilingLayerThicknessM: number;
  readonly radiusM: number;
  readonly visibilityFactor: number;
}

export function evaluateSmokeVisualStates(
  smokePlumes: readonly SmokePlume[],
  chapterIndex: number,
  ventilationOpen: boolean,
  positivePressureActive: boolean
): readonly SmokeVisualFrame[] {
  const ch = chapterIndex + 1;
  const dilutionFactor =
    (ventilationOpen ? 0.65 : 1) * (positivePressureActive ? 0.8 : 1) * (ch >= 9 ? 0.45 : 1);

  return smokePlumes.map((s) => {
    const effectiveOpacity = Math.max(0.08, Math.min(0.92, s.opacity * dilutionFactor));
    const densityTier: SmokeDensityTier =
      effectiveOpacity >= 0.6 ? 'Dense' : effectiveOpacity >= 0.32 ? 'Medium' : 'Light';
    const colorHex =
      densityTier === 'Dense' ? '#1e293b' : densityTier === 'Medium' ? '#475569' : '#94a3b8';

    return {
      id: s.id,
      floorId: s.floorId,
      densityTier,
      colorHex,
      opacity: Number(effectiveOpacity.toFixed(3)),
      ceilingLayerThicknessM: Number(Math.min(2.4, 0.45 + effectiveOpacity * 1.8).toFixed(3)),
      radiusM: Number((s.radiusM * (ch >= 4 ? 1.18 : 0.95)).toFixed(3)),
      visibilityFactor: Number(Math.max(0.15, 1 - effectiveOpacity).toFixed(3))
    };
  });
}
