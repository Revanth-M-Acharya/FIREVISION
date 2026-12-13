import type { DigitalTwinSnapshot, FireHazardCell, HeatCell } from '../types/snapshot';

export type RecoveryStageId =
  | 'NotStarted'
  | 'ThermalCooling'
  | 'SmokeVentilation'
  | 'RobotInspection'
  | 'SafetyVerification'
  | 'PowerRestoration'
  | 'ProductionRestart';

export interface RecoveryMetrics {
  readonly coolingProgressPct: number;
  readonly airQualityClearedPct: number;
  readonly powerRestoredPct: number;
  readonly machinesRestarted: number;
  readonly workersReturned: number;
}

export interface RecoveryState {
  readonly tick: number;
  readonly recoveryActive: boolean;
  readonly stage: RecoveryStageId;
  readonly stageLabel: string;
  readonly recoveryProgressPct: number;
  readonly effectiveFires: readonly FireHazardCell[];
  readonly effectiveHeatCells: readonly HeatCell[];
  readonly metrics: RecoveryMetrics;
}

const RECOVERY_STAGES: readonly {
  readonly minTick: number;
  readonly id: RecoveryStageId;
  readonly label: string;
  readonly pct: number;
}[] = [
  { minTick: 34, id: 'ThermalCooling', label: 'Suppression & Thermal Cooling', pct: 20 },
  { minTick: 35, id: 'SmokeVentilation', label: 'High-Volume Smoke Ventilation', pct: 38 },
  { minTick: 36, id: 'RobotInspection', label: 'Autonomous Robot Structural Sweep', pct: 55 },
  { minTick: 37, id: 'SafetyVerification', label: 'Atmosphere & Gas Safety Verified', pct: 72 },
  { minTick: 38, id: 'PowerRestoration', label: '480V Bus & Facility Power Restored', pct: 88 },
  { minTick: 39, id: 'ProductionRestart', label: 'Machine Restart & Worker Return', pct: 100 }
];

export function computeRecoveryState(snapshot: DigitalTwinSnapshot): RecoveryState {
  const tick = snapshot.tick;
  if (tick < 34) {
    return {
      tick,
      recoveryActive: false,
      stage: 'NotStarted',
      stageLabel: 'Incident Active',
      recoveryProgressPct: 0,
      effectiveFires: snapshot.fires,
      effectiveHeatCells: snapshot.heatCells,
      metrics: {
        coolingProgressPct: 0,
        airQualityClearedPct: 0,
        powerRestoredPct: 0,
        machinesRestarted: 0,
        workersReturned: 0
      }
    };
  }

  let active = RECOVERY_STAGES[0];
  for (const s of RECOVERY_STAGES) {
    if (tick >= s.minTick) active = s;
  }
  const stage = active ?? RECOVERY_STAGES[0];
  if (!stage) {
    throw new Error('RECOVERY_STAGES must not be empty');
  }

  const coolRatio = Math.min(1, (tick - 33) / 6);
  const scaleFactor = Math.max(0.12, 1 - coolRatio * 0.88);

  const effectiveFires: FireHazardCell[] = snapshot.fires.map((f) => ({
    ...f,
    intensity: Number((f.intensity * scaleFactor).toFixed(2)),
    heatReleaseKw: Math.round(f.heatReleaseKw * scaleFactor),
    radiusM: Number(Math.max(1.2, f.radiusM * scaleFactor).toFixed(2))
  }));

  const effectiveHeatCells: HeatCell[] = snapshot.heatCells.map((h) => ({
    ...h,
    temperatureC: Math.round(28 + (h.temperatureC - 28) * scaleFactor),
    normalizedHeat: Number((h.normalizedHeat * scaleFactor).toFixed(2))
  }));

  return {
    tick,
    recoveryActive: true,
    stage: stage.id,
    stageLabel: stage.label,
    recoveryProgressPct: stage.pct,
    effectiveFires,
    effectiveHeatCells,
    metrics: {
      coolingProgressPct: Math.round(coolRatio * 100),
      airQualityClearedPct: tick >= 35 ? Math.min(100, Math.round(((tick - 34) / 5) * 100)) : 0,
      powerRestoredPct: tick >= 38 ? (tick >= 39 ? 100 : 75) : 0,
      machinesRestarted: tick >= 39 ? 4 : tick >= 38 ? 2 : 0,
      workersReturned: tick >= 39 ? 10 : 0
    }
  };
}
