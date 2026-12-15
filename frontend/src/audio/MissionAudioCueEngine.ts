import type { LiveBuildingAnalysis } from '../components/tablet/advisor/advisorTypes';
import type { RadioChannelId } from '../director/radio/radioTypes';
import type { CameraPreset, DigitalTwinSnapshot } from '../types/snapshot';

export type IncidentAudioSeverity =
  | 'NORMAL_MONITORING'
  | 'FIRE_CONFIRMED'
  | 'CRITICAL_EMERGENCY'
  | 'RECOVERY_PHASE';

export type SpokenCuePriority = 'ai-narration' | 'emergency-alert' | 'radio-chatter';

export interface SpokenAudioCue {
  readonly key: string;
  readonly priority: SpokenCuePriority;
  readonly text: string;
  readonly speaker: string;
  readonly channel?: RadioChannelId;
}

export interface AudioCaptionState {
  readonly speaker: string;
  readonly text: string;
  readonly priority: SpokenCuePriority;
}

export interface CommanderEventEvalInput {
  readonly scenarioId: string;
  readonly scenarioTitle: string;
  readonly chapterIndex: number;
  readonly snapshot: DigitalTwinSnapshot;
  readonly analysis: LiveBuildingAnalysis;
  readonly playing: boolean;
  readonly missionComplete: boolean;
}

export const OPENING_SEQUENCE_CUES: readonly SpokenAudioCue[] = [
  { key: 'open-attn', priority: 'emergency-alert', speaker: 'COMMAND AI', text: 'Attention.' },
  {
    key: 'open-reported',
    priority: 'ai-narration',
    speaker: 'COMMAND AI',
    text: 'Emergency reported.'
  },
  {
    key: 'open-twin',
    priority: 'ai-narration',
    speaker: 'COMMAND AI',
    text: 'Loading Digital Twin.'
  },
  {
    key: 'open-sync',
    priority: 'ai-narration',
    speaker: 'COMMAND AI',
    text: 'Synchronizing building model.'
  },
  {
    key: 'open-briefing',
    priority: 'ai-narration',
    speaker: 'COMMAND AI',
    text: 'Mission briefing ready.'
  }
] as const;

export const RADIO_CHATTER_LIBRARY: readonly Omit<SpokenAudioCue, 'priority'>[] = [
  {
    key: 'rc-alpha-cmd',
    channel: 'ALPHA TEAM',
    speaker: 'ALPHA ONE',
    text: 'Alpha One to Command.'
  },
  {
    key: 'rc-bravo-sector',
    channel: 'BRAVO TEAM',
    speaker: 'BRAVO LEAD',
    text: 'Entering Sector Bravo.'
  },
  { key: 'rc-copy', channel: 'COMMAND', speaker: 'COMMAND', text: 'Copy.' },
  {
    key: 'rc-hydrant',
    channel: 'ALPHA TEAM',
    speaker: 'ENGINE TWO',
    text: 'Hydrant connected.'
  },
  {
    key: 'rc-victim-sec',
    channel: 'EMS',
    speaker: 'RESCUE ONE',
    text: 'Victim secured.'
  },
  {
    key: 'rc-east',
    channel: 'BRAVO TEAM',
    speaker: 'BRAVO TWO',
    text: 'Proceeding east.'
  },
  {
    key: 'rc-smoke-vis',
    channel: 'ALPHA TEAM',
    speaker: 'ALPHA TWO',
    text: 'Smoke visibility low.'
  },
  {
    key: 'rc-med-req',
    channel: 'EMS',
    speaker: 'MEDIC ONE',
    text: 'Request medical.'
  },
  {
    key: 'rc-area-clear',
    channel: 'HAZMAT',
    speaker: 'HAZMAT ONE',
    text: 'Area clear.'
  },
  {
    key: 'rc-perimeter',
    channel: 'POLICE',
    speaker: 'UNIT SEVEN',
    text: 'Perimeter secured.'
  }
] as const;

export function classifyIncidentAudioSeverity(
  chapterIndex: number,
  analysis: LiveBuildingAnalysis,
  snapshot: DigitalTwinSnapshot,
  missionComplete: boolean
): IncidentAudioSeverity {
  if (missionComplete || chapterIndex >= 8) {
    return 'RECOVERY_PHASE';
  }
  if (
    chapterIndex >= 4 ||
    analysis.fireGrowthKw >= 350 ||
    analysis.victimRiskPct >= 65 ||
    snapshot.fires.length >= 2
  ) {
    return 'CRITICAL_EMERGENCY';
  }
  if (chapterIndex >= 1 || snapshot.fires.length > 0 || analysis.smokeSpreadPct >= 20) {
    return 'FIRE_CONFIRMED';
  }
  return 'NORMAL_MONITORING';
}

export function resolveRadioChatterIntervalMs(severity: IncidentAudioSeverity): number {
  switch (severity) {
    case 'CRITICAL_EMERGENCY':
      return 5500;
    case 'FIRE_CONFIRMED':
      return 8500;
    case 'RECOVERY_PHASE':
      return 12000;
    case 'NORMAL_MONITORING':
    default:
      return 15000;
  }
}

export function resolveCameraDirectorAnnouncement(preset: CameraPreset): SpokenAudioCue | null {
  switch (preset) {
    case 'IncidentFocus':
      return {
        key: 'cam-fire-origin',
        priority: 'ai-narration',
        speaker: 'AUTO DIRECTOR',
        text: 'Displaying fire origin.'
      };
    case 'FloorIsolation':
      return {
        key: 'cam-smoke-vent',
        priority: 'ai-narration',
        speaker: 'AUTO DIRECTOR',
        text: 'Smoke spreading through ventilation.'
      };
    case 'MissionFocus':
      return {
        key: 'cam-evac-route',
        priority: 'ai-narration',
        speaker: 'AUTO DIRECTOR',
        text: 'Primary evacuation route.'
      };
    case 'VehicleFollow':
    case 'AutoFollow':
      return {
        key: 'cam-team-deploy',
        priority: 'ai-narration',
        speaker: 'AUTO DIRECTOR',
        text: 'Emergency response team deployment.'
      };
    case 'RoomFocus':
      return {
        key: 'cam-hazard-zone',
        priority: 'ai-narration',
        speaker: 'AUTO DIRECTOR',
        text: 'Thermal hazard visualization.'
      };
    default:
      return null;
  }
}

export function evaluateCommanderAudioEvents(
  input: CommanderEventEvalInput
): readonly SpokenAudioCue[] {
  const cues: SpokenAudioCue[] = [];
  const { chapterIndex, snapshot, analysis, playing, missionComplete } = input;
  if (!playing && !missionComplete) {
    return cues;
  }

  if (chapterIndex >= 1 || snapshot.fires.length > 0) {
    cues.push({
      key: `evt-detected-${input.scenarioId}`,
      priority: 'emergency-alert',
      speaker: 'COMMAND AI',
      text: 'Incident detected.'
    });
  }

  if (analysis.smokeSpreadPct >= 22 || snapshot.smoke.length > 0) {
    cues.push({
      key: `evt-smoke-${input.scenarioId}`,
      priority: 'ai-narration',
      speaker: 'COMMAND AI',
      text: 'Smoke confirmed on active floor.'
    });
  }

  if (analysis.fireGrowthKw >= 280) {
    cues.push({
      key: `evt-spread-${input.scenarioId}`,
      priority: 'emergency-alert',
      speaker: 'COMMAND AI',
      text: 'Fire spreading to adjacent zone.'
    });
  }

  if (analysis.structuralStabilityPct < 88 || chapterIndex >= 4) {
    cues.push({
      key: `evt-struct-${input.scenarioId}`,
      priority: 'emergency-alert',
      speaker: 'COMMAND AI',
      text: 'Structural risk increasing.'
    });
  }

  if (snapshot.occupants.length > 0 && chapterIndex >= 3) {
    cues.push({
      key: `evt-victim-${input.scenarioId}`,
      priority: 'ai-narration',
      speaker: 'COMMAND AI',
      text: 'Civilian located.'
    });
  }

  if (snapshot.firefighters.length > 0 && chapterIndex >= 3) {
    cues.push({
      key: `evt-alpha-${input.scenarioId}`,
      priority: 'ai-narration',
      speaker: 'COMMAND AI',
      text: 'Alpha Team entering hot zone.'
    });
  }

  if (snapshot.routes.some((r) => r.kind === 'Blocked')) {
    cues.push({
      key: `evt-exit-${input.scenarioId}`,
      priority: 'emergency-alert',
      speaker: 'COMMAND AI',
      text: 'Primary exit unavailable.'
    });
  }

  if (snapshot.routes.length > 1) {
    cues.push({
      key: `evt-route-${input.scenarioId}`,
      priority: 'ai-narration',
      speaker: 'COMMAND AI',
      text: 'Alternate evacuation route generated.'
    });
  }

  if (analysis.victimRiskPct >= 45) {
    cues.push({
      key: `evt-med-${input.scenarioId}`,
      priority: 'ai-narration',
      speaker: 'COMMAND AI',
      text: 'Medical assistance requested.'
    });
  }

  if (chapterIndex >= 7 && !missionComplete) {
    cues.push({
      key: `evt-decreasing-${input.scenarioId}`,
      priority: 'ai-narration',
      speaker: 'COMMAND AI',
      text: 'Fire intensity decreasing.'
    });
  }

  if (missionComplete) {
    cues.push({
      key: `evt-contained-${input.scenarioId}`,
      priority: 'ai-narration',
      speaker: 'COMMAND AI',
      text: 'Incident contained. Returning to monitoring mode.'
    });
  }

  return cues;
}

const PRIORITY_WEIGHT: Record<SpokenCuePriority, number> = {
  'ai-narration': 1,
  'emergency-alert': 2,
  'radio-chatter': 3
};

export class MissionVoiceCoordinator {
  private readonly announcedKeys = new Set<string>();
  private readonly queue: SpokenAudioCue[] = [];
  private activeCue: SpokenAudioCue | null = null;
  private activeCaption: AudioCaptionState | null = null;
  private captionListeners = new Set<(caption: AudioCaptionState | null) => void>();
  private aiSpeakingListeners = new Set<(speaking: boolean) => void>();
  private fallbackTimerId: number | null = null;

  public subscribeCaption(cb: (caption: AudioCaptionState | null) => void): () => void {
    this.captionListeners.add(cb);
    cb(this.activeCaption);
    return () => {
      this.captionListeners.delete(cb);
    };
  }

  public subscribeAiSpeaking(cb: (speaking: boolean) => void): () => void {
    this.aiSpeakingListeners.add(cb);
    cb(this.isAiNarrationActive());
    return () => {
      this.aiSpeakingListeners.delete(cb);
    };
  }

  public isAiNarrationActive(): boolean {
    return (
      this.activeCue !== null &&
      (this.activeCue.priority === 'ai-narration' || this.activeCue.priority === 'emergency-alert')
    );
  }

  public enqueue(cue: SpokenAudioCue, audioEnabled: boolean, allowRepeat = false): boolean {
    if (!allowRepeat && this.announcedKeys.has(cue.key)) {
      return false;
    }
    this.announcedKeys.add(cue.key);

    if (this.queue.some((item) => item.key === cue.key)) {
      return false;
    }

    // Critical AI / Emergency Alert interrupts lower-priority background radio chatter immediately
    if (
      this.activeCue &&
      this.activeCue.priority === 'radio-chatter' &&
      PRIORITY_WEIGHT[cue.priority] < PRIORITY_WEIGHT[this.activeCue.priority]
    ) {
      this.cancelCurrentSpeech();
    }

    this.queue.push(cue);
    this.queue.sort((a, b) => PRIORITY_WEIGHT[a.priority] - PRIORITY_WEIGHT[b.priority]);

    if (!this.activeCue) {
      this.playNext(audioEnabled);
    }
    return true;
  }

  public syncAudioEnabled(audioEnabled: boolean): void {
    if (!audioEnabled) {
      this.cancelCurrentSpeech();
      this.queue.length = 0;
      return;
    }
    if (!this.activeCue && this.queue.length > 0) {
      this.playNext(true);
    }
  }

  public reset(preserveOpening = false): void {
    this.cancelCurrentSpeech();
    this.queue.length = 0;
    if (preserveOpening) {
      for (const k of Array.from(this.announcedKeys)) {
        if (!k.startsWith('open-')) {
          this.announcedKeys.delete(k);
        }
      }
    } else {
      this.announcedKeys.clear();
    }
  }

  public dispose(): void {
    this.cancelCurrentSpeech();
    this.queue.length = 0;
    this.announcedKeys.clear();
    this.captionListeners.clear();
    this.aiSpeakingListeners.clear();
  }

  private emitCaption(caption: AudioCaptionState | null): void {
    this.activeCaption = caption;
    for (const cb of this.captionListeners) {
      cb(caption);
    }
  }

  private emitAiSpeaking(): void {
    const active = this.isAiNarrationActive();
    for (const cb of this.aiSpeakingListeners) {
      cb(active);
    }
  }

  private cancelCurrentSpeech(): void {
    if (this.fallbackTimerId !== null && typeof window !== 'undefined') {
      window.clearTimeout(this.fallbackTimerId);
      this.fallbackTimerId = null;
    }
    this.activeCue = null;
    this.emitCaption(null);
    this.emitAiSpeaking();
    if (typeof window !== 'undefined' && 'speechSynthesis' in window) {
      try {
        window.speechSynthesis.cancel();
      } catch {
        // Ignore headless speechSynthesis errors
      }
    }
  }

  private playNext(audioEnabled: boolean): void {
    if (this.queue.length === 0) {
      this.activeCue = null;
      this.emitCaption(null);
      this.emitAiSpeaking();
      return;
    }

    const next = this.queue.shift()!;
    this.activeCue = next;
    this.emitCaption({
      speaker: next.speaker,
      text: next.text,
      priority: next.priority
    });
    this.emitAiSpeaking();

    const finishCue = () => {
      if (this.fallbackTimerId !== null && typeof window !== 'undefined') {
        window.clearTimeout(this.fallbackTimerId);
        this.fallbackTimerId = null;
      }
      if (this.activeCue?.key !== next.key) return;
      this.activeCue = null;
      this.playNext(audioEnabled);
    };

    const estimatedDurationMs = Math.min(3400, Math.max(1200, next.text.length * 68));

    if (
      audioEnabled &&
      typeof window !== 'undefined' &&
      'speechSynthesis' in window &&
      typeof SpeechSynthesisUtterance !== 'undefined'
    ) {
      try {
        const utt = new SpeechSynthesisUtterance(next.text);
        utt.lang = 'en-US';
        utt.rate = next.priority === 'radio-chatter' ? 1.06 : 0.96;
        utt.pitch = next.priority === 'radio-chatter' ? 1.02 : 0.94;
        utt.volume = next.priority === 'radio-chatter' ? 0.52 : 0.92;
        utt.onend = finishCue;
        utt.onerror = finishCue;
        window.speechSynthesis.speak(utt);
        // Guard against hung speechSynthesis in browsers without emitting onend
        this.fallbackTimerId = window.setTimeout(finishCue, estimatedDurationMs + 900);
        return;
      } catch {
        // Fallback to caption timer
      }
    }

    if (typeof window !== 'undefined') {
      this.fallbackTimerId = window.setTimeout(finishCue, estimatedDurationMs);
    } else {
      finishCue();
    }
  }
}

export const MissionVoice = new MissionVoiceCoordinator();
