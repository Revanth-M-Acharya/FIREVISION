import type { DigitalTwinSnapshot, MissionTimelineEvent, SensorState } from '../types/snapshot';

export type DetectionStageId =
  | 'Normal'
  | 'HeatAnomaly'
  | 'TemperatureIncrease'
  | 'SmokeParticles'
  | 'GasSensors'
  | 'ThermalCamera'
  | 'CrossValidation'
  | 'FalseAlarmVerification'
  | 'AiConfidenceIncreases'
  | 'FireConfirmed'
  | 'Alarm'
  | 'EmergencyMode'
  | 'QnxTakeover';

export type SensorReactionState =
  | 'Normal'
  | 'PreAlarm'
  | 'Triggered'
  | 'CrossValidated'
  | 'Degraded'
  | 'Conflicting';

export interface SensorReactionInfo {
  readonly sensorId: number;
  readonly label: string;
  readonly reaction: SensorReactionState;
  readonly summary: string;
}

export interface MultiStageDetectionState {
  readonly tick: number;
  readonly stage: DetectionStageId;
  readonly stageLabel: string;
  readonly stageIndex: number;
  readonly totalStages: number;
  readonly aiConfidencePct: number;
  readonly falseAlarmRejected: boolean;
  readonly alarmActive: boolean;
  readonly emergencyMode: boolean;
  readonly qnxTakeoverActive: boolean;
  readonly sensorReactions: Readonly<Record<number, SensorReactionInfo>>;
  readonly timelineEvents: readonly MissionTimelineEvent[];
}

interface StageDefinition {
  readonly minTick: number;
  readonly id: DetectionStageId;
  readonly label: string;
  readonly aiConfidencePct: number;
  readonly category: MissionTimelineEvent['category'];
  readonly severity: MissionTimelineEvent['severity'];
  readonly source: string;
  readonly summary: string;
}

export const DETECTION_STAGES: readonly StageDefinition[] = [
  {
    minTick: 0,
    id: 'Normal',
    label: 'Normal Baseline Monitoring',
    aiConfidencePct: 8,
    category: 'Sensor',
    severity: 'Info',
    source: 'SensorFusionEngine',
    summary: 'All 12 AMC-01 sensors operating within baseline thermal and gas envelopes'
  },
  {
    minTick: 2,
    id: 'HeatAnomaly',
    label: 'Heat Anomaly Detected',
    aiConfidencePct: 22,
    category: 'Sensor',
    severity: 'Info',
    source: 'THM-201',
    summary: 'THM-201 flags localized thermal anomaly in Thermal Lab 201'
  },
  {
    minTick: 3,
    id: 'TemperatureIncrease',
    label: 'Sustained Temperature Increase',
    aiConfidencePct: 36,
    category: 'Sensor',
    severity: 'Warning',
    source: 'THM-201',
    summary: 'Thermal Lab 201 sustained temperature gradient exceeds +15°C/s threshold'
  },
  {
    minTick: 4,
    id: 'SmokeParticles',
    label: 'Smoke Particles Detected',
    aiConfidencePct: 51,
    category: 'Sensor',
    severity: 'Warning',
    source: 'SMK-201',
    summary: 'SMK-201 optical obscuration rises above 0.70 obs/m ceiling limit'
  },
  {
    minTick: 5,
    id: 'GasSensors',
    label: 'CO & VOC Gas Spike',
    aiConfidencePct: 64,
    category: 'Sensor',
    severity: 'Warning',
    source: 'GAS-201',
    summary: 'GAS-201 detects elevated CO (>410 ppm) & pyrolysis off-gassing'
  },
  {
    minTick: 6,
    id: 'ThermalCamera',
    label: 'Thermal Camera IR Lock',
    aiConfidencePct: 74,
    category: 'Sensor',
    severity: 'Warning',
    source: 'THM-201 / IR',
    summary: 'IR radiometric frame isolates >370°C ignition seat in Room 201'
  },
  {
    minTick: 7,
    id: 'CrossValidation',
    label: 'Multi-Sensor Cross-Validation',
    aiConfidencePct: 83,
    category: 'Hazard',
    severity: 'Warning',
    source: 'SensorFusionEngine',
    summary: 'Cross-validation correlates SMK-201 + THM-201 + GAS-201 signatures'
  },
  {
    minTick: 8,
    id: 'FalseAlarmVerification',
    label: 'False-Alarm Verification Passed',
    aiConfidencePct: 90,
    category: 'Hazard',
    severity: 'Warning',
    source: 'FalseAlarmVerifier',
    summary: 'Steam, welding arc, and EMI false-alarm hypotheses rejected'
  },
  {
    minTick: 9,
    id: 'AiConfidenceIncreases',
    label: 'AI Fusion Confidence Escalated',
    aiConfidencePct: 94,
    category: 'Hazard',
    severity: 'Critical',
    source: 'HazardEngine',
    summary: 'Bayesian hazard confidence surpasses 92% critical confirmation gate'
  },
  {
    minTick: 10,
    id: 'FireConfirmed',
    label: 'Fire Confirmed (Room 201)',
    aiConfidencePct: 97,
    category: 'Hazard',
    severity: 'Critical',
    source: 'HazardEngine',
    summary: 'Confirmed active fire incident in Thermal Lab 201 & Server 202 exposure'
  },
  {
    minTick: 11,
    id: 'Alarm',
    label: 'Facility Alarm Triggered',
    aiConfidencePct: 98,
    category: 'Hazard',
    severity: 'Critical',
    source: 'BuildingAlarmController',
    summary: 'Audible & visual strobe fire alarm activated across AMC-01 zones'
  },
  {
    minTick: 12,
    id: 'EmergencyMode',
    label: 'Emergency Mode Active',
    aiConfidencePct: 99,
    category: 'Mission',
    severity: 'Critical',
    source: 'CommandSupervisor',
    summary: 'Facility transitioned to Emergency Operations Mode; HVAC isolation armed'
  },
  {
    minTick: 14,
    id: 'QnxTakeover',
    label: 'QNX SDP 8.0 Authoritative Takeover',
    aiConfidencePct: 99,
    category: 'Mission',
    severity: 'Critical',
    source: 'QNX-MissionCore',
    summary: 'QNX Neutrino real-time supervisor assumes deterministic incident orchestration'
  }
];

function classifySensorReaction(
  sensor: SensorState,
  tick: number,
  stageIndex: number
): SensorReactionInfo {
  if (sensor.health === 'Conflicting') {
    return {
      sensorId: sensor.id,
      label: sensor.label,
      reaction: 'Conflicting',
      summary: `${sensor.value} ${sensor.unit} (Conflicting reading)`
    };
  }
  if (sensor.health === 'Degraded') {
    return {
      sensorId: sensor.id,
      label: sensor.label,
      reaction: 'Degraded',
      summary: `${sensor.value} ${sensor.unit} (Thermal sensor stress)`
    };
  }

  const isLab201 = sensor.roomId === 201;
  const isUpperSmoke = sensor.label === 'SMK-301' || sensor.label === 'GAS-305';

  if (isLab201 && stageIndex >= 6) {
    return {
      sensorId: sensor.id,
      label: sensor.label,
      reaction: 'CrossValidated',
      summary: `${sensor.value} ${sensor.unit} • Fused Hazard`
    };
  }
  if (sensor.kind === 'ThermalCamera' && isLab201 && tick >= 2) {
    return {
      sensorId: sensor.id,
      label: sensor.label,
      reaction: tick >= 3 ? 'Triggered' : 'PreAlarm',
      summary: `${sensor.value} ${sensor.unit} • IR Hotspot`
    };
  }
  if (sensor.kind === 'Smoke' && isLab201 && tick >= 4) {
    return {
      sensorId: sensor.id,
      label: sensor.label,
      reaction: 'Triggered',
      summary: `${sensor.value} ${sensor.unit} • Smoke Alarm`
    };
  }
  if (sensor.kind === 'Gas' && isLab201 && tick >= 5) {
    return {
      sensorId: sensor.id,
      label: sensor.label,
      reaction: 'Triggered',
      summary: `${sensor.value} ${sensor.unit} • CO Threshold`
    };
  }
  if (isUpperSmoke && tick >= 10) {
    return {
      sensorId: sensor.id,
      label: sensor.label,
      reaction: tick >= 12 ? 'Triggered' : 'PreAlarm',
      summary: `${sensor.value} ${sensor.unit} • Vertical Plume`
    };
  }

  return {
    sensorId: sensor.id,
    label: sensor.label,
    reaction: 'Normal',
    summary: `${sensor.value} ${sensor.unit} • Baseline`
  };
}

export function computeMultiStageDetectionState(
  snapshot: DigitalTwinSnapshot
): MultiStageDetectionState {
  const tick = snapshot.tick;
  let stageIndex = 0;
  for (let i = 0; i < DETECTION_STAGES.length; i += 1) {
    const def = DETECTION_STAGES[i];
    if (def && tick >= def.minTick) {
      stageIndex = i;
    }
  }
  const activeStage = DETECTION_STAGES[stageIndex] ?? DETECTION_STAGES[0];
  if (!activeStage) {
    throw new Error('DETECTION_STAGES must not be empty');
  }

  const sensorReactions: Record<number, SensorReactionInfo> = {};
  for (const sensor of snapshot.sensors) {
    sensorReactions[sensor.id] = classifySensorReaction(sensor, tick, stageIndex);
  }

  const baseTime = snapshot.timestampMs - tick * 1000;
  const timelineEvents: MissionTimelineEvent[] = DETECTION_STAGES.filter(
    (s) => s.minTick <= tick
  ).map((s, idx) => ({
    sequence: 900 + idx,
    tick: s.minTick,
    timestampMs: baseTime + s.minTick * 1000,
    category: s.category,
    missionId: s.minTick >= 12 ? 1 : null,
    severity: s.severity,
    summary: `[${s.label}] ${s.summary}`,
    source: s.source,
    bsmVersion: snapshot.versions.bsmVersion,
    graphVersion: snapshot.versions.graphVersion
  }));

  return {
    tick,
    stage: activeStage.id,
    stageLabel: activeStage.label,
    stageIndex,
    totalStages: DETECTION_STAGES.length,
    aiConfidencePct: activeStage.aiConfidencePct,
    falseAlarmRejected: tick >= 8,
    alarmActive: tick >= 11,
    emergencyMode: tick >= 12,
    qnxTakeoverActive: tick >= 14,
    sensorReactions,
    timelineEvents
  };
}
