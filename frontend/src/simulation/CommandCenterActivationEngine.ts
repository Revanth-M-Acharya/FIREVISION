import type { DigitalTwinSnapshot } from '../types/snapshot';
import { computeMultiStageDetectionState } from './MultiStageDetectionEngine';

export type CommandPosture = 'Baseline' | 'Alert' | 'Emergency' | 'QnxAuthoritative';

export interface SubsystemHealthItem {
  readonly name: string;
  readonly status: 'Nominal' | 'Elevated' | 'Degraded' | 'Authoritative';
}

export interface CommandCommEntry {
  readonly id: string;
  readonly tick: number;
  readonly channel: 'Dispatch' | 'Sensor' | 'Radio' | 'QNX';
  readonly sender: string;
  readonly message: string;
}

export interface CommandCenterActivationState {
  readonly posture: CommandPosture;
  readonly bannerTitle: string;
  readonly bannerDetail: string;
  readonly aiConfidencePct: number;
  readonly totalHeatReleaseKw: number;
  readonly fireGrowthPct: number;
  readonly victimCount: number;
  readonly responderCount: number;
  readonly pendingDecisionsCount: number;
  readonly activeMissionsCount: number;
  readonly subsystemHealth: readonly SubsystemHealthItem[];
  readonly liveComms: readonly CommandCommEntry[];
}

const COMM_SCRIPT: readonly CommandCommEntry[] = [
  {
    id: 'comm-0',
    tick: 0,
    channel: 'QNX',
    sender: 'ControlRoom',
    message: 'AMC-01 Shift B telemetry nominal; 12 sensors online'
  },
  {
    id: 'comm-2',
    tick: 2,
    channel: 'Sensor',
    sender: 'THM-201',
    message: 'Localized +14°C/s thermal rise in Thermal Lab 201'
  },
  {
    id: 'comm-5',
    tick: 5,
    channel: 'Sensor',
    sender: 'GAS-201',
    message: 'CO concentration >410 ppm; pyrolysis confirmed'
  },
  {
    id: 'comm-8',
    tick: 8,
    channel: 'QNX',
    sender: 'SensorFusion',
    message: 'False-alarm hypotheses rejected; hazard confidence 90%'
  },
  {
    id: 'comm-11',
    tick: 11,
    channel: 'Dispatch',
    sender: 'Dispatcher',
    message: 'Facility alarm active; Engine 1 & Ladder 2 dispatched'
  },
  {
    id: 'comm-14',
    tick: 14,
    channel: 'QNX',
    sender: 'QNX-Core',
    message: 'QNX SDP 8.0 supervisor assumed deterministic dispatch'
  },
  {
    id: 'comm-18',
    tick: 18,
    channel: 'Radio',
    sender: 'E1-RESCUE',
    message: 'Advancing Stair-B corridor toward trapped Occupant-01'
  },
  {
    id: 'comm-26',
    tick: 26,
    channel: 'Sensor',
    sender: 'GAS-201',
    message: 'Sensor GAS-201 thermal stress; confidence degraded to 72%'
  },
  {
    id: 'comm-31',
    tick: 31,
    channel: 'Radio',
    sender: 'E1-LEAD',
    message: 'Holding fire front in Lab 201; protecting Server 202'
  },
  {
    id: 'comm-33',
    tick: 33,
    channel: 'Dispatch',
    sender: 'E1-RESCUE',
    message: 'Occupant-01 extraction complete; medical handoff queued'
  }
];

export function computeCommandCenterActivationState(
  snapshot: DigitalTwinSnapshot
): CommandCenterActivationState {
  const detection = computeMultiStageDetectionState(snapshot);
  const tick = snapshot.tick;

  let posture: CommandPosture = 'Baseline';
  let bannerTitle = 'NORMAL FACTORY OPERATIONS — CONTINUOUS MONITORING';
  if (detection.qnxTakeoverActive) {
    posture = 'QnxAuthoritative';
    bannerTitle = 'QNX SDP 8.0 AUTHORITATIVE EMERGENCY ORCHESTRATION';
  } else if (detection.emergencyMode || detection.alarmActive) {
    posture = 'Emergency';
    bannerTitle = 'EMERGENCY MODE ACTIVE — CONFIRMED FIRE IN THERMAL LAB 201';
  } else if (detection.stageIndex >= 1) {
    posture = 'Alert';
    bannerTitle = `SENSOR ANOMALY ESCALATION — ${detection.stageLabel.toUpperCase()}`;
  }

  const totalHeatReleaseKw = snapshot.fires.reduce((sum, f) => sum + f.heatReleaseKw, 0);
  const baselineHrrKw = 1220;
  const fireGrowthPct = Math.max(
    0,
    Math.round(((totalHeatReleaseKw - baselineHrrKw) / baselineHrrKw) * 100)
  );

  const hasFaultySensor = snapshot.sensors.some(
    (s) => s.health === 'Degraded' || s.health === 'Conflicting' || s.health === 'Offline'
  );

  const subsystemHealth: SubsystemHealthItem[] = [
    {
      name: 'QNX Core',
      status: detection.qnxTakeoverActive ? 'Authoritative' : 'Nominal'
    },
    {
      name: 'Sensor Fusion',
      status: hasFaultySensor ? 'Degraded' : detection.stageIndex >= 4 ? 'Elevated' : 'Nominal'
    },
    {
      name: 'Hazard Engine',
      status: detection.alarmActive ? 'Elevated' : 'Nominal'
    },
    {
      name: 'Mission Planner',
      status: detection.emergencyMode ? 'Authoritative' : 'Nominal'
    }
  ];

  const liveComms = COMM_SCRIPT.filter((c) => c.tick <= tick);

  return {
    posture,
    bannerTitle,
    bannerDetail: `${detection.stageLabel} • ${snapshot.missions.filter((m) => m.status === 'Executing').length} executing missions`,
    aiConfidencePct: detection.aiConfidencePct,
    totalHeatReleaseKw,
    fireGrowthPct,
    victimCount: snapshot.occupants.length,
    responderCount: snapshot.firefighters.length,
    pendingDecisionsCount: snapshot.recommendations.filter((r) => r.operatorDecision === 'Pending')
      .length,
    activeMissionsCount: snapshot.missions.filter(
      (m) => m.status === 'Executing' || m.status === 'Assigned'
    ).length,
    subsystemHealth,
    liveComms
  };
}
