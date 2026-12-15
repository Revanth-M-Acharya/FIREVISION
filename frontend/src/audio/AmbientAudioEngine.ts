import type { LiveBuildingAnalysis } from '../components/tablet/advisor/advisorTypes';
import type { FacilitySystemStates } from '../components/tablet/decisions/decisionTypes';

export type AmbientLayerId =
  | 'electricalHum'
  | 'computerFans'
  | 'emergencyLighting'
  | 'ventilation'
  | 'smokeExhaust'
  | 'distantFire'
  | 'metalCreaks'
  | 'sprinklers'
  | 'waterFlow'
  | 'crowdPanic'
  | 'fireCrackling'
  | 'collapsedDebris'
  | 'wind';

export interface ActiveAmbientMix {
  readonly layers: readonly { id: AmbientLayerId; gain: number }[];
}

export function selectScenarioAmbientLayers(
  scenarioId: string,
  chapterIndex: number,
  buildingAnalysis: LiveBuildingAnalysis,
  facilitySystems: FacilitySystemStates
): ActiveAmbientMix {
  const ch = chapterIndex + 1;
  const layers: { id: AmbientLayerId; gain: number }[] = [];

  if (!facilitySystems.powerIsolated) {
    layers.push({ id: 'electricalHum', gain: 0.25 });
    layers.push({ id: 'computerFans', gain: scenarioId === 'server-room-fire' ? 0.55 : 0.2 });
  }

  if (ch >= 3) {
    layers.push({ id: 'emergencyLighting', gain: 0.15 });
  }

  if (!facilitySystems.hvacShutdown && ch >= 2) {
    layers.push({ id: 'ventilation', gain: 0.22 });
  } else if (facilitySystems.ventilationOpen) {
    layers.push({ id: 'smokeExhaust', gain: 0.45 });
  }

  if (buildingAnalysis.fireGrowthKw > 120) {
    layers.push({ id: 'distantFire', gain: 0.3 });
    layers.push({ id: 'fireCrackling', gain: Math.min(0.65, buildingAnalysis.fireGrowthKw / 800) });
  }

  if (facilitySystems.sprinklersEnabled) {
    layers.push({ id: 'sprinklers', gain: 0.4 });
  }

  if (scenarioId === 'flood') {
    layers.push({ id: 'waterFlow', gain: 0.65 });
  }

  if (ch >= 5 && ch <= 7 && buildingAnalysis.victimRiskPct > 40) {
    layers.push({ id: 'crowdPanic', gain: 0.28 });
  }

  if (scenarioId === 'explosion' && ch >= 4) {
    layers.push({ id: 'metalCreaks', gain: 0.35 });
    layers.push({ id: 'collapsedDebris', gain: 0.4 });
  }

  if (ch >= 8 || scenarioId === 'gas-leak') {
    layers.push({ id: 'wind', gain: 0.18 });
  }

  return { layers };
}

export class AmbientAudioEngine {
  private humOsc: OscillatorNode | null = null;
  private humGain: GainNode | null = null;
  private airSource: AudioBufferSourceNode | null = null;
  private airFilter: BiquadFilterNode | null = null;
  private airGain: GainNode | null = null;
  private noiseBuffer: AudioBuffer | null = null;

  private ensureNoiseBuffer(ctx: AudioContext): AudioBuffer | null {
    if (this.noiseBuffer && this.noiseBuffer.sampleRate === ctx.sampleRate) {
      return this.noiseBuffer;
    }
    if (typeof ctx.createBuffer !== 'function') return null;
    const len = Math.max(1024, Math.floor(ctx.sampleRate * 2));
    const buffer = ctx.createBuffer(1, len, ctx.sampleRate);
    const data = buffer.getChannelData(0);
    // Deterministic filtered pink-like rumble (zero abrupt loop click)
    let b0 = 0;
    for (let i = 0; i < len; i += 1) {
      const white = ((Math.sin(i * 12.9898) * 43758.5453) % 1) * 2 - 1;
      b0 = 0.96 * b0 + 0.04 * white;
      const fade = Math.min(1, i / 256, (len - 1 - i) / 256);
      data[i] = b0 * fade;
    }
    this.noiseBuffer = buffer;
    return buffer;
  }

  public syncAmbientBed(
    ctx: AudioContext | null,
    destination: AudioNode | null,
    mix: ActiveAmbientMix,
    masterAmbientGain: number,
    enabled: boolean
  ): void {
    if (!enabled || !ctx || !destination || mix.layers.length === 0 || masterAmbientGain <= 0.001) {
      this.stop();
      return;
    }

    const totalLevel = mix.layers.reduce((s, l) => s + l.gain, 0) / Math.max(1, mix.layers.length);
    const humTarget = Math.min(0.032, totalLevel * masterAmbientGain * 0.045);
    const airTarget = Math.min(0.055, totalLevel * masterAmbientGain * 0.09);

    try {
      if (!this.humOsc || !this.humGain) {
        this.humOsc = ctx.createOscillator();
        this.humGain = ctx.createGain();
        this.humOsc.type = 'sine';
        this.humOsc.frequency.value = 60;
        this.humGain.gain.value = humTarget;
        this.humOsc.connect(this.humGain);
        this.humGain.connect(destination);
        this.humOsc.start();
      } else {
        this.humGain.gain.setTargetAtTime(humTarget, ctx.currentTime, 0.25);
      }

      if (!this.airSource && typeof ctx.createBufferSource === 'function') {
        const buf = this.ensureNoiseBuffer(ctx);
        if (buf) {
          this.airSource = ctx.createBufferSource();
          this.airFilter = ctx.createBiquadFilter();
          this.airGain = ctx.createGain();
          this.airSource.buffer = buf;
          this.airSource.loop = true;
          this.airFilter.type = 'lowpass';
          this.airFilter.frequency.value = 380;
          this.airGain.gain.value = airTarget;
          this.airSource.connect(this.airFilter);
          this.airFilter.connect(this.airGain);
          this.airGain.connect(destination);
          this.airSource.start();
        }
      } else if (this.airGain) {
        this.airGain.gain.setTargetAtTime(airTarget, ctx.currentTime, 0.25);
      }
    } catch {
      // Safe fallback when Web Audio methods are stubbed
    }
  }

  public stop(): void {
    try {
      this.humOsc?.stop();
      this.humOsc?.disconnect();
      this.humGain?.disconnect();
      this.airSource?.stop();
      this.airSource?.disconnect();
      this.airFilter?.disconnect();
      this.airGain?.disconnect();
    } catch {
      // Ignore already stopped
    }
    this.humOsc = null;
    this.humGain = null;
    this.airSource = null;
    this.airFilter = null;
    this.airGain = null;
  }
}
