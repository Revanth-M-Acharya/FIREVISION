export type VoiceCategoryId =
  | 'Narrator'
  | 'QNX'
  | 'Firefighter'
  | 'Medical'
  | 'Police'
  | 'Security'
  | 'PublicAddress'
  | 'Commander';

export interface VoiceProfileSpec {
  readonly id: VoiceCategoryId;
  readonly label: string;
  readonly speechRate: number;
  readonly speechPitch: number;
  readonly radioFiltered: boolean;
  readonly highpassHz: number;
  readonly lowpassHz: number;
  readonly bandpassHz: number;
  readonly distortionDrive: number;
  readonly staticLevel: number;
  readonly pttBeepHz: number | null;
  readonly endBeepHz: number | null;
  readonly echoDelayS: number;
  readonly echoFeedback: number;
  readonly priorityRank: number; // Higher = higher priority
}

export const VOICE_PROFILES: Readonly<Record<VoiceCategoryId, VoiceProfileSpec>> = {
  Commander: {
    id: 'Commander',
    label: 'Incident Commander Headset',
    speechRate: 1.0,
    speechPitch: 0.96,
    radioFiltered: false,
    highpassHz: 90,
    lowpassHz: 12000,
    bandpassHz: 2200,
    distortionDrive: 0,
    staticLevel: 0,
    pttBeepHz: null,
    endBeepHz: null,
    echoDelayS: 0,
    echoFeedback: 0,
    priorityRank: 90
  },
  Firefighter: {
    id: 'Firefighter',
    label: 'Firefighter Helmet Radio',
    speechRate: 1.04,
    speechPitch: 0.94,
    radioFiltered: true,
    highpassHz: 420,
    lowpassHz: 2900,
    bandpassHz: 1450,
    distortionDrive: 18,
    staticLevel: 0.035,
    pttBeepHz: 1120,
    endBeepHz: 860,
    echoDelayS: 0,
    echoFeedback: 0,
    priorityRank: 80
  },
  Medical: {
    id: 'Medical',
    label: 'Medical / EMS Dispatch',
    speechRate: 1.02,
    speechPitch: 1.02,
    radioFiltered: true,
    highpassHz: 320,
    lowpassHz: 3800,
    bandpassHz: 1800,
    distortionDrive: 6,
    staticLevel: 0.015,
    pttBeepHz: 1280,
    endBeepHz: 980,
    echoDelayS: 0,
    echoFeedback: 0,
    priorityRank: 70
  },
  Police: {
    id: 'Police',
    label: 'Police Dispatch Radio',
    speechRate: 1.06,
    speechPitch: 0.92,
    radioFiltered: true,
    highpassHz: 380,
    lowpassHz: 3100,
    bandpassHz: 1650,
    distortionDrive: 12,
    staticLevel: 0.025,
    pttBeepHz: 1360,
    endBeepHz: 1040,
    echoDelayS: 0,
    echoFeedback: 0,
    priorityRank: 60
  },
  Security: {
    id: 'Security',
    label: 'Facility Security Radio',
    speechRate: 1.0,
    speechPitch: 0.98,
    radioFiltered: true,
    highpassHz: 280,
    lowpassHz: 4200,
    bandpassHz: 1900,
    distortionDrive: 4,
    staticLevel: 0.01,
    pttBeepHz: 940,
    endBeepHz: 740,
    echoDelayS: 0,
    echoFeedback: 0,
    priorityRank: 55
  },
  QNX: {
    id: 'QNX',
    label: 'QNX Deterministic Core',
    speechRate: 1.01,
    speechPitch: 1.04,
    radioFiltered: false,
    highpassHz: 140,
    lowpassHz: 9500,
    bandpassHz: 2400,
    distortionDrive: 0,
    staticLevel: 0,
    pttBeepHz: 1480,
    endBeepHz: null,
    echoDelayS: 0,
    echoFeedback: 0,
    priorityRank: 50
  },
  PublicAddress: {
    id: 'PublicAddress',
    label: 'Building Ceiling PA',
    speechRate: 0.94,
    speechPitch: 0.96,
    radioFiltered: true,
    highpassHz: 260,
    lowpassHz: 3400,
    bandpassHz: 1350,
    distortionDrive: 8,
    staticLevel: 0.008,
    pttBeepHz: 780,
    endBeepHz: null,
    echoDelayS: 0.14,
    echoFeedback: 0.28,
    priorityRank: 75
  },
  Narrator: {
    id: 'Narrator',
    label: 'Documentary Narrator',
    speechRate: 0.96,
    speechPitch: 0.95,
    radioFiltered: false,
    highpassHz: 60,
    lowpassHz: 16000,
    bandpassHz: 2000,
    distortionDrive: 0,
    staticLevel: 0,
    pttBeepHz: null,
    endBeepHz: null,
    echoDelayS: 0,
    echoFeedback: 0,
    priorityRank: 65
  }
};

export function mapRadioChannelToVoiceProfile(channel: string): VoiceCategoryId {
  switch (channel) {
    case 'ALPHA TEAM':
    case 'BRAVO TEAM':
    case 'CHARLIE TEAM':
    case 'HAZMAT':
      return 'Firefighter';
    case 'EMS':
      return 'Medical';
    case 'POLICE':
      return 'Police';
    case 'SECURITY':
      return 'Security';
    case 'QNX SYSTEM':
    case 'BUILDING AI':
      return 'QNX';
    case 'COMMAND':
      return 'Commander';
    default:
      return 'Firefighter';
  }
}
