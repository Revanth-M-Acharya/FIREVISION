import type { DigitalTwinSnapshot, MissionTimelineEvent } from '../types/snapshot';

export type CommChannelKind =
  | 'DispatcherRadio'
  | 'FirefighterRadio'
  | 'RobotTelemetry'
  | 'HospitalUpdates'
  | 'AmbulanceEta'
  | 'PoliceCoordination'
  | 'BuildingManagement'
  | 'AiRecommendations';

export interface CommNetworkMessage {
  readonly id: string;
  readonly tick: number;
  readonly channel: CommChannelKind;
  readonly sender: string;
  readonly recipient: string;
  readonly summary: string;
  readonly severity: MissionTimelineEvent['severity'];
}

export interface CommChannelStatus {
  readonly channel: CommChannelKind;
  readonly label: string;
  readonly status: 'Nominal' | 'Active' | 'Priority';
  readonly detail: string;
}

export interface CommunicationNetworkState {
  readonly tick: number;
  readonly channels: readonly CommChannelStatus[];
  readonly messages: readonly CommNetworkMessage[];
  readonly timelineEvents: readonly MissionTimelineEvent[];
}

const NETWORK_SCRIPT: readonly CommNetworkMessage[] = [
  {
    id: 'net-01',
    tick: 1,
    channel: 'BuildingManagement',
    sender: 'BMS-Gateway',
    recipient: 'ControlRoom',
    summary: 'BMS baseline pressure & electrical switchgear telemetry nominal',
    severity: 'Info'
  },
  {
    id: 'net-02',
    tick: 8,
    channel: 'AiRecommendations',
    sender: 'AI-DecisionEngine',
    recipient: 'IncidentCommander',
    summary: 'AI Advisory #1 queued: Evacuate Level 1 Assembly & Thermal Wing (94% conf)',
    severity: 'Warning'
  },
  {
    id: 'net-03',
    tick: 11,
    channel: 'DispatcherRadio',
    sender: 'EOC-Dispatch',
    recipient: 'AllUnits',
    summary: 'Box Alarm 901 transmitted; Engine 1, Ladder 2, Rescue 4 responding',
    severity: 'Critical'
  },
  {
    id: 'net-04',
    tick: 12,
    channel: 'PoliceCoordination',
    sender: 'POLICE-PERIM-01',
    recipient: 'EOC-Dispatch',
    summary: 'South-West arterial lane cleared for incoming fire apparatus',
    severity: 'Info'
  },
  {
    id: 'net-05',
    tick: 13,
    channel: 'AmbulanceEta',
    sender: 'EMS-DISPATCH',
    recipient: 'ControlRoom',
    summary: 'EMS Rescue Ambulance 4 staged at South Triage Bay (ETA 0m 00s)',
    severity: 'Info'
  },
  {
    id: 'net-06',
    tick: 15,
    channel: 'RobotTelemetry',
    sender: 'RECON-BOT-01',
    recipient: 'QNX-Core',
    summary: 'Robot thermal link active (42 Mbps); Lab 201 floor IR stream locked',
    severity: 'Info'
  },
  {
    id: 'net-07',
    tick: 17,
    channel: 'FirefighterRadio',
    sender: 'E1-RESCUE',
    recipient: 'Command',
    summary: 'E1-RESCUE on Level 1 Stair-B; advancing with thermal imaging camera',
    severity: 'Info'
  },
  {
    id: 'net-08',
    tick: 22,
    channel: 'HospitalUpdates',
    sender: 'MetroTrauma-ER',
    recipient: 'EMS-MEDIC-01',
    summary: 'Metro Trauma Burn & Hyperbaric Bay 2 reserved for CO inhalation',
    severity: 'Info'
  },
  {
    id: 'net-09',
    tick: 26,
    channel: 'RobotTelemetry',
    sender: 'RECON-BOT-01',
    recipient: 'AI-DecisionEngine',
    summary: 'GAS-201 fault bypassed; autonomous IR scout holding threshold',
    severity: 'Warning'
  },
  {
    id: 'net-10',
    tick: 33,
    channel: 'HospitalUpdates',
    sender: 'EMS-MEDIC-01',
    recipient: 'MetroTrauma-ER',
    summary: 'Occupant-01 extracted; ALS airway care initiated, transport prep',
    severity: 'Critical'
  }
];

export function computeCommunicationNetworkState(
  snapshot: DigitalTwinSnapshot
): CommunicationNetworkState {
  const tick = snapshot.tick;
  const messages = NETWORK_SCRIPT.filter((m) => m.tick <= tick);

  const channels: CommChannelStatus[] = [
    {
      channel: 'DispatcherRadio',
      label: 'Dispatch Radio',
      status: tick >= 11 ? 'Priority' : 'Nominal',
      detail: tick >= 11 ? 'Box Alarm Active' : 'Standby'
    },
    {
      channel: 'FirefighterRadio',
      label: 'Firefighter Net',
      status: tick >= 12 ? 'Active' : 'Nominal',
      detail: '4 SCBA Comms Linked'
    },
    {
      channel: 'RobotTelemetry',
      label: 'Robot Telemetry',
      status: tick >= 14 ? 'Active' : 'Nominal',
      detail: tick >= 14 ? 'RECON-BOT-01 42 Mbps' : 'Docked'
    },
    {
      channel: 'HospitalUpdates',
      label: 'Hospital Link',
      status: tick >= 22 ? 'Active' : 'Nominal',
      detail: tick >= 22 ? 'MetroTrauma Bay 2 Reserved' : 'Standby'
    },
    {
      channel: 'AmbulanceEta',
      label: 'Ambulance ETA',
      status: tick >= 13 ? 'Active' : 'Nominal',
      detail: tick >= 13 ? 'Staged @ Triage Bay' : 'ETA 2m'
    },
    {
      channel: 'PoliceCoordination',
      label: 'Police Cordon',
      status: tick >= 11 ? 'Active' : 'Nominal',
      detail: tick >= 11 ? 'SW Gate Cleared' : 'Routine'
    },
    {
      channel: 'BuildingManagement',
      label: 'BMS / HVAC',
      status: tick >= 12 ? 'Priority' : 'Nominal',
      detail: tick >= 14 ? '48.5k CFM + Pressurized' : 'Monitoring'
    },
    {
      channel: 'AiRecommendations',
      label: 'AI Advisory Link',
      status: tick >= 8 ? 'Priority' : 'Nominal',
      detail: `${snapshot.recommendations.length} Advisories`
    }
  ];

  const baseTime = snapshot.timestampMs - tick * 1000;
  const timelineEvents: MissionTimelineEvent[] = messages.map((m, idx) => ({
    sequence: 1200 + idx,
    tick: m.tick,
    timestampMs: baseTime + m.tick * 1000,
    category: m.channel === 'BuildingManagement' ? 'Hazard' : 'Responder',
    missionId: null,
    severity: m.severity,
    summary: `[${m.channel}] ${m.sender} → ${m.recipient}: ${m.summary}`,
    source: m.sender,
    bsmVersion: snapshot.versions.bsmVersion,
    graphVersion: snapshot.versions.graphVersion
  }));

  return {
    tick,
    channels,
    messages,
    timelineEvents
  };
}
