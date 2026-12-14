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

export interface SentenceWindow {
  readonly index: number;
  readonly start: number;
  readonly end: number;
}

/**
 * Computes proportional progress windows [start, end] for each sentence in a chapter
 * based on spoken length + inter-sentence breath weight.
 */
export function computeSentenceWindows(sentences: readonly string[]): readonly SentenceWindow[] {
  if (sentences.length === 0) {
    return [{ index: 0, start: 0, end: 1 }];
  }
  const weights = sentences.map((s) => Math.max(12, s.trim().length) + 16);
  const total = weights.reduce((sum, w) => sum + w, 0);
  let cursor = 0;
  return weights.map((w, index) => {
    const start = cursor;
    const end = index === weights.length - 1 ? 1 : Math.min(1, cursor + w / total);
    cursor = end;
    return { index, start, end };
  });
}

/**
 * Reconciles StoryClock progress with the active spoken TTS sentence so that
 * camera, captions, and progress never outrun or lag behind live narration.
 */
export function reconcileProgressWithVoice(
  currentProgress: number,
  nextProgress: number,
  sentences: readonly string[],
  activeVoiceSentenceIndex: number | null,
  voiceSpeaking: boolean
): number {
  if (!voiceSpeaking || activeVoiceSentenceIndex === null || sentences.length === 0) {
    return nextProgress;
  }
  const windows = computeSentenceWindows(sentences);
  const idx = Math.max(0, Math.min(windows.length - 1, activeVoiceSentenceIndex));
  const win = windows[idx]!;
  // If voice has moved to the next sentence early, smoothly catch up to its window start
  if (nextProgress < win.start) {
    const catchUp = currentProgress + (win.start - currentProgress) * 0.35;
    return Math.min(win.start, Math.max(nextProgress, catchUp));
  }
  // Never outrun the end of the currently spoken sentence while TTS is still speaking it
  const ceiling = idx === windows.length - 1 ? 0.985 : Math.max(win.start, win.end - 0.005);
  return Math.min(nextProgress, ceiling);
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

  const windows = computeSentenceWindows(chapter.voiceScript);
  const sentenceCount = Math.max(1, windows.length);
  const matchedWin =
    windows.find((w, idx) => clamped < w.end || idx === windows.length - 1) ?? windows[0]!;
  const captionSentenceIndex = matchedWin.index;

  // Beat-locked camera progression: camera arrives with each spoken sentence and never outruns narration
  const beatCeiling = Math.min(matchedWin.end, (captionSentenceIndex + 0.85) / sentenceCount);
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

/**
 * Computes authoritative total elapsed mission seconds and total scenario duration
 * strictly from StoryClock chapter durations and current progress.
 */
export function computeScenarioElapsedSeconds(
  chapters: readonly ScenarioChapter[],
  chapterIndex: number,
  chapterProgress: number
): { readonly elapsedS: number; readonly totalDurationS: number } {
  const clampedIdx = Math.max(0, Math.min(chapters.length - 1, chapterIndex));
  const clampedProgress = Math.max(0, Math.min(1, chapterProgress));
  let totalDurationS = 0;
  let elapsedS = 0;

  for (let i = 0; i < chapters.length; i++) {
    const dur = Math.max(1, chapters[i]!.estimatedDurationS);
    totalDurationS += dur;
    if (i < clampedIdx) {
      elapsedS += dur;
    } else if (i === clampedIdx) {
      elapsedS += dur * clampedProgress;
    }
  }

  return {
    elapsedS: Math.floor(elapsedS),
    totalDurationS
  };
}
