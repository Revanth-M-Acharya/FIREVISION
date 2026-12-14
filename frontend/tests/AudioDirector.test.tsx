import { describe, expect, it } from 'vitest';
import { selectScenarioAmbientLayers } from '../src/audio/AmbientAudioEngine';
import { AudioDirector } from '../src/audio/AudioDirector';
import { useAudioSettingsStore } from '../src/audio/AudioSettingsStore';
import { evaluateBuildingAudioZones } from '../src/audio/BuildingAudioZones';
import { resolveMusicMood } from '../src/audio/MusicDirector';
import { evaluateVoicePriorityDucking } from '../src/audio/VoicePriorityEngine';
import { mapRadioChannelToVoiceProfile, VOICE_PROFILES } from '../src/audio/VoiceProfiles';
import type { LiveBuildingAnalysis } from '../src/components/tablet/advisor/advisorTypes';
import type { FacilitySystemStates } from '../src/components/tablet/decisions/decisionTypes';
import { generateScenarioArchive } from '../src/services/MockSnapshotProvider';

const BASE_FACILITY: FacilitySystemStates = {
  fireDoorsSealed: false,
  lockedZones: [],
  dampersClosed: false,
  ventilationOpen: false,
  positivePressureActive: false,
  hvacShutdown: false,
  sprinklersEnabled: false,
  powerIsolated: false,
  safeZonesDeclared: []
};

const BASE_ANALYSIS: LiveBuildingAnalysis = {
  fireGrowthKw: 380,
  smokeSpreadPct: 48,
  gasSpreadPpm: 180,
  floodProgressPct: 0,
  temperatureC: 240,
  visibilityM: 6.5,
  airQualityLabel: 'Critical',
  victimRiskPct: 62,
  responderRiskPct: 45,
  buildingDamagePct: 22,
  criticalInfraHealthPct: 82,
  escapeRoutesClear: 2,
  escapeRoutesTotal: 3,
  electricalRiskLevel: 'HIGH',
  structuralStabilityPct: 88,
  missionProgressPct: 40
};

describe('Phase 13.3 — Cinematic Audio & Voice Production', () => {
  it('defines distinct acoustic profiles across all 8 voice categories', () => {
    expect(Object.keys(VOICE_PROFILES)).toHaveLength(8);
    expect(VOICE_PROFILES.Narrator.radioFiltered).toBe(false);
    expect(VOICE_PROFILES.Firefighter.radioFiltered).toBe(true);
    expect(VOICE_PROFILES.Firefighter.distortionDrive).toBeGreaterThan(
      VOICE_PROFILES.Medical.distortionDrive
    );
    expect(VOICE_PROFILES.PublicAddress.echoDelayS).toBeGreaterThan(0);
    expect(mapRadioChannelToVoiceProfile('EMS')).toBe('Medical');
    expect(mapRadioChannelToVoiceProfile('QNX SYSTEM')).toBe('QNX');
    expect(mapRadioChannelToVoiceProfile('ALPHA TEAM')).toBe('Firefighter');
  });

  it('enforces priority ducking hierarchy and dynamic music moods', () => {
    const alarmPlan = evaluateVoicePriorityDucking(['Firefighter', 'QNX'], true);
    expect(alarmPlan.dominantChannel).toBe('EmergencyAlarm');
    expect(alarmPlan.musicGain).toBeLessThan(0.5);
    expect(alarmPlan.ambientGain).toBeLessThan(0.6);

    const cmdPlan = evaluateVoicePriorityDucking(['Commander', 'Firefighter'], false);
    expect(cmdPlan.dominantChannel).toBe('Commander');
    expect(cmdPlan.radioGain).toBeLessThan(1);

    expect(resolveMusicMood('BRIEFING', false, false).mood).toBe('LOW_TENSION');
    expect(resolveMusicMood('CHECKPOINT_PAUSE', false, true).mood).toBe('DECISION_DUCKED');
    expect(resolveMusicMood('MISSION_COMPLETE', false, false).mood).toBe('RESOLUTION_CUE');
    expect(resolveMusicMood('RUNNING', true, false).mood).toBe('INSPIRATIONAL_AAR');
  });

  it('selects scenario ambient layers, 3D building audio zones, and AudioSettingsStore bounds', () => {
    const snapshot = generateScenarioArchive(25)[16]!;
    const floodMix = selectScenarioAmbientLayers('flood', 4, BASE_ANALYSIS, {
      ...BASE_FACILITY,
      sprinklersEnabled: true
    });
    expect(floodMix.layers.some((l) => l.id === 'waterFlow')).toBe(true);
    expect(floodMix.layers.some((l) => l.id === 'sprinklers')).toBe(true);

    const zones = evaluateBuildingAudioZones('battery-lab-fire', 4, snapshot, {
      ...BASE_FACILITY,
      powerIsolated: true
    });
    expect(zones.activeAlarms).toContain('fireAlarm');
    expect(zones.activeAlarms).toContain('evacuationAlarm');
    expect(zones.activeAlarms).toContain('powerFailure');
    expect(zones.emitters.some((e) => e.kind === 'fire')).toBe(true);

    useAudioSettingsStore.getState().setMasterVolume(1.4);
    expect(useAudioSettingsStore.getState().masterVolume).toBe(1);
    useAudioSettingsStore.getState().resetAudioSettings();
    expect(useAudioSettingsStore.getState().audioEnabled).toBe(false);
  });

  it('orchestrates AudioDirector deterministically and disposes cleanly', () => {
    const snapshot = generateScenarioArchive(25)[14]!;
    const frame = AudioDirector.syncFrame({
      scenarioId: 'battery-lab-fire',
      chapterIndex: 4,
      missionElapsedS: 50,
      stage: 'CHECKPOINT_PAUSE',
      inAarView: false,
      snapshot,
      buildingAnalysis: BASE_ANALYSIS,
      facilitySystems: BASE_FACILITY,
      activeTransmission: null,
      cameraPosition: [18, 12, 24]
    });

    expect(frame.musicMood).toBe('DECISION_DUCKED');
    expect(frame.ambientMix.layers.length).toBeGreaterThan(0);
    AudioDirector.disposeAll();
  });
});
