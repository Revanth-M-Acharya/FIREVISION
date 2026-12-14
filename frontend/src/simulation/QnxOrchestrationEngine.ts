import type { DigitalTwinSnapshot } from '../types/snapshot';

export interface QnxMissionState {
  readonly currentMode: string;
  readonly threatLevel: 'Nominal' | 'Elevated' | 'High' | 'Critical' | 'Contained';
  readonly decisionCycle: number;
  readonly schedulerState: string;
  readonly cpuPct: number;
  readonly memoryMb: number;
  readonly realtimeLatencyMs: number;
  readonly sensorConfidencePct: number;
  readonly determinismStatus: string;
  readonly failoverStatus: string;
}

export interface QnxFusionSensor {
  readonly id: string;
  readonly name:
    | 'Camera'
    | 'Thermal'
    | 'Smoke'
    | 'Heat'
    | 'Gas'
    | 'Occupancy'
    | 'Door Sensors'
    | 'Pressure'
    | 'Power'
    | 'BMS';
  readonly valueLabel: string;
  readonly confidencePct: number;
  readonly active: boolean;
}

export type PipelineStageName =
  | 'Incoming Event'
  | 'Evidence'
  | 'Confidence'
  | 'Reasoning'
  | 'Priority'
  | 'Decision'
  | 'Execution'
  | 'Verification'
  | 'Completed';

export interface QnxPipelineStage {
  readonly stage: PipelineStageName;
  readonly detail: string;
  readonly status: 'done' | 'active' | 'pending';
}

export interface QnxTimelineStep {
  readonly timestamp: string;
  readonly label: string;
  readonly reached: boolean;
}

export interface QnxResourceItem {
  readonly resource:
    | 'Fire Team'
    | 'Police'
    | 'Robots'
    | 'Medical'
    | 'Security'
    | 'Drone'
    | 'AGV'
    | 'Elevator'
    | 'Power Grid'
    | 'Water'
    | 'HVAC';
  readonly status: string;
  readonly active: boolean;
}

export interface QnxDecisionReason {
  readonly decision: string;
  readonly reason: string;
  readonly confidencePct: number;
}

export interface QnxOrchestrationState {
  readonly tick: number;
  readonly missionState: QnxMissionState;
  readonly incomingSensors: readonly QnxFusionSensor[];
  readonly pipeline: readonly QnxPipelineStage[];
  readonly activeDecision: QnxDecisionReason;
  readonly timeline: readonly QnxTimelineStep[];
  readonly resources: readonly QnxResourceItem[];
}

const PIPELINE_ORDER: readonly PipelineStageName[] = [
  'Incoming Event',
  'Evidence',
  'Confidence',
  'Reasoning',
  'Priority',
  'Decision',
  'Execution',
  'Verification',
  'Completed'
];

export function computeQnxOrchestrationState(snapshot: DigitalTwinSnapshot): QnxOrchestrationState {
  const tick = snapshot.tick;
  const maxTemp = snapshot.sensors.reduce((acc, s) => Math.max(acc, s.value), 22);
  const trappedCount = snapshot.occupants.filter((o) => o.trapped).length;
  const fireActive = tick >= 4 && tick < 34;

  const threatLevel: QnxMissionState['threatLevel'] =
    tick >= 34
      ? 'Contained'
      : tick >= 12
        ? 'Critical'
        : tick >= 8
          ? 'High'
          : tick >= 3
            ? 'Elevated'
            : 'Nominal';

  const missionState: QnxMissionState = {
    currentMode:
      tick < 3
        ? 'BASELINE_MONITOR'
        : tick < 8
          ? 'FUSION_VERIFY'
          : tick < 33
            ? 'QNX_AUTONOMOUS_CMD'
            : 'RECOVERY_VERIFY',
    threatLevel,
    decisionCycle: 1000 + tick * 25,
    schedulerState: 'FIFO-RT 250Hz LOCKED',
    cpuPct: fireActive ? 34 : 18,
    memoryMb: fireActive ? 412 : 348,
    realtimeLatencyMs: fireActive ? 1.8 : 1.1,
    sensorConfidencePct: tick >= 8 ? 99 : tick >= 4 ? 93 : 98,
    determinismStatus: '100% Deadlines Met',
    failoverStatus: 'Node-B Hot Standby'
  };

  const incomingSensors: QnxFusionSensor[] = [
    {
      id: 'cam',
      name: 'Camera',
      valueLabel: tick >= 5 ? 'Flame Lock' : 'Clear',
      confidencePct: tick >= 5 ? 99 : 96,
      active: tick >= 5
    },
    {
      id: 'thm',
      name: 'Thermal',
      valueLabel: `${Math.round(maxTemp)}°C`,
      confidencePct: tick >= 3 ? 98 : 95,
      active: tick >= 3
    },
    {
      id: 'smk',
      name: 'Smoke',
      valueLabel: tick >= 4 ? '0.82 obs/m' : '0.02 obs/m',
      confidencePct: tick >= 4 ? 98 : 99,
      active: tick >= 4
    },
    {
      id: 'heat',
      name: 'Heat',
      valueLabel: tick >= 4 ? '+14.2°C/s' : 'Nominal',
      confidencePct: tick >= 4 ? 97 : 96,
      active: tick >= 4
    },
    {
      id: 'gas',
      name: 'Gas',
      valueLabel: tick >= 6 ? 'CO 410 ppm' : '0 ppm',
      confidencePct: tick >= 6 ? 96 : 99,
      active: tick >= 6
    },
    {
      id: 'occ',
      name: 'Occupancy',
      valueLabel: `${snapshot.occupants.length} (${trappedCount} trapped)`,
      confidencePct: 95,
      active: tick >= 6
    },
    {
      id: 'door',
      name: 'Door Sensors',
      valueLabel: tick >= 12 ? 'FD-12 Sealed' : 'Open',
      confidencePct: 99,
      active: tick >= 12
    },
    {
      id: 'prs',
      name: 'Pressure',
      valueLabel: tick >= 13 ? 'Stair-B +35 Pa' : '0 Pa',
      confidencePct: 98,
      active: tick >= 13
    },
    {
      id: 'pwr',
      name: 'Power',
      valueLabel: tick >= 10 && tick < 34 ? 'Z1 Isolated' : '480V Online',
      confidencePct: 100,
      active: tick >= 10 && tick < 34
    },
    {
      id: 'bms',
      name: 'BMS',
      valueLabel: tick >= 4 ? 'Cell B4 382°C' : '26.1°C',
      confidencePct: 98,
      active: tick >= 4
    }
  ];

  // Deterministic stage mapping across ticks 0..39
  const activeStageIdx =
    tick < 3
      ? 0
      : tick < 6
        ? 1
        : tick < 8
          ? 2
          : tick < 11
            ? 3
            : tick < 14
              ? 4
              : tick < 18
                ? 5
                : tick < 28
                  ? 6
                  : tick < 34
                    ? 7
                    : 8;

  const stageDetails: Record<PipelineStageName, string> = {
    'Incoming Event': 'SMK-201 + THM-201 + BMS-203 stream',
    Evidence: 'IR-CAM-201 & CO 410 ppm correlated',
    Confidence: 'Bayesian fusion reached 99% lock',
    Reasoning: 'Lithium battery runaway in Lab 201',
    Priority: 'Occupant-01 extraction P1 Life Safety',
    Decision: 'Seal FD-12, lock HVAC, dispatch E1',
    Execution: 'Stair-B pressurized; suppression active',
    Verification: 'HRR decaying; Occupant-01 extracted',
    Completed: 'Zero hotspots; 480V bus restored'
  };

  const pipeline: QnxPipelineStage[] = PIPELINE_ORDER.map((stage, idx) => ({
    stage,
    detail: stageDetails[stage],
    status: idx < activeStageIdx ? 'done' : idx === activeStageIdx ? 'active' : 'pending'
  }));

  const activeDecision: QnxDecisionReason =
    tick >= 30
      ? {
          decision: 'Verify Zero Hotspots & Restore 480V Bus',
          reason: 'RECON-BOT-01 thermal sweep confirmed Lab 201 cooled below 42°C.',
          confidencePct: 99
        }
      : tick >= 21
        ? {
            decision: 'Initiate Interior Suppression & Extract Occupant-01',
            reason: 'Stair-B +35 Pa airlock verified; deluge + twin hoselines curb flashover.',
            confidencePct: 98
          }
        : tick >= 12
          ? {
              decision: 'Close Fire Door FD-12 & Isolate HVAC',
              reason: 'Smoke prediction indicates corridor contamination within 42 seconds.',
              confidencePct: 98
            }
          : {
              decision: 'Classify Lithium Battery Fire & Activate Zone Isolation',
              reason: 'IR-CAM-201 + BMS-203 confirmed thermal runaway in Cell Rack B4.',
              confidencePct: 99
            };

  const rawTimeline: readonly { timestamp: string; sec: number; label: string }[] = [
    { timestamp: '00:04', sec: 4, label: 'Smoke detected' },
    { timestamp: '00:07', sec: 7, label: 'Thermal anomaly confirmed' },
    { timestamp: '00:10', sec: 10, label: 'Room classified' },
    { timestamp: '00:12', sec: 12, label: 'Fire type identified' },
    { timestamp: '00:14', sec: 14, label: 'Evacuation calculated' },
    { timestamp: '00:16', sec: 16, label: 'Doors locked' },
    { timestamp: '00:18', sec: 18, label: 'HVAC isolated' },
    { timestamp: '00:21', sec: 21, label: 'Firefighters dispatched' },
    { timestamp: '00:25', sec: 25, label: 'Victim located' },
    { timestamp: '00:30', sec: 30, label: 'Suppression initiated' }
  ];

  const timeline: QnxTimelineStep[] = rawTimeline.map((item) => ({
    timestamp: item.timestamp,
    label: item.label,
    reached: tick >= item.sec
  }));

  const resources: QnxResourceItem[] = [
    {
      resource: 'Fire Team',
      status: tick >= 18 ? 'Interior Attack' : tick >= 14 ? 'EnRoute' : 'Standby',
      active: tick >= 14
    },
    {
      resource: 'Police',
      status: tick >= 14 ? 'Perimeter Sealed' : 'Gate Patrol',
      active: tick >= 14
    },
    { resource: 'Robots', status: tick >= 16 ? 'IR Recon Active' : 'Docked', active: tick >= 16 },
    {
      resource: 'Medical',
      status: tick >= 30 ? 'ALS Triage' : tick >= 14 ? 'South Staging' : 'Ready',
      active: tick >= 14
    },
    { resource: 'Security', status: tick >= 10 ? 'Muster Check' : 'Normal', active: tick >= 10 },
    { resource: 'Drone', status: tick >= 16 ? 'Thermal Overwatch' : 'Standby', active: tick >= 16 },
    {
      resource: 'AGV',
      status: tick >= 10 && tick < 34 ? 'E-Stop Halted' : 'Hauling',
      active: tick >= 10
    },
    { resource: 'Elevator', status: tick >= 9 ? 'Recalled Phase I' : 'Normal', active: tick >= 9 },
    {
      resource: 'Power Grid',
      status: tick >= 10 && tick < 34 ? 'Z1 Isolated' : '480V Nominal',
      active: tick >= 10
    },
    {
      resource: 'Water',
      status: tick >= 20 && tick < 34 ? 'Deluge 1,850 L/m' : 'Pressurized',
      active: tick >= 20
    },
    { resource: 'HVAC', status: tick >= 9 ? 'Dampers Locked' : 'Running', active: tick >= 9 }
  ];

  return {
    tick,
    missionState,
    incomingSensors,
    pipeline,
    activeDecision,
    timeline,
    resources
  };
}
