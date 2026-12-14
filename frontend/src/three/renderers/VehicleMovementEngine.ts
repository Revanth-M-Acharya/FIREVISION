export type EmergencyVehicleKind = 'FireEngine' | 'Ambulance' | 'PoliceCruiser';

export interface VehicleKinematicsState {
  readonly id: string;
  readonly kind: EmergencyVehicleKind;
  readonly position: readonly [number, number, number];
  readonly yawRad: number;
  readonly speedMps: number;
  readonly braking: boolean;
  readonly lightBarFlashOn: boolean;
}

export function evaluateEmergencyVehicles(
  chapterIndex: number,
  chapterProgress: number,
  continuousTick: number
): readonly VehicleKinematicsState[] {
  const ch = chapterIndex + 1;
  if (ch < 4) return [];

  const arrivalT = ch === 4 ? Math.min(1, chapterProgress * 1.2) : 1;
  // Smooth ease-out deceleration into staging apron
  const eased = 1 - Math.pow(1 - arrivalT, 3);
  const flashA = Math.floor(continuousTick * 4) % 2 === 0;

  return [
    {
      id: 'veh-fire-1',
      kind: 'FireEngine',
      position: [Number((-18 + eased * 24).toFixed(2)), 0.4, 74],
      yawRad: eased < 0.9 ? 0.14 * (1 - eased) : 0,
      speedMps: arrivalT < 1 ? Number((7.5 * (1 - arrivalT)).toFixed(2)) : 0,
      braking: arrivalT > 0.72 && arrivalT < 1,
      lightBarFlashOn: flashA
    },
    {
      id: 'veh-ems-1',
      kind: 'Ambulance',
      position: [Number((-24 + eased * 22).toFixed(2)), 0.4, 80],
      yawRad: eased < 0.9 ? -0.1 * (1 - eased) : 0,
      speedMps: arrivalT < 1 ? Number((6.8 * (1 - arrivalT)).toFixed(2)) : 0,
      braking: arrivalT > 0.75 && arrivalT < 1,
      lightBarFlashOn: !flashA
    },
    {
      id: 'veh-pol-1',
      kind: 'PoliceCruiser',
      position: [Number((118 - eased * 18).toFixed(2)), 0.4, 72],
      yawRad: Math.PI,
      speedMps: arrivalT < 1 ? Number((6.2 * (1 - arrivalT)).toFixed(2)) : 0,
      braking: arrivalT > 0.75 && arrivalT < 1,
      lightBarFlashOn: flashA
    }
  ];
}
