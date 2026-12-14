import type { DigitalTwinSnapshot } from '../../types/snapshot';

export type QnxProcessRuntimeState =
  | 'Running'
  | 'Waiting'
  | 'Receiving'
  | 'Sending'
  | 'Blocked'
  | 'Recovered';

export interface QnxServiceProcessInfo {
  readonly pid: number;
  readonly serviceName: string;
  readonly state: QnxProcessRuntimeState;
  readonly priority: number;
  readonly memoryMb: number;
  readonly ipcMessagesCount: number;
}

export function evaluateQnxProcesses(
  chapterIndex: number,
  missionElapsedS: number,
  snapshot: DigitalTwinSnapshot,
  activeCheckpointPresent: boolean
): readonly QnxServiceProcessInfo[] {
  const ch = chapterIndex + 1;
  const phase = Math.floor(missionElapsedS) % 3;
  const faultedSensor = snapshot.sensors.some((s) => s.health !== 'Healthy');

  return [
    {
      pid: 101,
      serviceName: 'Sensor Service',
      state: faultedSensor && ch >= 8 ? 'Recovered' : phase === 0 ? 'Sending' : 'Running',
      priority: 200,
      memoryMb: 18,
      ipcMessagesCount: Math.round(missionElapsedS * 6)
    },
    {
      pid: 102,
      serviceName: 'Building Service',
      state: ch >= 4 ? (phase === 1 ? 'Receiving' : 'Running') : 'Waiting',
      priority: 180,
      memoryMb: 24,
      ipcMessagesCount: Math.round(missionElapsedS * 4)
    },
    {
      pid: 103,
      serviceName: 'Mission Service',
      state: activeCheckpointPresent ? 'Running' : phase === 2 ? 'Sending' : 'Running',
      priority: 255,
      memoryMb: 32,
      ipcMessagesCount: Math.round(missionElapsedS * 5)
    },
    {
      pid: 104,
      serviceName: 'Radio Service',
      state: ch >= 2 ? (phase === 1 ? 'Sending' : 'Receiving') : 'Waiting',
      priority: 120,
      memoryMb: 14,
      ipcMessagesCount: Math.round(missionElapsedS * 3)
    },
    {
      pid: 105,
      serviceName: 'Commander Service',
      state: activeCheckpointPresent ? 'Waiting' : 'Running',
      priority: 210,
      memoryMb: 28,
      ipcMessagesCount: Math.round(missionElapsedS * 2)
    },
    {
      pid: 106,
      serviceName: 'Analytics Service',
      state: activeCheckpointPresent ? 'Blocked' : 'Receiving',
      priority: 80,
      memoryMb: 22,
      ipcMessagesCount: Math.round(missionElapsedS * 2)
    },
    {
      pid: 107,
      serviceName: 'Logging Service',
      state: activeCheckpointPresent ? 'Blocked' : 'Waiting',
      priority: 50,
      memoryMb: 12,
      ipcMessagesCount: Math.round(missionElapsedS * 7)
    }
  ];
}
