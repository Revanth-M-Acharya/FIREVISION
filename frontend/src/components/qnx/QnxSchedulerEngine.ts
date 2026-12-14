import type { QnxOrchestrationState } from '../../simulation/QnxOrchestrationEngine';
import { evaluateQnxPriorities, type PriorityVisualizationState } from './QnxPriorityVisualizer';

export interface QnxSchedulerSnapshot {
  readonly cpuCoreId: number;
  readonly currentThread: string;
  readonly currentPriority: number;
  readonly interruptActive: boolean;
  readonly taskSwitchCount: number;
  readonly dispatcherPreemption: boolean;
  readonly schedulingFreqHz: number;
  readonly priorityState: PriorityVisualizationState;
}

export function evaluateQnxScheduler(
  qnx: QnxOrchestrationState,
  chapterIndex: number,
  missionElapsedS: number,
  activeCheckpointPresent: boolean
): QnxSchedulerSnapshot {
  const criticalHazard =
    qnx.missionState.threatLevel === 'Critical' || qnx.missionState.threatLevel === 'High';
  const priorityState = evaluateQnxPriorities(
    chapterIndex,
    activeCheckpointPresent,
    criticalHazard
  );

  const runningBand =
    priorityState.bands.find((b) => b.queueState === 'RUNNING') ?? priorityState.bands[0]!;

  return {
    cpuCoreId: 0,
    currentThread: runningBand.threadName,
    currentPriority: runningBand.priority,
    interruptActive: activeCheckpointPresent || chapterIndex >= 2,
    taskSwitchCount: Math.max(1, Math.round(missionElapsedS * 14)),
    dispatcherPreemption: priorityState.preemptionActive,
    schedulingFreqHz: 1000,
    priorityState
  };
}
