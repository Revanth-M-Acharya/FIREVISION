import type { FloorModel } from '../../types/snapshot';

export type BuildingFootprint = FloorModel['footprint'];

export interface VehicleTransform {
  readonly position: readonly [number, number, number];
  readonly rotationY: number;
  readonly lightsActive: boolean;
  readonly pumpActive: boolean;
  readonly hoseDeployedRatio: number;
}

export interface VehicleChoreography {
  readonly fireEngine: VehicleTransform;
  readonly ambulance: VehicleTransform;
  readonly stageLabel:
    | 'EnRoute'
    | 'Arriving'
    | 'ReversingAndParking'
    | 'DeployedAndPumping'
    | 'MedicalHandover';
}

function clamp01(v: number): number {
  return Math.max(0, Math.min(1, v));
}

function smoothstep01(t: number): number {
  const x = clamp01(t);
  return x * x * (3 - 2 * x);
}

/**
 * Pure presentation-layer vehicle choreography synchronized to simulation tick.
 * Animates arrival, reverse-in bay alignment, beacon lights, pump activation,
 * hoseline deployment, and EMS handover staging without altering simulation state.
 */
export function computeVehicleChoreography(
  tick: number,
  fp: BuildingFootprint,
  bayY = -0.155
): VehicleChoreography {
  const apronZ = fp.y + fp.heightM + 8.5;
  const fireBayX = fp.x + 24;
  const emsBayX = fp.x + fp.widthM - 24;

  // Fire Engine arrives during dispatch window (ticks 20 -> 24.5)
  const fireApproach = smoothstep01((tick - 20) / 3.4);
  const firePark = smoothstep01((tick - 23.2) / 1.5);
  const fireX = fp.x - 42 + (fireBayX - (fp.x - 42)) * fireApproach;
  const fireZ = apronZ + (1 - firePark) * 2.2;
  const fireRot = Math.PI * 0.5 + (1 - firePark) * 0.28;
  const pumpActive = tick >= 24.5 && tick <= 35;
  const hoseDeployedRatio = tick < 24.5 ? 0 : clamp01((tick - 24.5) / 2.5);

  // Ambulance arrives shortly after Fire Engine and reverses cleanly into EMS bay
  const emsApproach = smoothstep01((tick - 20.5) / 3.6);
  const emsReverse = smoothstep01((tick - 23.6) / 1.6);
  const emsX = fp.x + fp.widthM + 42 + (emsBayX - (fp.x + fp.widthM + 42)) * emsApproach;
  const emsZ = apronZ + (1 - emsReverse) * 2.5;
  const emsRot = -Math.PI * 0.5 - (1 - emsReverse) * 0.34;

  const lightsActive = tick >= 20 && tick <= 36;
  const stageLabel: VehicleChoreography['stageLabel'] =
    tick < 21
      ? 'EnRoute'
      : tick < 23.5
        ? 'Arriving'
        : tick < 25
          ? 'ReversingAndParking'
          : tick >= 32
            ? 'MedicalHandover'
            : 'DeployedAndPumping';

  return {
    fireEngine: {
      position: [fireX, bayY, fireZ],
      rotationY: fireRot,
      lightsActive,
      pumpActive,
      hoseDeployedRatio
    },
    ambulance: {
      position: [emsX, bayY, emsZ],
      rotationY: emsRot,
      lightsActive,
      pumpActive: false,
      hoseDeployedRatio: 0
    },
    stageLabel
  };
}

export interface SuppressionVisualState {
  readonly waterSprayIntensity: number;
  readonly steamIntensity: number;
  readonly flameScale: number;
  readonly smokeReductionFactor: number;
  readonly coolingRatio: number;
  readonly extinguished: boolean;
}

/**
 * Pure presentation-layer fire suppression visual progression synchronized to tick:
 * water jets -> rising steam -> localized cooling -> flame shrinking -> smoke clearing -> extinguished.
 */
export function computeSuppressionVisualState(tick: number): SuppressionVisualState {
  const waterRampIn = smoothstep01((tick - 28) / 2.2);
  const waterRampOut = tick <= 34 ? 1 : 1 - smoothstep01((tick - 34) / 2.8);
  const waterSprayIntensity = Number((waterRampIn * waterRampOut).toFixed(3));

  const steamIn = smoothstep01((tick - 29.5) / 2.0);
  const steamOut = tick <= 35.5 ? 1 : 1 - smoothstep01((tick - 35.5) / 3.0);
  const steamIntensity = Number((steamIn * steamOut).toFixed(3));

  const coolingRatio = Number(smoothstep01((tick - 28.5) / 7.5).toFixed(3));
  const flameScale = Number(Math.max(0.12, 1 - coolingRatio * 0.88).toFixed(3));
  const smokeReductionFactor = Number(Math.max(0.18, 1 - coolingRatio * 0.82).toFixed(3));
  const extinguished = tick >= 36;

  return {
    waterSprayIntensity,
    steamIntensity,
    flameScale,
    smokeReductionFactor,
    coolingRatio,
    extinguished
  };
}
