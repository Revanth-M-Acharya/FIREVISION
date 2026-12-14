export type AudioPriorityChannel =
  | 'EmergencyAlarm'
  | 'Commander'
  | 'Firefighter'
  | 'Medical'
  | 'Police'
  | 'QNX'
  | 'Ambient';

const PRIORITY_ORDER: readonly AudioPriorityChannel[] = [
  'EmergencyAlarm',
  'Commander',
  'Firefighter',
  'Medical',
  'Police',
  'QNX',
  'Ambient'
];

export interface DuckingGainPlan {
  readonly dominantChannel: AudioPriorityChannel;
  readonly voiceGain: number;
  readonly radioGain: number;
  readonly musicGain: number;
  readonly ambientGain: number;
}

export function priorityIndex(channel: AudioPriorityChannel): number {
  const idx = PRIORITY_ORDER.indexOf(channel);
  return idx === -1 ? PRIORITY_ORDER.length - 1 : idx;
}

export function evaluateVoicePriorityDucking(
  activeChannels: readonly AudioPriorityChannel[],
  alarmActive: boolean
): DuckingGainPlan {
  const effective: AudioPriorityChannel[] = alarmActive
    ? ['EmergencyAlarm', ...activeChannels]
    : [...activeChannels];

  if (effective.length === 0) {
    return {
      dominantChannel: 'Ambient',
      voiceGain: 1,
      radioGain: 1,
      musicGain: 1,
      ambientGain: 1
    };
  }

  const sorted = [...effective].sort((a, b) => priorityIndex(a) - priorityIndex(b));
  const dominantChannel = sorted[0]!;

  const speechActive = sorted.some((c) => c !== 'Ambient' && c !== 'EmergencyAlarm');

  return {
    dominantChannel,
    voiceGain: alarmActive ? 0.85 : 1,
    radioGain: dominantChannel === 'Commander' ? 0.45 : 1,
    musicGain: speechActive || alarmActive ? 0.3 : 1,
    ambientGain: speechActive ? 0.38 : alarmActive ? 0.5 : 1
  };
}
