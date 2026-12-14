import { create } from 'zustand';
import {
  getScenarioById,
  type ScenarioChapter,
  type ScenarioDefinition
} from '../director/ScenarioCatalog';
import {
  advanceStoryClockProgress,
  evaluateStoryClock,
  reconcileProgressWithVoice
} from '../director/StoryClock';

export type DirectorPlaybackSpeed = 0.5 | 1 | 2 | 5;
export type DirectorExperienceMode = 'story' | 'presentation' | 'live';

interface ScenarioDirectorState {
  readonly enabled: boolean;
  readonly directorMode: DirectorExperienceMode;
  readonly scenarioId: string;
  readonly chapterIndex: number;
  readonly chapterProgress: number;
  readonly playing: boolean;
  readonly autoPlay: boolean;
  readonly speed: DirectorPlaybackSpeed;
  readonly awaitingManualContinue: boolean;
  readonly narratorVisible: boolean;
  readonly voiceEnabled: boolean;
  readonly voicePaused: boolean;
  readonly voiceMuted: boolean;
  readonly voiceSpeaking: boolean;
  readonly activeVoiceSentenceIndex: number | null;
  readonly voiceReplayNonce: number;
  readonly subtitlesVisible: boolean;
  readonly worldCalloutsVisible: boolean;

  setEnabled: (enabled: boolean) => void;
  setDirectorMode: (mode: DirectorExperienceMode) => void;
  setScenarioId: (scenarioId: string) => void;
  setChapterIndex: (index: number) => void;
  nextChapter: () => void;
  previousChapter: () => void;
  restartScenario: () => void;
  setPlaying: (playing: boolean) => void;
  setAutoPlay: (autoPlay: boolean) => void;
  setSpeed: (speed: DirectorPlaybackSpeed) => void;
  setNarratorVisible: (visible: boolean) => void;
  setVoiceEnabled: (enabled: boolean) => void;
  setVoicePaused: (paused: boolean) => void;
  setVoiceMuted: (muted: boolean) => void;
  setVoiceSpeaking: (speaking: boolean) => void;
  setActiveVoiceSentenceIndex: (sentenceIndex: number | null) => void;
  triggerVoiceReplay: () => void;
  setSubtitlesVisible: (visible: boolean) => void;
  setWorldCalloutsVisible: (visible: boolean) => void;
  advanceFrame: (deltaSeconds: number) => number;
}

export const useScenarioDirectorStore = create<ScenarioDirectorState>((set, get) => ({
  enabled: true,
  directorMode: 'story',
  scenarioId: 'battery-lab-fire',
  chapterIndex: 0,
  chapterProgress: 0,
  playing: false,
  autoPlay: true,
  speed: 1,
  awaitingManualContinue: false,
  narratorVisible: true,
  voiceEnabled: false,
  voicePaused: false,
  voiceMuted: false,
  voiceSpeaking: false,
  activeVoiceSentenceIndex: null,
  voiceReplayNonce: 0,
  subtitlesVisible: true,
  worldCalloutsVisible: true,

  setEnabled: (enabled) => set({ enabled }),
  setDirectorMode: (directorMode) =>
    set((s) =>
      directorMode === 'presentation'
        ? {
            directorMode,
            autoPlay: true,
            voiceEnabled: true,
            voicePaused: false,
            voiceMuted: false,
            narratorVisible: true,
            subtitlesVisible: true,
            worldCalloutsVisible: true
          }
        : directorMode === 'live'
          ? {
              directorMode,
              autoPlay: true,
              voiceEnabled: false,
              voicePaused: false,
              narratorVisible: true,
              subtitlesVisible: true,
              worldCalloutsVisible: true
            }
          : { directorMode, narratorVisible: s.narratorVisible }
    ),
  setScenarioId: (scenarioId) =>
    set({
      scenarioId,
      chapterIndex: 0,
      chapterProgress: 0,
      playing: false,
      awaitingManualContinue: false,
      activeVoiceSentenceIndex: null
    }),
  setChapterIndex: (index) => {
    const scenario = getScenarioById(get().scenarioId);
    const clamped = Math.max(0, Math.min(scenario.chapters.length - 1, index));
    set({
      chapterIndex: clamped,
      chapterProgress: 0,
      awaitingManualContinue: false,
      activeVoiceSentenceIndex: null
    });
  },
  nextChapter: () => {
    const { scenarioId, chapterIndex } = get();
    const scenario = getScenarioById(scenarioId);
    if (chapterIndex < scenario.chapters.length - 1) {
      set({
        chapterIndex: chapterIndex + 1,
        chapterProgress: 0,
        awaitingManualContinue: false,
        activeVoiceSentenceIndex: null
      });
    } else {
      set({
        playing: false,
        chapterProgress: 1,
        awaitingManualContinue: false,
        activeVoiceSentenceIndex: null
      });
    }
  },
  previousChapter: () => {
    const { chapterIndex } = get();
    set({
      chapterIndex: Math.max(0, chapterIndex - 1),
      chapterProgress: 0,
      awaitingManualContinue: false,
      activeVoiceSentenceIndex: null
    });
  },
  restartScenario: () =>
    set({
      chapterIndex: 0,
      chapterProgress: 0,
      playing: false,
      awaitingManualContinue: false,
      activeVoiceSentenceIndex: null
    }),
  setPlaying: (playing) =>
    set((s) => ({
      playing,
      awaitingManualContinue: false,
      voicePaused: s.voiceEnabled ? !playing : s.voicePaused
    })),
  setAutoPlay: (autoPlay) => set({ autoPlay }),
  setSpeed: (speed) => set({ speed }),
  setNarratorVisible: (narratorVisible) => set({ narratorVisible }),
  setVoiceEnabled: (voiceEnabled) => set({ voiceEnabled, voicePaused: false }),
  setVoicePaused: (voicePaused) =>
    set((s) => ({
      voicePaused,
      playing: s.voiceEnabled && !s.voiceMuted ? !voicePaused : s.playing
    })),
  setVoiceMuted: (voiceMuted) => set({ voiceMuted }),
  setVoiceSpeaking: (voiceSpeaking) => set({ voiceSpeaking }),
  setActiveVoiceSentenceIndex: (activeVoiceSentenceIndex) => set({ activeVoiceSentenceIndex }),
  triggerVoiceReplay: () =>
    set((s) => ({
      voiceReplayNonce: s.voiceReplayNonce + 1,
      voicePaused: false,
      activeVoiceSentenceIndex: 0
    })),
  setSubtitlesVisible: (subtitlesVisible) => set({ subtitlesVisible }),
  setWorldCalloutsVisible: (worldCalloutsVisible) => set({ worldCalloutsVisible }),
  advanceFrame: (deltaSeconds) => {
    const state = get();
    const scenario: ScenarioDefinition = getScenarioById(state.scenarioId);
    const chapter: ScenarioChapter = scenario.chapters[state.chapterIndex] ?? scenario.chapters[0]!;
    const voicePausedActive = state.voiceEnabled && !state.voiceMuted && state.voicePaused;
    if (!state.playing || state.awaitingManualContinue || voicePausedActive) {
      return evaluateStoryClock(chapter, state.chapterIndex, state.chapterProgress).continuousTick;
    }

    const effectiveSpeed =
      state.directorMode === 'presentation'
        ? state.speed * 0.78
        : state.directorMode === 'live'
          ? state.speed * 1.5
          : state.speed;
    const { nextProgress: rawNextProgress, completed } = advanceStoryClockProgress(
      state.chapterProgress,
      deltaSeconds,
      effectiveSpeed,
      chapter.estimatedDurationS
    );

    const nextProgress =
      state.voiceEnabled && !state.voiceMuted
        ? reconcileProgressWithVoice(
            state.chapterProgress,
            rawNextProgress,
            chapter.voiceScript,
            state.activeVoiceSentenceIndex,
            state.voiceSpeaking
          )
        : rawNextProgress;

    const waitingForVoice =
      completed && state.voiceEnabled && !state.voiceMuted && state.voiceSpeaking;
    if (waitingForVoice) {
      set({ chapterProgress: 0.98 });
      return evaluateStoryClock(chapter, state.chapterIndex, 0.98).continuousTick;
    }

    if (completed) {
      if (state.autoPlay && state.chapterIndex < scenario.chapters.length - 1) {
        const nextIdx = state.chapterIndex + 1;
        const nextCh = scenario.chapters[nextIdx]!;
        set({
          chapterIndex: nextIdx,
          chapterProgress: 0,
          awaitingManualContinue: false,
          activeVoiceSentenceIndex: null
        });
        return evaluateStoryClock(nextCh, nextIdx, 0).continuousTick;
      }
      set({
        chapterProgress: 1,
        playing: false,
        awaitingManualContinue: state.chapterIndex < scenario.chapters.length - 1,
        activeVoiceSentenceIndex: null
      });
      return evaluateStoryClock(chapter, state.chapterIndex, 1).continuousTick;
    }

    set({ chapterProgress: nextProgress });
    return evaluateStoryClock(chapter, state.chapterIndex, nextProgress).continuousTick;
  }
}));
