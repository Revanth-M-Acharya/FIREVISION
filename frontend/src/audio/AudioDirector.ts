import type { LiveBuildingAnalysis } from '../components/tablet/advisor/advisorTypes';
import type { FacilitySystemStates } from '../components/tablet/decisions/decisionTypes';
import type { GuidedLoopStage } from '../components/tablet/gameplay/guidedGameplayTypes';
import type { RadioTransmission } from '../director/radio/radioTypes';
import type { DigitalTwinSnapshot } from '../types/snapshot';
import {
  AmbientAudioEngine,
  type ActiveAmbientMix,
  selectScenarioAmbientLayers
} from './AmbientAudioEngine';
import { useAudioSettingsStore } from './AudioSettingsStore';
import { type BuildingAudioZonePlan, evaluateBuildingAudioZones } from './BuildingAudioZones';
import { type MusicMoodState, MusicDirector } from './MusicDirector';
import { RadioVoiceProcessor } from './RadioVoiceProcessor';
import { SpatialAudioEngine } from './SpatialAudioEngine';
import {
  type AudioPriorityChannel,
  type DuckingGainPlan,
  evaluateVoicePriorityDucking
} from './VoicePriorityEngine';
import { mapRadioChannelToVoiceProfile } from './VoiceProfiles';

export interface AudioDirectorSyncInput {
  readonly scenarioId: string;
  readonly chapterIndex: number;
  readonly missionElapsedS: number;
  readonly stage: GuidedLoopStage;
  readonly inAarView: boolean;
  readonly snapshot: DigitalTwinSnapshot;
  readonly buildingAnalysis: LiveBuildingAnalysis;
  readonly facilitySystems: FacilitySystemStates;
  readonly activeTransmission: RadioTransmission | null;
  readonly cameraPosition?: readonly [number, number, number];
}

export interface AudioDirectorFrameState {
  readonly duckingPlan: DuckingGainPlan;
  readonly ambientMix: ActiveAmbientMix;
  readonly buildingZones: BuildingAudioZonePlan;
  readonly musicMood: MusicMoodState;
  readonly activeVoiceProfile: string | null;
}

class AudioDirectorService {
  private ctx: AudioContext | null = null;
  private masterGain: GainNode | null = null;
  private readonly radioProcessor = new RadioVoiceProcessor();
  private readonly ambientEngine = new AmbientAudioEngine();
  private readonly spatialEngine = new SpatialAudioEngine();
  private readonly musicDirector = new MusicDirector();

  private ensureContext(): boolean {
    if (typeof window === 'undefined') return false;
    const AudioCtx =
      window.AudioContext ??
      (window as unknown as { webkitAudioContext?: typeof AudioContext }).webkitAudioContext;
    if (!AudioCtx) return false;

    try {
      if (!this.ctx) {
        this.ctx = new AudioCtx();
        this.masterGain = this.ctx.createGain();
        this.masterGain.connect(this.ctx.destination);
      }
      return true;
    } catch {
      return false;
    }
  }

  public syncFrame(input: AudioDirectorSyncInput): AudioDirectorFrameState {
    const settings = useAudioSettingsStore.getState();
    const canPlay = settings.audioEnabled && !settings.muted;

    const buildingZones = evaluateBuildingAudioZones(
      input.scenarioId,
      input.chapterIndex,
      input.snapshot,
      input.facilitySystems
    );

    const ambientMix = selectScenarioAmbientLayers(
      input.scenarioId,
      input.chapterIndex,
      input.buildingAnalysis,
      input.facilitySystems
    );

    const activeChannels: AudioPriorityChannel[] = [];
    let activeVoiceProfile: ReturnType<typeof mapRadioChannelToVoiceProfile> | null = null;
    if (input.activeTransmission) {
      const profileId = mapRadioChannelToVoiceProfile(input.activeTransmission.channel);
      activeVoiceProfile = profileId;
      if (profileId === 'Commander') activeChannels.push('Commander');
      else if (profileId === 'Medical') activeChannels.push('Medical');
      else if (profileId === 'Police') activeChannels.push('Police');
      else if (profileId === 'QNX') activeChannels.push('QNX');
      else activeChannels.push('Firefighter');
    }

    const alarmActive = buildingZones.activeAlarms.length > 0 && input.chapterIndex >= 2;
    const duckingPlan = evaluateVoicePriorityDucking(activeChannels, alarmActive);

    const hasCtx = canPlay ? this.ensureContext() : false;
    if (this.masterGain && this.ctx) {
      this.masterGain.gain.value = canPlay ? settings.masterVolume : 0;
    }

    const musicMood = this.musicDirector.syncMusic(
      hasCtx ? this.ctx : null,
      this.masterGain,
      input.stage,
      input.inAarView,
      Boolean(input.activeTransmission),
      settings.musicVolume * duckingPlan.musicGain,
      canPlay
    );

    this.ambientEngine.syncAmbientBed(
      hasCtx ? this.ctx : null,
      this.masterGain,
      ambientMix,
      settings.ambientVolume * duckingPlan.ambientGain,
      canPlay && input.stage !== 'BRIEFING'
    );

    if (input.cameraPosition) {
      this.spatialEngine.updateListenerPosition(hasCtx ? this.ctx : null, input.cameraPosition);
    }
    this.spatialEngine.syncEmitters(
      hasCtx ? this.ctx : null,
      this.masterGain,
      buildingZones.emitters,
      canPlay
    );

    if (canPlay && input.activeTransmission && activeVoiceProfile) {
      this.radioProcessor.processTransmission(
        this.ctx,
        this.masterGain,
        {
          id: input.activeTransmission.id,
          profileId: activeVoiceProfile,
          transcript: input.activeTransmission.transcript,
          gainMultiplier: settings.radioVolume * duckingPlan.radioGain
        },
        canPlay
      );
    }

    return {
      duckingPlan,
      ambientMix,
      buildingZones,
      musicMood,
      activeVoiceProfile
    };
  }

  public async unlockAutoplay(): Promise<'running' | 'blocked'> {
    if (!this.ensureContext() || !this.ctx) {
      return 'blocked';
    }
    try {
      if (this.ctx.state === 'suspended' && typeof this.ctx.resume === 'function') {
        await this.ctx.resume();
      }
      return this.ctx.state === 'running' ? 'running' : 'blocked';
    } catch {
      return 'blocked';
    }
  }

  public disposeAll(): void {
    this.ambientEngine.stop();
    this.musicDirector.stop();
    this.spatialEngine.dispose();
    this.radioProcessor.resetHistory();
    try {
      this.masterGain?.disconnect();
      if (this.ctx && typeof this.ctx.close === 'function') {
        void this.ctx.close().catch(() => {});
      }
    } catch {
      // Safe cleanup
    }
    this.masterGain = null;
    this.ctx = null;
  }
}

export const AudioDirector = new AudioDirectorService();
