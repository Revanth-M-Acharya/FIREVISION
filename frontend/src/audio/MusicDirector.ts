import type { GuidedLoopStage } from '../components/tablet/gameplay/guidedGameplayTypes';

export type MusicMoodState =
  | 'LOW_TENSION'
  | 'TACTICAL_PULSE'
  | 'DECISION_DUCKED'
  | 'RESOLUTION_CUE'
  | 'INSPIRATIONAL_AAR';

export function resolveMusicMood(
  stage: GuidedLoopStage,
  inAarView: boolean,
  radioSpeechActive: boolean
): {
  readonly mood: MusicMoodState;
  readonly targetGainFactor: number;
  readonly baseFreqHz: number;
} {
  if (inAarView) {
    return { mood: 'INSPIRATIONAL_AAR', targetGainFactor: 0.75, baseFreqHz: 196 };
  }
  if (stage === 'MISSION_COMPLETE') {
    return { mood: 'RESOLUTION_CUE', targetGainFactor: 0.85, baseFreqHz: 220 };
  }
  if (stage === 'CHECKPOINT_PAUSE') {
    return {
      mood: 'DECISION_DUCKED',
      targetGainFactor: radioSpeechActive ? 0.25 : 0.45,
      baseFreqHz: 146.8
    };
  }
  if (stage === 'RUNNING' || stage === 'COMMAND_ACCEPTED') {
    return {
      mood: 'TACTICAL_PULSE',
      targetGainFactor: radioSpeechActive ? 0.3 : 0.7,
      baseFreqHz: 130.8
    };
  }
  return { mood: 'LOW_TENSION', targetGainFactor: 0.55, baseFreqHz: 110 };
}

export class MusicDirector {
  private osc: OscillatorNode | null = null;
  private gain: GainNode | null = null;

  public syncMusic(
    ctx: AudioContext | null,
    destination: AudioNode | null,
    stage: GuidedLoopStage,
    inAarView: boolean,
    radioSpeechActive: boolean,
    musicVolume: number,
    enabled: boolean
  ): MusicMoodState {
    const plan = resolveMusicMood(stage, inAarView, radioSpeechActive);
    if (!enabled || !ctx || !destination || musicVolume <= 0.001) {
      this.stop();
      return plan.mood;
    }

    const targetGain = Math.min(0.045, plan.targetGainFactor * musicVolume * 0.05);
    try {
      if (!this.osc || !this.gain) {
        this.osc = ctx.createOscillator();
        this.gain = ctx.createGain();
        this.osc.type = 'triangle';
        this.osc.frequency.value = plan.baseFreqHz;
        this.gain.gain.value = targetGain;
        this.osc.connect(this.gain);
        this.gain.connect(destination);
        this.osc.start();
      } else {
        this.osc.frequency.setTargetAtTime(plan.baseFreqHz, ctx.currentTime, 0.35);
        this.gain.gain.setTargetAtTime(targetGain, ctx.currentTime, 0.25);
      }
    } catch {
      // Safe fallback
    }

    return plan.mood;
  }

  public stop(): void {
    try {
      this.osc?.stop();
      this.osc?.disconnect();
      this.gain?.disconnect();
    } catch {
      // Ignore
    }
    this.osc = null;
    this.gain = null;
  }
}
