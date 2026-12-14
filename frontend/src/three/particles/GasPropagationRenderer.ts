import type { GasCloud } from '../../types/snapshot';

export type GasHazardKind = 'Toxic' | 'Flammable' | 'Unknown';

export interface GasVisualFrame {
  readonly id: number;
  readonly floorId: number;
  readonly kind: GasHazardKind;
  readonly colorHex: string;
  readonly density: number;
  readonly radiusM: number;
  readonly diluted: boolean;
}

export function evaluateGasVisualStates(
  gasClouds: readonly GasCloud[],
  scenarioId: string,
  chapterIndex: number,
  ventilationOpen: boolean
): readonly GasVisualFrame[] {
  const ch = chapterIndex + 1;
  const diluted = ventilationOpen || ch >= 9;
  const kind: GasHazardKind =
    scenarioId === 'gas-leak' || scenarioId === 'chemical-leak'
      ? 'Toxic'
      : scenarioId === 'explosion' || scenarioId === 'battery-lab-fire'
        ? 'Flammable'
        : 'Unknown';

  const colorHex = kind === 'Toxic' ? '#eab308' : kind === 'Flammable' ? '#f97316' : '#a855f7';

  return gasClouds.map((g) => {
    const effectiveDensity = Math.max(0.05, Math.min(0.85, g.density * (diluted ? 0.35 : 1)));
    return {
      id: g.id,
      floorId: g.floorId,
      kind,
      colorHex,
      density: Number(effectiveDensity.toFixed(3)),
      radiusM: Number((g.radiusM * (diluted ? 0.72 : 1.12)).toFixed(3)),
      diluted
    };
  });
}
