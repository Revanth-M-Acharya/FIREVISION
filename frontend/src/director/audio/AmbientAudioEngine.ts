export interface AmbientMixProfile {
  readonly serverHum: number;
  readonly fireCrackling: number;
  readonly alarm: number;
  readonly siren: number;
  readonly waterSteam: number;
  readonly ventilation: number;
  readonly masterGain: number;
}

/**
 * Computes deterministic procedural ambience levels kept strictly below narration
 * (further attenuated by 55% ducking whenever AI voice narration is actively speaking).
 */
export function computeAmbientMix(
  chapterIndex1Based: number,
  voiceSpeaking: boolean,
  muted: boolean
): AmbientMixProfile {
  if (muted) {
    return {
      serverHum: 0,
      fireCrackling: 0,
      alarm: 0,
      siren: 0,
      waterSteam: 0,
      ventilation: 0,
      masterGain: 0
    };
  }

  const duck = voiceSpeaking ? 0.45 : 1.0;
  const masterGain = Number((0.12 * duck).toFixed(3));

  if (chapterIndex1Based <= 1) {
    return {
      serverHum: 0.7,
      fireCrackling: 0,
      alarm: 0,
      siren: 0,
      waterSteam: 0,
      ventilation: 0.35,
      masterGain
    };
  }
  if (chapterIndex1Based <= 3) {
    return {
      serverHum: 0.4,
      fireCrackling: 0.35,
      alarm: 0.18,
      siren: 0,
      waterSteam: 0,
      ventilation: 0.45,
      masterGain
    };
  }
  if (chapterIndex1Based <= 5) {
    return {
      serverHum: 0.2,
      fireCrackling: 0.55,
      alarm: 0.38,
      siren: 0,
      waterSteam: 0,
      ventilation: 0.6,
      masterGain
    };
  }
  if (chapterIndex1Based === 6) {
    return {
      serverHum: 0.1,
      fireCrackling: 0.45,
      alarm: 0.2,
      siren: 0.5,
      waterSteam: 0,
      ventilation: 0.25,
      masterGain
    };
  }
  if (chapterIndex1Based <= 8) {
    return {
      serverHum: 0.15,
      fireCrackling: chapterIndex1Based === 8 ? 0.35 : 0.55,
      alarm: 0.15,
      siren: 0,
      waterSteam: chapterIndex1Based === 8 ? 0.75 : 0.1,
      ventilation: 0.5,
      masterGain
    };
  }
  if (chapterIndex1Based === 9) {
    return {
      serverHum: 0.25,
      fireCrackling: 0.1,
      alarm: 0,
      siren: 0.18,
      waterSteam: 0.35,
      ventilation: 0.45,
      masterGain
    };
  }
  return {
    serverHum: 0.45,
    fireCrackling: 0,
    alarm: 0,
    siren: 0,
    waterSteam: 0,
    ventilation: 0.7,
    masterGain
  };
}

/**
 * Lightweight Web Audio synthesizer producing subtle environmental cues
 * (facility hum, filtered air/steam noise, and faint distance-scaled tones) without audio assets.
 */
class ProceduralAmbientAudioEngine {
  private ctx: AudioContext | null = null;
  private masterNode: GainNode | null = null;
  private humGain: GainNode | null = null;
  private noiseGain: GainNode | null = null;

  private ensureContext(): boolean {
    if (typeof window === 'undefined') return false;
    const AudioCtx =
      window.AudioContext ||
      (window as Window & { webkitAudioContext?: typeof AudioContext }).webkitAudioContext;
    if (!AudioCtx) return false;
    if (this.ctx) return true;

    try {
      const ctx = new AudioCtx();
      const master = ctx.createGain();
      master.gain.value = 0;
      master.connect(ctx.destination);

      // Subtle facility server/electrical low hum (62 Hz sine)
      const humOsc = ctx.createOscillator();
      humOsc.type = 'sine';
      humOsc.frequency.value = 62;
      const humGain = ctx.createGain();
      humGain.gain.value = 0.08;
      humOsc.connect(humGain);
      humGain.connect(master);
      humOsc.start();

      // Filtered Brownian-like noise buffer for airflow / steam / distant crackle
      const bufferSize = ctx.sampleRate * 2;
      const noiseBuf = ctx.createBuffer(1, bufferSize, ctx.sampleRate);
      const data = noiseBuf.getChannelData(0);
      let lastOut = 0;
      for (let i = 0; i < bufferSize; i++) {
        const white = Math.random() * 2 - 1;
        lastOut = (lastOut + 0.02 * white) / 1.02;
        data[i] = lastOut * 1.4;
      }
      const noiseSrc = ctx.createBufferSource();
      noiseSrc.buffer = noiseBuf;
      noiseSrc.loop = true;

      const filter = ctx.createBiquadFilter();
      filter.type = 'bandpass';
      filter.frequency.value = 420;
      filter.Q.value = 0.8;

      const noiseGain = ctx.createGain();
      noiseGain.gain.value = 0.12;
      noiseSrc.connect(filter);
      filter.connect(noiseGain);
      noiseGain.connect(master);
      noiseSrc.start();

      this.ctx = ctx;
      this.masterNode = master;
      this.humGain = humGain;
      this.noiseGain = noiseGain;
      return true;
    } catch {
      return false;
    }
  }

  update(
    chapterIndex1Based: number,
    active: boolean,
    voiceSpeaking: boolean,
    muted: boolean
  ): void {
    const mix = computeAmbientMix(chapterIndex1Based, voiceSpeaking, !active || muted);
    if (!active || muted || mix.masterGain <= 0) {
      if (this.ctx && this.masterNode) {
        this.masterNode.gain.setTargetAtTime(0, this.ctx.currentTime, 0.15);
      }
      return;
    }
    if (
      !this.ensureContext() ||
      !this.ctx ||
      !this.masterNode ||
      !this.humGain ||
      !this.noiseGain
    ) {
      return;
    }
    if (this.ctx.state === 'suspended') {
      void this.ctx.resume().catch(() => undefined);
    }
    const now = this.ctx.currentTime;
    this.masterNode.gain.setTargetAtTime(mix.masterGain, now, 0.25);
    this.humGain.gain.setTargetAtTime(mix.serverHum * 0.15, now, 0.25);
    this.noiseGain.gain.setTargetAtTime(
      Math.min(0.28, (mix.fireCrackling + mix.waterSteam + mix.ventilation) * 0.18),
      now,
      0.25
    );
  }

  stop(): void {
    if (this.ctx && this.masterNode) {
      this.masterNode.gain.setTargetAtTime(0, this.ctx.currentTime, 0.12);
    }
  }
}

export const ambientAudioEngine = new ProceduralAmbientAudioEngine();
