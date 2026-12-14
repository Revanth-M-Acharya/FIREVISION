import type { QnxOrchestrationState } from '../../simulation/QnxOrchestrationEngine';

export interface QnxCpuAndRealtimeMetrics {
  readonly coreUsagePct: number;
  readonly kernelTimePct: number;
  readonly userTimePct: number;
  readonly idlePct: number;
  readonly interruptLoadPct: number;
  readonly schedulingFreqHz: number;
  readonly decisionLatencyMs: number;
  readonly sensorLatencyMs: number;
  readonly ipcLatencyUs: number;
  readonly missionUpdateTimeMs: number;
  readonly renderingTimeMs: number;
  readonly storyClockTick: number;
  readonly synchronizationState: string;
  readonly targetFps: number;
  readonly actualFps: number;
  readonly updateFrequencyHz: number;
}

export function evaluateQnxCpuAndMetrics(
  qnx: QnxOrchestrationState,
  tick: number,
  fps: number,
  synchronized: boolean
): QnxCpuAndRealtimeMetrics {
  const coreUsagePct = Math.min(90, Math.max(12, Math.round(qnx.missionState.cpuPct)));
  const kernelTimePct = Math.round(coreUsagePct * 0.32);
  const userTimePct = coreUsagePct - kernelTimePct;
  const idlePct = Math.max(5, 100 - coreUsagePct);
  const interruptLoadPct = Math.min(18, Math.max(2, Math.round(kernelTimePct * 0.4)));

  return {
    coreUsagePct,
    kernelTimePct,
    userTimePct,
    idlePct,
    interruptLoadPct,
    schedulingFreqHz: 1000,
    decisionLatencyMs: 0.42,
    sensorLatencyMs: Number(qnx.missionState.realtimeLatencyMs.toFixed(2)),
    ipcLatencyUs: 18,
    missionUpdateTimeMs: 0.85,
    renderingTimeMs: fps > 0 ? Number((1000 / Math.max(1, fps)).toFixed(1)) : 16.6,
    storyClockTick: Number(tick.toFixed(1)),
    synchronizationState: synchronized ? 'LOCKED 1:1' : 'RECOVERING',
    targetFps: 60,
    actualFps: fps,
    updateFrequencyHz: 60
  };
}
