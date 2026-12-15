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

  it('classifies severity, deduplicates cues, interrupts radio for AI narration, and ducks AudioDirector layers', async () => {
    const {
      classifyIncidentAudioSeverity,
      resolveRadioChatterIntervalMs,
      resolveCameraDirectorAnnouncement,
      evaluateCommanderAudioEvents,
      MissionVoiceCoordinator
    } = await import('../src/audio/MissionAudioCueEngine');
    const { buildSimulatedSnapshotAtTick } = await import('../src/services/MockSnapshotProvider');
    const { evaluateBuildingAnalysis } = await import(
      '../src/components/tablet/advisor/RiskAssessmentEngine'
    );
    const { SCENARIO_CATALOG } = await import('../src/director/ScenarioCatalog');

    const scenario = SCENARIO_CATALOG[0]!;
    const baseSnapshot = buildSimulatedSnapshotAtTick(20);
    const quietSnapshot = { ...baseSnapshot, fires: [] };
    const facility = {
      fireDoorsSealed: false,
      lockedZones: [],
      dampersClosed: false,
      ventilationOpen: true,
      positivePressureActive: false,
      hvacShutdown: false,
      sprinklersEnabled: false,
      powerIsolated: false,
      safeZonesDeclared: []
    };
    const baseAnalysis = evaluateBuildingAnalysis(quietSnapshot, scenario, 0, 0.2, facility);
    const quietAnalysis = {
      ...baseAnalysis,
      fireGrowthKw: 0,
      smokeSpreadPct: 0,
      victimRiskPct: 0,
      structuralStabilityPct: 100
    };

    expect(classifyIncidentAudioSeverity(0, quietAnalysis, quietSnapshot, false)).toBe(
      'NORMAL_MONITORING'
    );
    expect(classifyIncidentAudioSeverity(1, quietAnalysis, quietSnapshot, false)).toBe(
      'FIRE_CONFIRMED'
    );
    expect(
      classifyIncidentAudioSeverity(
        4,
        { ...quietAnalysis, fireGrowthKw: 400, victimRiskPct: 70 },
        baseSnapshot,
        false
      )
    ).toBe('CRITICAL_EMERGENCY');
    expect(classifyIncidentAudioSeverity(8, quietAnalysis, quietSnapshot, true)).toBe(
      'RECOVERY_PHASE'
    );

    expect(resolveRadioChatterIntervalMs('CRITICAL_EMERGENCY')).toBe(5500);
    expect(resolveRadioChatterIntervalMs('FIRE_CONFIRMED')).toBe(8500);
    expect(resolveRadioChatterIntervalMs('RECOVERY_PHASE')).toBe(12000);
    expect(resolveRadioChatterIntervalMs('NORMAL_MONITORING')).toBe(15000);

    expect(resolveCameraDirectorAnnouncement('IncidentFocus')?.key).toBe('cam-fire-origin');
    expect(resolveCameraDirectorAnnouncement('FloorIsolation')?.key).toBe('cam-smoke-vent');
    expect(resolveCameraDirectorAnnouncement('MissionFocus')?.key).toBe('cam-evac-route');
    expect(resolveCameraDirectorAnnouncement('VehicleFollow')?.key).toBe('cam-team-deploy');
    expect(resolveCameraDirectorAnnouncement('RoomFocus')?.key).toBe('cam-hazard-zone');

    expect(
      evaluateCommanderAudioEvents({
        scenarioId: scenario.id,
        scenarioTitle: scenario.title,
        chapterIndex: 2,
        snapshot: baseSnapshot,
        analysis: quietAnalysis,
        playing: false,
        missionComplete: false
      })
    ).toHaveLength(0);

    const activeEvents = evaluateCommanderAudioEvents({
      scenarioId: scenario.id,
      scenarioTitle: scenario.title,
      chapterIndex: 7,
      snapshot: {
        ...baseSnapshot,
        routes: [
          {
            id: 901,
            label: 'East Corridor',
            missionId: null,
            floorId: 1,
            kind: 'Blocked',
            waypoints: [],
            totalDistanceM: 14,
            estimatedTimeS: 18,
            maxHazard: 0.9
          },
          {
            id: 902,
            label: 'North Exit',
            missionId: null,
            floorId: 1,
            kind: 'Safe',
            waypoints: [],
            totalDistanceM: 22,
            estimatedTimeS: 26,
            maxHazard: 0.1
          }
        ]
      },
      analysis: {
        ...quietAnalysis,
        smokeSpreadPct: 35,
        fireGrowthKw: 310,
        structuralStabilityPct: 80,
        victimRiskPct: 50
      },
      playing: true,
      missionComplete: false
    });
    expect(activeEvents.some((c) => c.key === `evt-detected-${scenario.id}`)).toBe(true);
    expect(activeEvents.some((c) => c.key === `evt-exit-${scenario.id}`)).toBe(true);
    expect(activeEvents.some((c) => c.key === `evt-route-${scenario.id}`)).toBe(true);
    expect(activeEvents.some((c) => c.key === `evt-decreasing-${scenario.id}`)).toBe(true);

    const coordinator = new MissionVoiceCoordinator();
    const captions: Array<{ speaker: string; text: string; priority: string } | null> = [];
    const speakingStates: boolean[] = [];
    coordinator.subscribeCaption((cap) => captions.push(cap));
    coordinator.subscribeAiSpeaking((s) => speakingStates.push(s));

    const radioCue = {
      key: 'radio-1',
      priority: 'radio-chatter' as const,
      speaker: 'ALPHA ONE',
      text: 'Alpha One to Command.'
    };
    const queuedRadioCue = {
      key: 'radio-2',
      priority: 'radio-chatter' as const,
      speaker: 'COMMAND',
      text: 'Copy.'
    };
    expect(coordinator.enqueue(radioCue, false)).toBe(true);
    expect(coordinator.enqueue(radioCue, false)).toBe(false);
    expect(coordinator.enqueue(queuedRadioCue, false)).toBe(true);
    expect(coordinator.enqueue(queuedRadioCue, false, true)).toBe(false);

    const aiCue = {
      key: 'ai-1',
      priority: 'ai-narration' as const,
      speaker: 'COMMAND AI',
      text: 'Incident detected.'
    };
    expect(coordinator.enqueue(aiCue, false)).toBe(true);
    expect(coordinator.isAiNarrationActive()).toBe(true);
    expect(captions[captions.length - 1]?.text).toBe('Incident detected.');
    expect(speakingStates).toContain(true);
    coordinator.dispose();

    const baseFrame = AudioDirector.syncFrame({
      scenarioId: scenario.id,
      chapterIndex: 2,
      missionElapsedS: 45,
      stage: 'RUNNING',
      inAarView: false,
      snapshot: baseSnapshot,
      buildingAnalysis: baseAnalysis,
      facilitySystems: facility,
      activeTransmission: null,
      aiNarrationActive: false,
      severity: 'NORMAL_MONITORING'
    });
    const duckedFrame = AudioDirector.syncFrame({
      scenarioId: scenario.id,
      chapterIndex: 5,
      missionElapsedS: 90,
      stage: 'RUNNING',
      inAarView: false,
      snapshot: baseSnapshot,
      buildingAnalysis: baseAnalysis,
      facilitySystems: facility,
      activeTransmission: null,
      aiNarrationActive: true,
      severity: 'CRITICAL_EMERGENCY'
    });
    expect(duckedFrame.duckingPlan.radioGain).toBeLessThan(baseFrame.duckingPlan.radioGain);
    expect(duckedFrame.duckingPlan.musicGain).toBeLessThan(baseFrame.duckingPlan.musicGain);
    expect(duckedFrame.duckingPlan.ambientGain).toBeLessThan(baseFrame.duckingPlan.ambientGain);
    AudioDirector.disposeAll();
  });
});
