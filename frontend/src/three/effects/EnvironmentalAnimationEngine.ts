import type { DigitalTwinSnapshot } from '../../types/snapshot';

export interface EnvironmentalAnimationState {
  readonly doorOpenRatio: number;
  readonly fireDoorLocked: boolean;
  readonly damperAngleRad: number;
  readonly hvacFanSpeedRps: number;
  readonly sprinklerMistActive: boolean;
  readonly wetFloorReflectivity: number;
  readonly elevatorParkedGround: boolean;
  readonly emergencyStripPulse: number;
}

export function evaluateEnvironmentalAnimations(
  chapterIndex: number,
  tick: number,
  snapshot: DigitalTwinSnapshot
): EnvironmentalAnimationState {
  const ch = chapterIndex + 1;
  const fireDoorsClosed = snapshot.building.doors.some((d) => d.fireRated && !d.open);
  const isolatedZones = snapshot.building.zones.filter((z) => z.isolated).length;

  const fireDoorLocked = ch >= 4 || fireDoorsClosed || isolatedZones > 0;
  const doorOpenRatio = fireDoorLocked ? 0 : 1;
  const damperAngleRad = fireDoorLocked ? Math.PI / 2 : 0;
  const hvacFanSpeedRps = ch >= 4 && ch <= 7 ? 0 : ch >= 8 ? 3.5 : 1.8;
  const sprinklerMistActive = ch >= 6 && ch <= 8 && snapshot.fires.length > 0;
  const wetFloorReflectivity = sprinklerMistActive ? 0.65 : ch >= 8 ? 0.35 : 0.1;

  return {
    doorOpenRatio,
    fireDoorLocked,
    damperAngleRad: Number(damperAngleRad.toFixed(3)),
    hvacFanSpeedRps,
    sprinklerMistActive,
    wetFloorReflectivity,
    elevatorParkedGround: ch >= 3,
    emergencyStripPulse: Number((0.5 + 0.5 * Math.sin(tick * 4.2)).toFixed(3))
  };
}
