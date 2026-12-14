import type { VisualEventCue } from '../effects/VisualEventDirector';

export type ParticlePoolKind =
  | 'FireEmbers'
  | 'SmokeParticles'
  | 'Steam'
  | 'Dust'
  | 'Debris'
  | 'WaterSpray'
  | 'Foam'
  | 'Sparks'
  | 'ElectricalArcs'
  | 'FallingFragments';

export interface ParticleLodBudget {
  readonly lodTier: 'HIGH' | 'MEDIUM' | 'LOW';
  readonly maxParticlesTotal: number;
  readonly countsByKind: Readonly<Record<ParticlePoolKind, number>>;
}

export function evaluateParticleBudget(
  fps: number,
  reducedMotion: boolean,
  sprinklersActive: boolean,
  scenarioId: string,
  visualEvent: VisualEventCue
): ParticleLodBudget {
  const lodTier: ParticleLodBudget['lodTier'] =
    reducedMotion || fps < 30 ? 'LOW' : fps < 50 ? 'MEDIUM' : 'HIGH';

  const scale = lodTier === 'HIGH' ? 1.0 : lodTier === 'MEDIUM' ? 0.55 : 0.25;
  const mult = scale * visualEvent.particleMultiplier;

  const countsByKind: Record<ParticlePoolKind, number> = {
    FireEmbers: Math.round(40 * mult),
    SmokeParticles: Math.round(65 * mult),
    Steam: sprinklersActive ? Math.round(35 * mult) : 0,
    Dust: visualEvent.activeEvent === 'Explosion' ? Math.round(45 * mult) : Math.round(10 * mult),
    Debris: visualEvent.activeEvent === 'Explosion' ? Math.round(24 * mult) : 0,
    WaterSpray: sprinklersActive ? Math.round(50 * mult) : 0,
    Foam: scenarioId === 'chemical-leak' ? Math.round(30 * mult) : 0,
    Sparks: scenarioId === 'electrical-fire' ? Math.round(28 * mult) : Math.round(8 * mult),
    ElectricalArcs: scenarioId === 'electrical-fire' ? Math.round(12 * mult) : 0,
    FallingFragments: visualEvent.activeEvent === 'StructuralCollapse' ? Math.round(18 * mult) : 0
  };

  const maxParticlesTotal = Object.values(countsByKind).reduce((s, n) => s + n, 0);

  return {
    lodTier,
    maxParticlesTotal,
    countsByKind
  };
}
