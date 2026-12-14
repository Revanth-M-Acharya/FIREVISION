export interface PriorityBandInfo {
  readonly priority: 255 | 200 | 180 | 120 | 50;
  readonly threadName: string;
  readonly subsystem: string;
  readonly queueState: 'RUNNING' | 'READY' | 'BLOCKED';
  readonly preempted: boolean;
  readonly boosted: boolean;
}

export interface PriorityVisualizationState {
  readonly bands: readonly PriorityBandInfo[];
  readonly readyQueueCount: number;
  readonly blockedQueueCount: number;
  readonly runningQueueCount: number;
  readonly preemptionActive: boolean;
  readonly priorityBoostActive: boolean;
}

export function evaluateQnxPriorities(
  chapterIndex: number,
  activeCheckpointPresent: boolean,
  criticalHazardActive: boolean
): PriorityVisualizationState {
  const ch = chapterIndex + 1;
  const emergencyActive = ch >= 3 || criticalHazardActive;
  const preemptionActive = emergencyActive || activeCheckpointPresent;
  const priorityBoostActive = activeCheckpointPresent || ch >= 4;

  const bands: PriorityBandInfo[] = [
    {
      priority: 255,
      threadName: 'irq_life_safety_dispatch',
      subsystem: 'Interrupt / Safety Core',
      queueState: preemptionActive ? 'RUNNING' : 'READY',
      preempted: false,
      boosted: priorityBoostActive
    },
    {
      priority: 200,
      threadName: 'svc_sensor_fusion',
      subsystem: 'Sensor Manager',
      queueState: preemptionActive ? 'READY' : 'RUNNING',
      preempted: preemptionActive && activeCheckpointPresent,
      boosted: emergencyActive
    },
    {
      priority: 180,
      threadName: 'svc_building_containment',
      subsystem: 'Building / Fire Doors',
      queueState: ch >= 4 ? 'READY' : 'BLOCKED',
      preempted: false,
      boosted: ch >= 4
    },
    {
      priority: 120,
      threadName: 'svc_radio_telemetry',
      subsystem: 'Emergency Mesh IPC',
      queueState: 'READY',
      preempted: preemptionActive,
      boosted: false
    },
    {
      priority: 50,
      threadName: 'ui_analytics_logger',
      subsystem: 'Telemetry & BlackBox',
      queueState: preemptionActive ? 'BLOCKED' : 'READY',
      preempted: preemptionActive,
      boosted: false
    }
  ];

  return {
    bands,
    readyQueueCount: bands.filter((b) => b.queueState === 'READY').length,
    blockedQueueCount: bands.filter((b) => b.queueState === 'BLOCKED').length,
    runningQueueCount: bands.filter((b) => b.queueState === 'RUNNING').length,
    preemptionActive,
    priorityBoostActive
  };
}
