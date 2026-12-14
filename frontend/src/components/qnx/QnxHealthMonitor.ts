import type { QnxOrchestrationState } from '../../simulation/QnxOrchestrationEngine';
import type { DigitalTwinSnapshot } from '../../types/snapshot';

export type HealthIndicatorColor = 'green' | 'yellow' | 'red';

export interface QnxHealthMonitorMetrics {
  readonly cpuPct: number;
  readonly memoryPct: number;
  readonly threadCount: number;
  readonly messageQueueDepth: number;
  readonly schedulerState: string;
  readonly sensorHealthLabel: string;
  readonly serviceHealthLabel: string;
  readonly networkStatus: string;
  readonly watchdogStatus: string;
  readonly heartbeatLabel: string;
  readonly overallColor: HealthIndicatorColor;
}

export function evaluateQnxHealthMonitor(
  qnx: QnxOrchestrationState,
  snapshot: DigitalTwinSnapshot,
  chapterIndex: number,
  missionElapsedS: number
): QnxHealthMonitorMetrics {
  const healthySensors = snapshot.sensors.filter((s) => s.health === 'Healthy').length;
  const totalSensors = Math.max(1, snapshot.sensors.length);
  const cpuPct = Math.min(92, Math.max(12, Math.round(qnx.missionState.cpuPct)));
  const memoryPct = Math.min(88, Math.max(24, Math.round((qnx.missionState.memoryMb / 512) * 100)));

  const degraded = healthySensors < totalSensors;
  const overallColor: HealthIndicatorColor =
    snapshot.feedStatus === 'Disconnected'
      ? 'red'
      : degraded || chapterIndex >= 4
        ? 'yellow'
        : 'green';

  return {
    cpuPct,
    memoryPct,
    threadCount: 28 + Math.min(12, chapterIndex * 2),
    messageQueueDepth: Math.max(2, Math.round((chapterIndex + 1) * 3)),
    schedulerState: qnx.missionState.schedulerState,
    sensorHealthLabel: `${healthySensors}/${totalSensors} Nominal`,
    serviceHealthLabel: '7/7 Services Active',
    networkStatus: snapshot.feedStatus === 'Nominal' ? 'Mesh Locked' : snapshot.feedStatus,
    watchdogStatus: 'ARMED (0 Faults)',
    heartbeatLabel: `OK (${Math.round(missionElapsedS * 10) % 1000}ms)`,
    overallColor
  };
}
