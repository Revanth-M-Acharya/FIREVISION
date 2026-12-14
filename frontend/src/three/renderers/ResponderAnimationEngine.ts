import type { FirefighterState } from '../../types/snapshot';

export type ResponderVisualPose =
  | 'Walking'
  | 'Running'
  | 'Searching'
  | 'Rescuing'
  | 'TreatingCasualty'
  | 'UsingExtinguisher'
  | 'DeployingHose'
  | 'OpeningDoor'
  | 'StandingBy'
  | 'HoldingPosition'
  | 'Returning'
  | 'MedicalTreatment';

export interface ResponderKinematicsFrame {
  readonly id: number;
  readonly pose: ResponderVisualPose;
  readonly smoothedSpeedMps: number;
  readonly yawRad: number;
  readonly stridePhaseRad: number;
  readonly armRaiseRad: number;
  readonly spacingOffset: readonly [number, number, number];
}

export function mapFirefighterToPose(ff: FirefighterState): ResponderVisualPose {
  switch (ff.state) {
    case 'InteriorAttack':
      return 'DeployingHose';
    case 'SearchAndRescue':
      return 'Rescuing';
    case 'EnRoute':
      return 'Running';
    case 'Exiting':
      return 'Returning';
    case 'EmergencyMayday':
      return 'HoldingPosition';
    case 'RITStandby':
      return 'StandingBy';
    case 'Standby':
    default:
      return 'StandingBy';
  }
}

export function evaluateResponderKinematics(
  ff: FirefighterState,
  index: number,
  continuousTick: number,
  prevYawRad = 0
): ResponderKinematicsFrame {
  const pose = mapFirefighterToPose(ff);
  const moving = pose === 'Running' || pose === 'Returning' || pose === 'Rescuing';
  const baseSpeed = pose === 'Running' ? 3.2 : moving ? 1.8 : 0;

  // Smooth acceleration/deceleration curve from continuous tick phase
  const accelRamp = Math.min(1, Math.max(0.15, (continuousTick % 4) / 1.5));
  const smoothedSpeedMps = Number((baseSpeed * accelRamp).toFixed(2));

  // Anticipation & smooth turning radius interpolation
  const targetYaw = ((index * 1.1 + continuousTick * 0.08) % (Math.PI * 2)) - Math.PI;
  const yawDiff = targetYaw - prevYawRad;
  const yawRad = Number((prevYawRad + yawDiff * 0.18).toFixed(3));

  const stridePhaseRad = moving
    ? Number(((continuousTick * 5.2 + index) % (Math.PI * 2)).toFixed(3))
    : 0;
  const armRaiseRad =
    pose === 'DeployingHose' || pose === 'UsingExtinguisher'
      ? 0.85
      : pose === 'Rescuing'
        ? 0.55
        : 0.15 * Math.sin(stridePhaseRad);

  // Teammate corridor spacing offset to prevent overlapping
  const lateralOffset = ((index % 3) - 1) * 0.55;
  const depthOffset = Math.floor(index / 3) * 0.6;

  return {
    id: ff.id,
    pose,
    smoothedSpeedMps,
    yawRad,
    stridePhaseRad,
    armRaiseRad: Number(armRaiseRad.toFixed(3)),
    spacingOffset: [lateralOffset, 0, depthOffset]
  };
}
