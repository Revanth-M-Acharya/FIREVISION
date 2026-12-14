import type { ScenarioChapter } from './ScenarioCatalog';

export type StoryScenePhase = 'intro' | 'action' | 'summary';

export interface StoryClockFrame {
  readonly chapterIndex: number;
  readonly chapterProgress: number;
  readonly elapsedInChapterS: number;
  readonly durationS: number;
  readonly continuousTick: number;
  readonly cameraProgress: number;
  readonly captionSentenceIndex: number;
  readonly scenePhase: StoryScenePhase;
  readonly isComplete: boolean;
}

/**
 * Single authoritative StoryClock deriving Voice, Camera, Caption,
 * Scene Phase, Continuous Tick, and Chapter Completion from one timeline.
 */
export function evaluateStoryClock(
  chapter: ScenarioChapter,
  chapterIndex: number,
  chapterProgress: number
): StoryClockFrame {
  const clamped = Math.max(0, Math.min(1, chapterProgress));
  const durationS = Math.max(1, chapter.estimatedDurationS);
  const elapsedInChapterS = clamped * durationS;
  const continuousTick = chapter.tickStart + (chapter.tickEnd - chapter.tickStart) * clamped;

  const sentenceCount = Math.max(1, chapter.voiceScript.length);
  const captionSentenceIndex = Math.min(sentenceCount - 1, Math.floor(clamped * sentenceCount));

  // Beat-locked camera progression: camera arrives with each spoken sentence and never outruns narration
  const beatCeiling = (captionSentenceIndex + 0.85) / sentenceCount;
  const cameraProgress =
    clamped < 0.14 ? (clamped / 0.14) * 0.12 : Math.min(1, Math.min(clamped, beatCeiling));

  const scenePhase: StoryScenePhase =
    clamped < 0.14 ? 'intro' : clamped >= 0.9 ? 'summary' : 'action';

  return {
    chapterIndex,
    chapterProgress: clamped,
    elapsedInChapterS,
    durationS,
    continuousTick,
    cameraProgress,
    captionSentenceIndex,
    scenePhase,
    isComplete: clamped >= 1
  };
}

export function advanceStoryClockProgress(
  currentProgress: number,
  deltaSeconds: number,
  speed: number,
  durationS: number
): { readonly nextProgress: number; readonly completed: boolean } {
  const safeDuration = Math.max(1, durationS);
  const next = currentProgress + (deltaSeconds * speed) / safeDuration;
  return {
    nextProgress: Math.min(1, Math.max(0, next)),
    completed: next >= 1
  };
}

/**
 * Maps a live TTS utterance character offset to the exact spoken sentence index,
 * falling back to the StoryClock sentence index when TTS boundary events are inactive.
 */
export function resolveSpokenSentenceIndex(
  sentences: readonly string[],
  charIndex: number | null,
  fallbackIndex: number
): number {
  if (sentences.length === 0) return 0;
  if (charIndex === null || charIndex < 0) {
    return Math.max(0, Math.min(sentences.length - 1, fallbackIndex));
  }
  let cursor = 0;
  for (let i = 0; i < sentences.length; i++) {
    const len = sentences[i]!.length + 1; // +1 for joining space
    if (charIndex < cursor + len) {
      return i;
    }
    cursor += len;
  }
  return sentences.length - 1;
}
