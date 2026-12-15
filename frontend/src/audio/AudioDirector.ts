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
import { type IncidentAudioSeverity, MissionVoice } from './MissionAudioCueEngine';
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
  readonly aiNarrationActive?: boolean;
  readonly severity?: IncidentAudioSeverity;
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

    const aiSpeaking = Boolean(input.aiNarrationActive) || MissionVoice.isAiNarrationActive();
    const alarmActive = buildingZones.activeAlarms.length > 0 && input.chapterIndex >= 2;
    const baseDucking = evaluateVoicePriorityDucking(activeChannels, alarmActive);
    const duckingPlan: DuckingGainPlan = aiSpeaking
      ? {
          dominantChannel: 'Commander',
          voiceGain: 1,
          radioGain: baseDucking.radioGain * 0.28,
          musicGain: baseDucking.musicGain * 0.3,
          ambientGain: baseDucking.ambientGain * 0.35
        }
      : baseDucking;

    const severityMultiplier =
      input.severity === 'CRITICAL_EMERGENCY'
        ? 1.15
        : input.severity === 'FIRE_CONFIRMED'
          ? 0.95
          : input.severity === 'RECOVERY_PHASE'
            ? 0.65
            : input.stage === 'BRIEFING'
              ? 0.5
              : 0.7;

    const hasCtx = canPlay ? this.ensureContext() : false;
    if (this.masterGain && this.ctx) {
      this.masterGain.gain.value = canPlay ? settings.masterVolume : 0;
    }

    const musicMood = this.musicDirector.syncMusic(
      hasCtx ? this.ctx : null,
      this.masterGain,
      input.stage,
      input.inAarView,
      Boolean(input.activeTransmission) || aiSpeaking,
      settings.musicVolume * duckingPlan.musicGain,
      canPlay
    );

    this.ambientEngine.syncAmbientBed(
      hasCtx ? this.ctx : null,
      this.masterGain,
      ambientMix,
      settings.ambientVolume * duckingPlan.ambientGain * severityMultiplier,
      canPlay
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

  public triggerRadioEffect(
    id: string,
    channel: RadioTransmission['channel'],
    transcript: string
  ): void {
    const settings = useAudioSettingsStore.getState();
    const canPlay = settings.audioEnabled && !settings.muted;
    if (!canPlay || !this.ensureContext() || !this.ctx || !this.masterGain) return;
    const profileId = mapRadioChannelToVoiceProfile(channel);
    const duckFactor = MissionVoice.isAiNarrationActive() ? 0.28 : 1;
    this.radioProcessor.processTransmission(
      this.ctx,
      this.masterGain,
      {
        id,
        profileId,
        transcript,
        gainMultiplier: settings.radioVolume * duckFactor
      },
      true
    );
  }

  public playEmergencyAlarmPulse(): void {
    const settings = useAudioSettingsStore.getState();
    if (!settings.audioEnabled || settings.muted) return;
    if (!this.ensureContext() || !this.ctx || !this.masterGain) return;
    try {
      const now = this.ctx.currentTime;
      const osc = this.ctx.createOscillator();
      const gain = this.ctx.createGain();
      osc.type = 'triangle';
      osc.frequency.setValueAtTime(660, now);
      osc.frequency.setValueAtTime(520, now + 0.14);
      gain.gain.setValueAtTime(0.035, now);
      gain.gain.exponentialRampToValueAtTime(0.0001, now + 0.34);
      osc.connect(gain);
      gain.connect(this.masterGain);
      osc.onended = () => {
        try {
          osc.disconnect();
          gain.disconnect();
        } catch {
          // Ignore already disconnected
        }
      };
      osc.start(now);
      osc.stop(now + 0.36);
    } catch {
      // Safe fallback in stubbed environments
    }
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
    MissionVoice.reset(false);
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
