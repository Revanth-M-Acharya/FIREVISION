export type RadioChannelId =
  | 'COMMAND'
  | 'ALPHA TEAM'
  | 'BRAVO TEAM'
  | 'CHARLIE TEAM'
  | 'HAZMAT'
  | 'EMS'
  | 'POLICE'
  | 'ROBOTICS'
  | 'SECURITY'
  | 'BUILDING AI'
  | 'QNX SYSTEM'
  | 'CONTROL ROOM';

export type RadioPriority = 'INFO' | 'WARNING' | 'CRITICAL' | 'EMERGENCY' | 'MISSION_COMPLETE';

export type TransmissionType =
  | 'Information'
  | 'Warning'
  | 'Critical'
  | 'Emergency'
  | 'Mission Update'
  | 'Sensor Alert'
  | 'Robot Update'
  | 'Medical Update'
  | 'Team Report'
  | 'Control Room'
  | 'QNX Status'
  | 'HazMat Report'
  | 'Civilian Report'
  | 'Mission Complete';

export type TransmissionStatus = 'Delivered' | 'Read' | 'Pending' | 'Acknowledged' | 'Expired';

export interface RadioTransmission {
  readonly id: string;
  readonly timestampMs: number;
  readonly missionTimeLabel: string;
  readonly missionTimeS: number;
  readonly storyTick: number;
  readonly scenarioId: string;
  readonly scenarioTitle: string;
  readonly chapterIndex: number;
  readonly chapterTitle: string;
  readonly speaker: string;
  readonly role: string;
  readonly channel: RadioChannelId;
  readonly priority: RadioPriority;
  readonly kind: TransmissionType;
  readonly transcript: string;
  readonly audioPlaceholder: string;
  readonly location: string;
  readonly targetTeam: string;
  readonly requiresAcknowledgement: boolean;
  readonly status: TransmissionStatus;
}

export interface RadioChannelDescriptor {
  readonly id: RadioChannelId;
  readonly name: string;
  readonly colorHex: string;
  readonly priority: number;
}

export interface RadioChannelState {
  readonly id: RadioChannelId;
  readonly name: string;
  readonly colorHex: string;
  readonly priority: number;
  readonly currentSpeaker: string;
  readonly activeStatus: 'TX ACTIVE' | 'STANDBY' | 'ALERT' | 'MUTED';
  readonly unreadCount: number;
  readonly totalCount: number;
}

export interface RadioNotificationItem {
  readonly id: string;
  readonly transmissionId: string;
  readonly label: 'NEW RADIO MESSAGE' | 'HIGH PRIORITY' | 'COMMAND UPDATE';
  readonly channel: RadioChannelId;
  readonly priority: RadioPriority;
  readonly summary: string;
  readonly missionTimeLabel: string;
}

export interface RadioHealthStatus {
  readonly signalStrengthDbm: number;
  readonly encryptedLink: string;
  readonly qnxMessaging: string;
  readonly missionBus: string;
  readonly networkLatencyMs: number;
  readonly packetIntegrityPct: number;
  readonly radioHealth: 'Nominal' | 'Degraded' | 'Disconnected';
  readonly connectionStatus: string;
}

export interface MissionRadioState {
  readonly delivered: readonly RadioTransmission[];
  readonly queue: readonly RadioTransmission[];
  readonly activeTransmission: RadioTransmission | null;
  readonly channels: readonly RadioChannelState[];
  readonly notifications: readonly RadioNotificationItem[];
  readonly unreadCount: number;
  readonly pendingAckCount: number;
  readonly highestPriority: RadioPriority;
  readonly radioHealth: RadioHealthStatus;
}
