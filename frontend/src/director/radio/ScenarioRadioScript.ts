import type { ScenarioDefinition } from '../ScenarioCatalog';
import type {
  RadioChannelDescriptor,
  RadioChannelId,
  RadioPriority,
  TransmissionType
} from './radioTypes';

export const RADIO_CHANNELS: readonly RadioChannelDescriptor[] = [
  { id: 'COMMAND', name: 'COMMAND', colorHex: '#ef4444', priority: 1 },
  { id: 'QNX SYSTEM', name: 'QNX SYSTEM', colorHex: '#3b82f6', priority: 2 },
  { id: 'ALPHA TEAM', name: 'ALPHA TEAM', colorHex: '#f59e0b', priority: 3 },
  { id: 'BRAVO TEAM', name: 'BRAVO TEAM', colorHex: '#f59e0b', priority: 4 },
  { id: 'CHARLIE TEAM', name: 'CHARLIE TEAM', colorHex: '#60a5fa', priority: 5 },
  { id: 'HAZMAT', name: 'HAZMAT', colorHex: '#eab308', priority: 6 },
  { id: 'EMS', name: 'EMS', colorHex: '#22c55e', priority: 7 },
  { id: 'ROBOTICS', name: 'ROBOTICS', colorHex: '#38bdf8', priority: 8 },
  { id: 'CONTROL ROOM', name: 'CONTROL ROOM', colorHex: '#93c5fd', priority: 9 },
  { id: 'BUILDING AI', name: 'BUILDING AI', colorHex: '#60a5fa', priority: 10 },
  { id: 'POLICE', name: 'POLICE', colorHex: '#3b82f6', priority: 11 },
  { id: 'SECURITY', name: 'SECURITY', colorHex: '#9ca3af', priority: 12 }
] as const;

export interface ScheduledRadioBeat {
  readonly idSuffix: string;
  readonly chapterNumber: number;
  readonly offsetFraction: number;
  readonly channel: RadioChannelId;
  readonly speaker: string;
  readonly role: string;
  readonly priority: RadioPriority;
  readonly kind: TransmissionType;
  readonly transcript: string;
  readonly targetTeam: string;
  readonly requiresAcknowledgement: boolean;
}

function buildScenarioSpecificPhrases(scenario: ScenarioDefinition): {
  anomaly: string;
  sensorFusion: string;
  containment: string;
  mitigation: string;
  specialTeam: RadioChannelId;
  specialSpeaker: string;
} {
  switch (scenario.id) {
    case 'chemical-leak':
      return {
        anomaly: `Pressure drop and toxic vapor spike detected in ${scenario.originZone}.`,
        sensorFusion: `Three gas analyzers verify hazardous chemical release in ${scenario.originZone}.`,
        containment: `Pipe isolation valves locked and negative-pressure scrubbing engaged in ${scenario.originZone}.`,
        mitigation: `Toxic plume neutralizers active; decontamination corridor established outside ${scenario.originZone}.`,
        specialTeam: 'HAZMAT',
        specialSpeaker: 'HazMat Lead'
      };
    case 'electrical-fire':
      return {
        anomaly: `Switchgear bus temperature and arc-fault current surging inside ${scenario.originZone}.`,
        sensorFusion: `Thermal IR and arc sensors confirm active electrical fire in ${scenario.originZone}.`,
        containment: `Main 480V feeder breakers tripped; ${scenario.originZone} electrically isolated.`,
        mitigation: `De-energized status verified; clean-agent dry suppression holding zero arc risk.`,
        specialTeam: 'CONTROL ROOM',
        specialSpeaker: 'Switchgear Ops'
      };
    case 'gas-leak':
      return {
        anomaly: `CH4 / toxic gas concentration climbing rapidly inside ${scenario.originZone}.`,
        sensorFusion: `Plume dispersion telemetry reaches 99% confidence for ${scenario.originZone}.`,
        containment: `Supply manifolds shut and exhaust purge fans engaged inside ${scenario.originZone}.`,
        mitigation: `Atmospheric filtration dropping ppm below IDLH threshold across ${scenario.originZone}.`,
        specialTeam: 'HAZMAT',
        specialSpeaker: 'HazMat Recon'
      };
    case 'medical-emergency':
      return {
        anomaly: `Biometric collapse alert and panic call triggered inside ${scenario.originZone}.`,
        sensorFusion: `Wearable ECG and bay camera confirm acute medical trauma in ${scenario.originZone}.`,
        containment: `Automated corridor doors unlocked; nearby machinery paused around ${scenario.originZone}.`,
        mitigation: `AED deployed and ALS airway stabilization active inside ${scenario.originZone}.`,
        specialTeam: 'EMS',
        specialSpeaker: 'ALS Medic 01'
      };
    case 'flood':
      return {
        anomaly: `Main coolant header rupture and rapid water surge detected in ${scenario.originZone}.`,
        sensorFusion: `Flow meters and floor water sensors confirm active flooding in ${scenario.originZone}.`,
        containment: `High-risk 480V panels disconnected and flood barriers deployed around ${scenario.originZone}.`,
        mitigation: `Sump drainage pumps diverting standing water cleanly away from electrical vaults.`,
        specialTeam: 'CONTROL ROOM',
        specialSpeaker: 'Plant Engineer'
      };
    case 'robot-collision':
      return {
        anomaly: `Off-path servo torque spike reported inside ${scenario.originZone}.`,
        sensorFusion: `Proximity lidar and cell safety PLC confirm high-energy collision in ${scenario.originZone}.`,
        containment: `Emergency Stop engaged across Line A; mechanical interlocks locked in ${scenario.originZone}.`,
        mitigation: `Energy isolation verified on all six-axis manipulators inside ${scenario.originZone}.`,
        specialTeam: 'ROBOTICS',
        specialSpeaker: 'Cell Safety Lead'
      };
    case 'explosion':
      return {
        anomaly: `Overpressure shock and chamber thermal excursion inside ${scenario.originZone}.`,
        sensorFusion: `Acoustic blast and thermal sensors confirm high-risk event in ${scenario.originZone}.`,
        containment: `Blast bulkheads sealed and hazardous process lines isolated across ${scenario.originZone}.`,
        mitigation: `Secondary explosion risk eliminated; crews cooling structural framing inside ${scenario.originZone}.`,
        specialTeam: 'HAZMAT',
        specialSpeaker: 'Blast Safety Officer'
      };
    default:
      return {
        anomaly: `Abnormal thermal gradient exceeding operating baseline in ${scenario.originZone}.`,
        sensorFusion: `Optical smoke, gas, and thermal cameras confirm ignition in ${scenario.originZone} at 99%.`,
        containment: `Fire Door FD-12 sealed, AHU dampers locked, and suppression risers pressurized.`,
        mitigation: `Twin hoselines and sprinklers achieving 90% knockdown across ${scenario.originZone}.`,
        specialTeam: 'BRAVO TEAM',
        specialSpeaker: 'Bravo Lead'
      };
  }
}

/**
 * Generates a deterministic multi-channel ScenarioRadioScript across Chapters 01–10
 * for any ScenarioDefinition without hardcoding UI logic.
 */
export function buildScenarioRadioScript(
  scenario: ScenarioDefinition
): readonly ScheduledRadioBeat[] {
  const phrases = buildScenarioSpecificPhrases(scenario);

  return [
    // Chapter 01 — Normal Factory Operations
    {
      idSuffix: 'ch1-qnx',
      chapterNumber: 1,
      offsetFraction: 0.15,
      channel: 'QNX SYSTEM',
      speaker: 'QNX Kernel',
      role: 'RTOS Health Monitor',
      priority: 'INFO',
      kind: 'QNX Status',
      transcript: `All 18 facility channels nominal across ${scenario.originZone}. Deterministic safety watch active.`,
      targetTeam: 'All Units',
      requiresAcknowledgement: false
    },
    {
      idSuffix: 'ch1-sec',
      chapterNumber: 1,
      offsetFraction: 0.65,
      channel: 'SECURITY',
      speaker: 'Gate Post 01',
      role: 'Facility Security',
      priority: 'INFO',
      kind: 'Information',
      transcript: `Shift roster verified inside ${scenario.originZone}. Normal plant access clear.`,
      targetTeam: 'COMMAND',
      requiresAcknowledgement: false
    },

    // Chapter 02 — Initial Anomaly
    {
      idSuffix: 'ch2-qnx',
      chapterNumber: 2,
      offsetFraction: 0.2,
      channel: 'QNX SYSTEM',
      speaker: 'QNX Sensor Fusion',
      role: 'Anomaly Classifier',
      priority: 'WARNING',
      kind: 'Sensor Alert',
      transcript: phrases.anomaly,
      targetTeam: 'CONTROL ROOM',
      requiresAcknowledgement: true
    },
    {
      idSuffix: 'ch2-ctrl',
      chapterNumber: 2,
      offsetFraction: 0.72,
      channel: 'CONTROL ROOM',
      speaker: 'Ops Watch Lead',
      role: 'Control Room Operator',
      priority: 'WARNING',
      kind: 'Control Room',
      transcript: `Monitoring ${scenario.originZone} feed. Elevating RT task priority and arming isolation interlocks.`,
      targetTeam: 'COMMAND',
      requiresAcknowledgement: false
    },

    // Chapter 03 — Multi-Sensor Verification
    {
      idSuffix: 'ch3-ai',
      chapterNumber: 3,
      offsetFraction: 0.18,
      channel: 'BUILDING AI',
      speaker: 'Astraforge AI',
      role: 'Predictive Engine',
      priority: 'WARNING',
      kind: 'Sensor Alert',
      transcript: phrases.sensorFusion,
      targetTeam: 'QNX SYSTEM',
      requiresAcknowledgement: false
    },
    {
      idSuffix: 'ch3-cmd',
      chapterNumber: 3,
      offsetFraction: 0.68,
      channel: 'COMMAND',
      speaker: 'Dispatch Center',
      role: 'Incident Dispatch',
      priority: 'CRITICAL',
      kind: 'Critical',
      transcript: `${scenario.title} verified in ${scenario.originZone}. All response channels switch to Emergency Net.`,
      targetTeam: 'All Teams',
      requiresAcknowledgement: true
    },

    // Chapter 04 — QNX Takeover & Containment
    {
      idSuffix: 'ch4-ctrl',
      chapterNumber: 4,
      offsetFraction: 0.2,
      channel: 'CONTROL ROOM',
      speaker: 'Building Automation',
      role: 'Containment PLC',
      priority: 'CRITICAL',
      kind: 'Control Room',
      transcript: phrases.containment,
      targetTeam: 'COMMAND',
      requiresAcknowledgement: true
    },
    {
      idSuffix: 'ch4-bravo',
      chapterNumber: 4,
      offsetFraction: 0.65,
      channel: 'BRAVO TEAM',
      speaker: 'Bravo Lead',
      role: 'Tactical Entry Lead',
      priority: 'EMERGENCY',
      kind: 'Emergency',
      transcript: `Staging equipment at South Apron. Confirming pressurized Stair-B clean for interior advance.`,
      targetTeam: 'COMMAND',
      requiresAcknowledgement: false
    },

    // Chapter 05 — Evacuation
    {
      idSuffix: 'ch5-sec',
      chapterNumber: 5,
      offsetFraction: 0.25,
      channel: 'BUILDING AI',
      speaker: 'Egress Director',
      role: 'Routing Engine',
      priority: 'WARNING',
      kind: 'Civilian Report',
      transcript: `Corridor B blocked. Dynamic green paths guiding workers cleanly toward Stair-A and Muster Zone A.`,
      targetTeam: 'SECURITY',
      requiresAcknowledgement: false
    },
    {
      idSuffix: 'ch5-alpha',
      chapterNumber: 5,
      offsetFraction: 0.72,
      channel: 'ALPHA TEAM',
      speaker: 'Alpha Lead',
      role: 'Interior Rescue',
      priority: 'INFO',
      kind: 'Team Report',
      transcript: `Arriving at Floor 2 Stair-A portal. Maintaining separation from evacuating civilians.`,
      targetTeam: 'COMMAND',
      requiresAcknowledgement: false
    },

    // Chapter 06 — Emergency Services Staged
    {
      idSuffix: 'ch6-pol',
      chapterNumber: 6,
      offsetFraction: 0.22,
      channel: 'POLICE',
      speaker: 'Unit PERIM-01',
      role: 'Traffic Cordon',
      priority: 'INFO',
      kind: 'Team Report',
      transcript: `South-West arterial road secured. Inbound emergency apparatus lane completely clear.`,
      targetTeam: 'COMMAND',
      requiresAcknowledgement: false
    },
    {
      idSuffix: 'ch6-ems',
      chapterNumber: 6,
      offsetFraction: 0.65,
      channel: 'EMS',
      speaker: 'Medic One',
      role: 'ALS Paramedic',
      priority: 'INFO',
      kind: 'Medical Update',
      transcript: `Ambulance 4 staged at South Triage Bay with live QNX hazard brief and trauma gear ready.`,
      targetTeam: 'COMMAND',
      requiresAcknowledgement: false
    },

    // Chapter 07 — Robotic Reconnaissance
    {
      idSuffix: 'ch7-rob',
      chapterNumber: 7,
      offsetFraction: 0.2,
      channel: 'ROBOTICS',
      speaker: 'RECON-BOT-01',
      role: 'Autonomous Scout',
      priority: 'WARNING',
      kind: 'Robot Update',
      transcript: `Thermal and environmental scan streaming from ${scenario.originZone}. Corridor hazard mapped.`,
      targetTeam: 'ALPHA TEAM',
      requiresAcknowledgement: false
    },
    {
      idSuffix: 'ch7-qnx',
      chapterNumber: 7,
      offsetFraction: 0.7,
      channel: 'QNX SYSTEM',
      speaker: 'QNX Failover',
      role: 'Fault Isolation',
      priority: 'WARNING',
      kind: 'QNX Status',
      transcript: `Corridor GAS-201 sensor fault isolated without interruption; live telemetry holding steady.`,
      targetTeam: 'COMMAND',
      requiresAcknowledgement: true
    },

    // Chapter 08 — Active Mitigation / Suppression
    {
      idSuffix: 'ch8-spec',
      chapterNumber: 8,
      offsetFraction: 0.22,
      channel: phrases.specialTeam,
      speaker: phrases.specialSpeaker,
      role: 'Operations Specialist',
      priority: 'CRITICAL',
      kind:
        scenario.id === 'chemical-leak' || scenario.id === 'gas-leak'
          ? 'HazMat Report'
          : 'Team Report',
      transcript: phrases.mitigation,
      targetTeam: 'COMMAND',
      requiresAcknowledgement: false
    },
    {
      idSuffix: 'ch8-charlie',
      chapterNumber: 8,
      offsetFraction: 0.72,
      channel: 'CHARLIE TEAM',
      speaker: 'Charlie Lead',
      role: 'RIT / Exposure Safeguard',
      priority: 'INFO',
      kind: 'Mission Update',
      transcript: `Adjacent Server Facility 202 temperature stable; airlock positive pressure holding.`,
      targetTeam: 'COMMAND',
      requiresAcknowledgement: false
    },

    // Chapter 09 — Victim Extraction & Medical Transfer
    {
      idSuffix: 'ch9-alpha',
      chapterNumber: 9,
      offsetFraction: 0.24,
      channel: 'ALPHA TEAM',
      speaker: 'E1-RESCUE',
      role: 'Extraction Lead',
      priority: 'CRITICAL',
      kind: 'Team Report',
      transcript: `Affected worker reached inside ${scenario.originZone}. Escorting patient via clean pressurized stairwell.`,
      targetTeam: 'EMS',
      requiresAcknowledgement: true
    },
    {
      idSuffix: 'ch9-ems',
      chapterNumber: 9,
      offsetFraction: 0.74,
      channel: 'EMS',
      speaker: 'Medic One',
      role: 'ALS Paramedic',
      priority: 'INFO',
      kind: 'Medical Update',
      transcript: `Patient stabilized on ALS stretcher and loaded for transport. Survivability nominal.`,
      targetTeam: 'COMMAND',
      requiresAcknowledgement: false
    },

    // Chapter 10 — Recovery & Audit Seal
    {
      idSuffix: 'ch10-rob',
      chapterNumber: 10,
      offsetFraction: 0.25,
      channel: 'ROBOTICS',
      speaker: 'RECON-BOT-01',
      role: 'Post-Incident Audit',
      priority: 'INFO',
      kind: 'Robot Update',
      transcript: `Post-incident sweep complete in ${scenario.originZone}. Zero residual hazards confirmed.`,
      targetTeam: 'COMMAND',
      requiresAcknowledgement: false
    },
    {
      idSuffix: 'ch10-cmd',
      chapterNumber: 10,
      offsetFraction: 0.75,
      channel: 'COMMAND',
      speaker: 'Incident Command',
      role: 'Operations Chief',
      priority: 'MISSION_COMPLETE',
      kind: 'Mission Complete',
      transcript: `${scenario.title} resolved safely. QNX audit log sealed and facility cleared for staged restart.`,
      targetTeam: 'All Units',
      requiresAcknowledgement: true
    }
  ];
}
