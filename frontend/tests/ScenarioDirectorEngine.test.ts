import { describe, expect, it } from 'vitest';
import { getScenarioById, SCENARIO_CATALOG } from '../src/director/ScenarioCatalog';
import {
  evaluateStoryClock,
  reconcileProgressWithVoice,
  resolveSpokenSentenceIndex
} from '../src/director/StoryClock';
import {
  formatTextForHumanSpeech,
  selectBestHumanVoice
} from '../src/director/VoiceNarrationService';
import {
  computeContinuousTickForChapter,
  evaluateChapterCameraSpline,
  evaluateDirectedCameraShot,
  resolveDirectorShotType
} from '../src/director/ScenarioDirectorEngine';
import { computeQnxOrchestrationState } from '../src/simulation/QnxOrchestrationEngine';
import { buildSimulatedSnapshotAtTick } from '../src/services/MockSnapshotProvider';
import { useScenarioDirectorStore } from '../src/state/useScenarioDirectorStore';

describe('ScenarioDirector (Phase 9.7)', () => {
  it('provides 10 complete emergency scenarios each with 10 chapters and 5 camera shots', () => {
    expect(SCENARIO_CATALOG).toHaveLength(10);
    for (const scenario of SCENARIO_CATALOG) {
      expect(scenario.chapters).toHaveLength(10);
      for (const ch of scenario.chapters) {
        expect(ch.voiceNarrationPlaceholder).toContain('[Placeholder]');
        expect(ch.qnxCapabilityHighlight.length).toBeGreaterThan(10);
        expect(ch.voiceScript.length).toBeGreaterThanOrEqual(3);
        expect(ch.cameraShots.opening.position).toHaveLength(3);
        expect(ch.cameraShots.main.position).toHaveLength(3);
        expect(ch.cameraShots.closeUp.position).toHaveLength(3);
        expect(ch.cameraShots.wide.position).toHaveLength(3);
        expect(ch.cameraShots.ending.position).toHaveLength(3);
      }
    }
  });

  it('interpolates camera spline and continuous ticks smoothly without snapping', () => {
    const ch = getScenarioById('battery-lab-fire').chapters[0]!;
    const s0 = evaluateChapterCameraSpline(ch, 0);
    const sMid = evaluateChapterCameraSpline(ch, 0.5);
    const s1 = evaluateChapterCameraSpline(ch, 1);

    expect(s0.position).toEqual(ch.cameraShots.opening.position);
    expect(s1.position).toEqual(ch.cameraShots.ending.position);
    expect(sMid.position).not.toEqual(s0.position);

    const t0 = computeContinuousTickForChapter(ch, 0);
    const tHalf = computeContinuousTickForChapter(ch, 0.5);
    expect(tHalf).toBeGreaterThan(t0);
    expect(tHalf).toBeLessThan(ch.tickEnd);
  });

  it('supports play, speed multiplier, manual mode pause, next/previous, and restart', () => {
    const store = useScenarioDirectorStore;
    store.getState().restartScenario();
    store.getState().setAutoPlay(false);
    store.getState().setSpeed(5);
    store.getState().setPlaying(true);

    // Chapter 1 duration is 12s; at 5x, 3.0s exceeds 100% progress and pauses for Manual Continue
    store.getState().advanceFrame(3.0);
    expect(store.getState().awaitingManualContinue).toBe(true);
    expect(store.getState().playing).toBe(false);

    store.getState().nextChapter();
    expect(store.getState().chapterIndex).toBe(1);
    store.getState().previousChapter();
    expect(store.getState().chapterIndex).toBe(0);
    store.getState().restartScenario();
    expect(store.getState().chapterIndex).toBe(0);
    expect(store.getState().chapterProgress).toBe(0);
  });

  it('produces complete QNX ORCHESTRATION CORE telemetry, explainable decisions, and timeline', () => {
    const snap = buildSimulatedSnapshotAtTick(14);
    const qnx = computeQnxOrchestrationState(snap);
    expect(qnx.incomingSensors).toHaveLength(10);
    expect(qnx.pipeline).toHaveLength(9);
    expect(qnx.missionState.sensorConfidencePct).toBeGreaterThanOrEqual(90);
    expect(qnx.activeDecision.decision).toContain('FD-12');
    expect(qnx.activeDecision.evidence.length).toBeGreaterThanOrEqual(3);
    expect(qnx.activeDecision.expectedResult.length).toBeGreaterThan(10);
    expect(qnx.activeDecision.actualResult.length).toBeGreaterThan(10);
    expect(qnx.scheduler.syncedServicesCount).toBe(18);
    expect(qnx.partitions).toHaveLength(4);
    expect(qnx.activeDecision.reason.length).toBeGreaterThan(10);
    expect(qnx.resources).toHaveLength(11);
    expect(qnx.timeline).toHaveLength(10);
    expect(qnx.missionState.determinismStatus).toContain('100%');
  });

  it('derives StoryClock phases, cameraProgress, and captionSentenceIndex deterministically', () => {
    const ch = getScenarioById('battery-lab-fire').chapters[0]!;
    const intro = evaluateStoryClock(ch, 0, 0.05);
    const action = evaluateStoryClock(ch, 0, 0.5);
    const summary = evaluateStoryClock(ch, 0, 0.95);
    expect(intro.scenePhase).toBe('intro');
    expect(action.scenePhase).toBe('action');
    expect(summary.scenePhase).toBe('summary');
    expect(action.captionSentenceIndex).toBe(1);
    expect(summary.cameraProgress).toBeCloseTo(0.95, 4);
  });

  it('ensures StoryClock cameraProgress never outruns active narration sentence', () => {
    const ch = getScenarioById('battery-lab-fire').chapters[0]!;
    const count = ch.voiceScript.length;
    for (const p of [0.05, 0.25, 0.5, 0.75]) {
      const frame = evaluateStoryClock(ch, 0, p);
      expect(frame.cameraProgress).toBeLessThanOrEqual((frame.captionSentenceIndex + 1) / count);
    }
  });

  it('holds chapter completion while voiceSpeaking is active and pauses when voicePaused is true', () => {
    const store = useScenarioDirectorStore;
    store.getState().restartScenario();
    store.getState().setAutoPlay(true);
    store.getState().setVoiceEnabled(true);
    store.getState().setVoiceMuted(false);
    store.getState().setVoiceSpeaking(true);
    store.getState().setPlaying(true);

    // Paused voice halts StoryClock progress
    store.getState().setVoicePaused(true);
    store.getState().advanceFrame(2.0);
    expect(store.getState().chapterProgress).toBe(0);

    // Resumed voice holds at 0.98 until voiceSpeaking finishes
    store.getState().setVoicePaused(false);
    store.getState().setSpeed(5);
    store.getState().advanceFrame(3.0);
    expect(store.getState().chapterIndex).toBe(0);
    expect(store.getState().chapterProgress).toBeCloseTo(0.98, 2);

    // Once voice finishes, chapter advances cleanly
    store.getState().setVoiceSpeaking(false);
    store.getState().advanceFrame(0.5);
    expect(store.getState().chapterIndex).toBe(1);
    store.getState().setVoiceEnabled(false);
  });

  it('maps TTS boundary character offsets to exact spoken sentences without drift', () => {
    const sentences = ['First sentence.', 'Second sentence here.', 'Third sentence.'];
    expect(resolveSpokenSentenceIndex(sentences, null, 1)).toBe(1);
    expect(resolveSpokenSentenceIndex(sentences, 4, 0)).toBe(0);
    expect(resolveSpokenSentenceIndex(sentences, 18, 0)).toBe(1);
    expect(resolveSpokenSentenceIndex(sentences, 42, 0)).toBe(2);
  });

  it('normalizes technical acronyms for natural speech and ranks human voices highest', () => {
    const spoken = formatTextForHumanSpeech(
      'QNX isolates HVAC and BMS in AMC-01 at 42°C within 2ms — verified.'
    );
    expect(spoken).toContain('Q-N-X');
    expect(spoken).toContain('H-vac');
    expect(spoken).toContain('B-M-S');
    expect(spoken).toContain('A-M-C zero one');
    expect(spoken).toContain('42 degrees Celsius');
    expect(spoken).toContain('2 milliseconds');

    const mockVoices = [
      { name: 'Zarvox', lang: 'en-US', localService: true } as SpeechSynthesisVoice,
      {
        name: 'Microsoft Aria Online (Natural) - English (United States)',
        lang: 'en-US',
        localService: false
      } as SpeechSynthesisVoice
    ];
    expect(selectBestHumanVoice(mockVoices)?.name).toContain('Aria');
  });

  it('reconciles StoryClock progress with active spoken sentence without drift', () => {
    const sentences = ['Short one.', 'Much longer second sentence for timing.', 'Final beat.'];
    // Slow narration still on sentence 0: hold before sentence 1 starts
    const held = reconcileProgressWithVoice(0.24, 0.4, sentences, 0, true);
    expect(held).toBeLessThan(0.4);
    // Voice jumped ahead to sentence 2: catch up smoothly toward sentence 2 start
    const caughtUp = reconcileProgressWithVoice(0.2, 0.22, sentences, 2, true);
    expect(caughtUp).toBeGreaterThan(0.22);
  });

  it('supports all 11 director shot types and anticipates action smoothly ahead of peak beat (Phase 11.11)', () => {
    const ch = getScenarioById('battery-lab-fire').chapters[3]!;
    const directedMid = evaluateDirectedCameraShot(ch, 0.5);
    expect(directedMid.shotType).toBe('Close-up');
    expect(directedMid.dampingWeight).toBeCloseTo(0.3, 2);

    const holdEnd = evaluateDirectedCameraShot(ch, 0.95);
    expect(holdEnd.shotType).toBe('Hold');
    expect(holdEnd.dampingWeight).toBeLessThan(directedMid.dampingWeight);

    const seen = new Set<string>();
    for (let c = 1; c <= 10; c++) {
      for (const p of [0.05, 0.25, 0.45, 0.65, 0.85]) {
        seen.add(resolveDirectorShotType(c, p));
      }
    }
    for (const req of [
      'Wide',
      'Medium',
      'Close-up',
      'Tracking',
      'Follow',
      'Orbit',
      'Reveal',
      'Push',
      'Pull',
      'Hold',
      'Return'
    ]) {
      expect(seen.has(req)).toBe(true);
    }
  });

  it('activates Presentation Mode with slower pacing, voice, subtitles, and auto-play (Phase 11.13)', () => {
    const store = useScenarioDirectorStore;
    store.getState().restartScenario();
    store.getState().setSpeed(1);
    store.getState().setDirectorMode('presentation');
    expect(store.getState().directorMode).toBe('presentation');
    expect(store.getState().voiceEnabled).toBe(true);
    expect(store.getState().subtitlesVisible).toBe(true);
    expect(store.getState().autoPlay).toBe(true);

    store.getState().setPlaying(true);
    store.getState().advanceFrame(2.0);
    const presentationProgress = store.getState().chapterProgress;

    store.getState().restartScenario();
    store.getState().setDirectorMode('story');
    store.getState().setPlaying(true);
    store.getState().advanceFrame(2.0);
    const storyProgress = store.getState().chapterProgress;

    expect(presentationProgress).toBeLessThan(storyProgress);
    store.getState().setVoiceEnabled(false);
    store.getState().restartScenario();
  });

  it('activates Live Operation Mode with minimal alerts, muted documentary voice, and 1.5x updates (Phase 11.14)', () => {
    const store = useScenarioDirectorStore;
    store.getState().restartScenario();
    store.getState().setSpeed(1);
    store.getState().setDirectorMode('live');
    expect(store.getState().directorMode).toBe('live');
    expect(store.getState().voiceEnabled).toBe(false);

    store.getState().setPlaying(true);
    store.getState().advanceFrame(2.0);
    const liveProgress = store.getState().chapterProgress;

    store.getState().restartScenario();
    store.getState().setDirectorMode('story');
    store.getState().setPlaying(true);
    store.getState().advanceFrame(2.0);
    const storyProgress = store.getState().chapterProgress;

    expect(liveProgress).toBeGreaterThan(storyProgress);
    store.getState().restartScenario();
  });
});
