import { buildRadioEffectChain, playRadioMarkerTone } from './RadioEffectProcessor';
import { VOICE_PROFILES, type VoiceCategoryId } from './VoiceProfiles';

export interface RadioVoicePlaybackRequest {
  readonly id: string;
  readonly profileId: VoiceCategoryId;
  readonly transcript: string;
  readonly gainMultiplier: number;
}

export class RadioVoiceProcessor {
  private lastPlayedId: string | null = null;

  public processTransmission(
    ctx: AudioContext | null,
    destination: AudioNode | null,
    req: RadioVoicePlaybackRequest,
    audioEnabled: boolean
  ): boolean {
    if (!audioEnabled || !ctx || !destination) return false;
    if (this.lastPlayedId === req.id) return false;
    this.lastPlayedId = req.id;

    const profile = VOICE_PROFILES[req.profileId];
    const chain = buildRadioEffectChain(ctx, profile, destination);

    if (profile.pttBeepHz) {
      playRadioMarkerTone(ctx, profile.pttBeepHz, 0.045, 0.04 * req.gainMultiplier, chain.input);
    }

    if (profile.endBeepHz) {
      window.setTimeout(() => {
        playRadioMarkerTone(ctx, profile.endBeepHz!, 0.04, 0.03 * req.gainMultiplier, chain.input);
        window.setTimeout(() => chain.dispose(), 120);
      }, 280);
    } else {
      window.setTimeout(() => chain.dispose(), 180);
    }

    return true;
  }

  public resetHistory(): void {
    this.lastPlayedId = null;
  }
}
