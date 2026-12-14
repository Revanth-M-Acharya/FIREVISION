import type { FireHazardCell } from '../../types/snapshot';

export interface FireVisualFrame {
  readonly id: number;
  readonly floorId: number;
  readonly radiusM: number;
  readonly flameHeightM: number;
  readonly glowIntensity: number;
  readonly emberRate: number;
  readonly heatShimmerAmp: number;
  readonly suppressed: boolean;
}

export function evaluateFireVisualStates(
  fires: readonly FireHazardCell[],
  chapterIndex: number,
  continuousTick: number,
  sprinklersActive: boolean
): readonly FireVisualFrame[] {
  const ch = chapterIndex + 1;
  const suppressionFactor = ch >= 8 || sprinklersActive ? 0.55 : 1;

  return fires.map((f, idx) => {
    const pulse = 1 + 0.08 * Math.sin(continuousTick * 3.8 + idx);
    const growthScale = Math.min(1.4, Math.max(0.35, (continuousTick / 18) * suppressionFactor));
    const flameHeightM = Number(
      (Math.max(0.8, (f.heatReleaseKw / 220) * growthScale) * pulse).toFixed(3)
    );
    return {
      id: f.id,
      floorId: f.floorId,
      radiusM: Number((f.radiusM * growthScale).toFixed(3)),
      flameHeightM,
      glowIntensity: Number((1.2 * growthScale * pulse).toFixed(3)),
      emberRate: ch >= 8 ? 4 : Math.min(28, Math.round((f.heatReleaseKw / 35) * suppressionFactor)),
      heatShimmerAmp: Number((0.06 * growthScale).toFixed(3)),
      suppressed: ch >= 8 || sprinklersActive
    };
  });
}
