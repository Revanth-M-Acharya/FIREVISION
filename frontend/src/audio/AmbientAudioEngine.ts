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
  private oscNode: OscillatorNode | null = null;
  private gainNode: GainNode | null = null;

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
    const targetGain = Math.min(0.06, totalLevel * masterAmbientGain * 0.08);

    try {
      if (!this.oscNode || !this.gainNode) {
        this.oscNode = ctx.createOscillator();
        this.gainNode = ctx.createGain();
        this.oscNode.type = 'sine';
        this.oscNode.frequency.value = 62;
        this.gainNode.gain.value = targetGain;
        this.oscNode.connect(this.gainNode);
        this.gainNode.connect(destination);
        this.oscNode.start();
      } else {
        this.gainNode.gain.setTargetAtTime(targetGain, ctx.currentTime, 0.2);
      }
    } catch {
      // Safe fallback
    }
  }

  public stop(): void {
    try {
      this.oscNode?.stop();
      this.oscNode?.disconnect();
      this.gainNode?.disconnect();
    } catch {
      // Ignore already stopped
    }
    this.oscNode = null;
    this.gainNode = null;
  }
}
