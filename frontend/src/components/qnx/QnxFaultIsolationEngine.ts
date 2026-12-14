import type { DigitalTwinSnapshot } from '../../types/snapshot';

export type FaultIsolationStage =
  | 'Component Failure'
  | 'Isolation'
  | 'Fallback'
  | 'Recovery'
  | 'Healthy';

export interface QnxFaultIsolationState {
  readonly activeStage: FaultIsolationStage;
  readonly affectedComponent: string;
  readonly fallbackAction: string;
  readonly missionContinuity: string;
  readonly stages: readonly { stage: FaultIsolationStage; reached: boolean }[];
}

const STAGE_ORDER: readonly FaultIsolationStage[] = [
  'Component Failure',
  'Isolation',
  'Fallback',
  'Recovery',
  'Healthy'
];

export function evaluateQnxFaultIsolation(
  snapshot: DigitalTwinSnapshot,
  chapterIndex: number
): QnxFaultIsolationState {
  const ch = chapterIndex + 1;
  const faultedSensor = snapshot.sensors.find((s) => s.health !== 'Healthy');

  let activeStage: FaultIsolationStage = 'Healthy';
  if (faultedSensor) {
    if (ch <= 5) activeStage = 'Isolation';
    else if (ch <= 7) activeStage = 'Fallback';
    else if (ch === 8) activeStage = 'Recovery';
    else activeStage = 'Healthy';
  } else if (ch === 7) {
    activeStage = 'Fallback';
  } else if (ch === 8) {
    activeStage = 'Recovery';
  }

  const activeIdx = STAGE_ORDER.indexOf(activeStage);

  return {
    activeStage,
    affectedComponent: faultedSensor
      ? `${faultedSensor.kind} (${faultedSensor.id})`
      : 'Smoke Sensor Array #2 (Simulated Fault Drill)',
    fallbackAction: 'Redundant Cross-Zone Sensor Activated',
    missionContinuity: 'Mission Continues Without Interruption',
    stages: STAGE_ORDER.map((stage, i) => ({
      stage,
      reached: i <= activeIdx || activeStage === 'Healthy'
    }))
  };
}
