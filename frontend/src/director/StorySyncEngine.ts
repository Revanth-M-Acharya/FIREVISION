import {
  computeSuppressionVisualState,
  computeVehicleChoreography,
  type BuildingFootprint,
  type SuppressionVisualState,
  type VehicleChoreography
} from '../three/renderers/EventCinematics';
import type { ScenarioChapter } from './ScenarioCatalog';
import { evaluateDirectedCameraShot, type DirectorShotEvaluation } from './ScenarioDirectorEngine';
import { evaluateStoryClock, type StoryClockFrame } from './StoryClock';
import { buildMovieSubtitleLines } from './SubtitleFormatter';

export interface StorySyncBundle {
  readonly clock: StoryClockFrame;
  readonly effectiveSentenceIndex: number;
  readonly subtitleLines: readonly string[];
  readonly cameraShot: DirectorShotEvaluation;
  readonly vehicles: VehicleChoreography;
  readonly suppression: SuppressionVisualState;
  readonly isolationActive: boolean;
  readonly focusFloorId: number | null;
}

/**
 * Single authoritative visual-story synchronization evaluator (Phase 11.12).
 * Atomically derives timeline, subtitle, camera, vehicles, suppression, and floor isolation
 * from one StoryClock progress value — zero race conditions and zero drift.
 */
export function evaluateStorySyncBundle(
  chapter: ScenarioChapter,
  chapterIndex: number,
  chapterProgress: number,
  footprint: BuildingFootprint,
  originZone: string,
  activeVoiceSentenceIndex: number | null = null,
  voiceSpeaking = false
): StorySyncBundle {
  const clock = evaluateStoryClock(chapter, chapterIndex, chapterProgress);
  const maxSentenceIdx = Math.max(0, chapter.voiceScript.length - 1);
  const effectiveSentenceIndex =
    voiceSpeaking && activeVoiceSentenceIndex !== null
      ? Math.max(0, Math.min(maxSentenceIdx, activeVoiceSentenceIndex))
      : clock.captionSentenceIndex;

  const sentence = chapter.voiceScript[effectiveSentenceIndex] ?? chapter.leftOverlay.objective;
  const subtitleLines = buildMovieSubtitleLines(sentence, originZone, 8);
  const cameraShot = evaluateDirectedCameraShot(chapter, clock.cameraProgress);
  const vehicles = computeVehicleChoreography(clock.continuousTick, footprint);
  const suppression = computeSuppressionVisualState(clock.continuousTick);

  return {
    clock,
    effectiveSentenceIndex,
    subtitleLines,
    cameraShot,
    vehicles,
    suppression,
    isolationActive: chapter.focusFloorId !== null,
    focusFloorId: chapter.focusFloorId
  };
}
