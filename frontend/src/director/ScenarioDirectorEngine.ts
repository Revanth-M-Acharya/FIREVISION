import type { CameraShot, ScenarioChapter } from './ScenarioCatalog';

/**
 * Quintic smootherstep with brief cinematic anticipation at the opening beat
 * and slower settle at chapter completion.
 */
export function easeInOutCubic(t: number): number {
  const x = Math.max(0, Math.min(1, t));
  if (x <= 0 || x >= 1) return x;
  // Subtle opening anticipation (first 6%) before smooth quintic glide
  const anticipated = x < 0.06 ? (x / 0.06) * 0.015 : 0.015 + ((x - 0.06) / 0.94) * 0.985;
  return anticipated * anticipated * anticipated * (anticipated * (anticipated * 6 - 15) + 10);
}

function catmullRomOvershootSafe(
  p0: number,
  p1: number,
  p2: number,
  p3: number,
  t: number
): number {
  const t2 = t * t;
  const t3 = t2 * t;
  const spline =
    0.5 *
    (2 * p1 +
      (-p0 + p2) * t +
      (2 * p0 - 5 * p1 + 4 * p2 - p3) * t2 +
      (-p0 + 3 * p1 - 3 * p2 + p3) * t3);
  const linear = p1 + (p2 - p1) * t;
  // Blend 75% Catmull-Rom + 25% linear chord to eliminate wide-shot overshoot
  return spline * 0.75 + linear * 0.25;
}

export function evaluateChapterCameraSpline(
  chapter: ScenarioChapter,
  progress: number
): CameraShot {
  const shots: readonly CameraShot[] = [
    chapter.cameraShots.opening,
    chapter.cameraShots.main,
    chapter.cameraShots.closeUp,
    chapter.cameraShots.wide,
    chapter.cameraShots.ending
  ];
  const u = easeInOutCubic(progress);
  const segCount = shots.length - 1;
  const scaled = u * segCount;
  const i = Math.min(segCount - 1, Math.floor(scaled));
  const localT = scaled - i;

  const s0 = shots[Math.max(0, i - 1)]!;
  const s1 = shots[i]!;
  const s2 = shots[Math.min(segCount, i + 1)]!;
  const s3 = shots[Math.min(segCount, i + 2)]!;

  return {
    position: [
      catmullRomOvershootSafe(
        s0.position[0],
        s1.position[0],
        s2.position[0],
        s3.position[0],
        localT
      ),
      catmullRomOvershootSafe(
        s0.position[1],
        s1.position[1],
        s2.position[1],
        s3.position[1],
        localT
      ),
      catmullRomOvershootSafe(
        s0.position[2],
        s1.position[2],
        s2.position[2],
        s3.position[2],
        localT
      )
    ],
    target: [
      catmullRomOvershootSafe(s0.target[0], s1.target[0], s2.target[0], s3.target[0], localT),
      catmullRomOvershootSafe(s0.target[1], s1.target[1], s2.target[1], s3.target[1], localT),
      catmullRomOvershootSafe(s0.target[2], s1.target[2], s2.target[2], s3.target[2], localT)
    ]
  };
}

export type DirectorShotType =
  | 'Wide'
  | 'Medium'
  | 'Close-up'
  | 'Tracking'
  | 'Follow'
  | 'Orbit'
  | 'Reveal'
  | 'Push'
  | 'Pull'
  | 'Hold'
  | 'Return';

export interface DirectorShotEvaluation extends CameraShot {
  readonly shotType: DirectorShotType;
  readonly dampingWeight: number;
}

const CHAPTER_SHOT_SEQUENCE: Readonly<Record<number, readonly DirectorShotType[]>> = {
  1: ['Wide', 'Orbit', 'Medium', 'Pull', 'Hold'],
  2: ['Push', 'Medium', 'Close-up', 'Orbit', 'Hold'],
  3: ['Close-up', 'Tracking', 'Push', 'Wide', 'Hold'],
  4: ['Reveal', 'Push', 'Close-up', 'Pull', 'Hold'],
  5: ['Wide', 'Tracking', 'Follow', 'Orbit', 'Hold'],
  6: ['Wide', 'Tracking', 'Close-up', 'Orbit', 'Hold'],
  7: ['Follow', 'Tracking', 'Close-up', 'Reveal', 'Hold'],
  8: ['Medium', 'Push', 'Close-up', 'Orbit', 'Hold'],
  9: ['Close-up', 'Follow', 'Tracking', 'Reveal', 'Hold'],
  10: ['Pull', 'Orbit', 'Wide', 'Return', 'Hold']
};

export function resolveDirectorShotType(
  chapterIndex1Based: number,
  progress: number
): DirectorShotType {
  const seq = CHAPTER_SHOT_SEQUENCE[chapterIndex1Based] ?? CHAPTER_SHOT_SEQUENCE[1]!;
  const u = Math.max(0, Math.min(0.9999, progress));
  const idx = Math.min(seq.length - 1, Math.floor(u * seq.length));
  return seq[idx]!;
}

/**
 * Evaluates a directed camera shot with forward anticipation lead so the camera
 * arrives cleanly before each peak visual action without reacting late.
 */
export function evaluateDirectedCameraShot(
  chapter: ScenarioChapter,
  progress: number
): DirectorShotEvaluation {
  const clamped = Math.max(0, Math.min(1, progress));
  const anticipated = clamped > 0.04 && clamped < 0.92 ? Math.min(1, clamped + 0.045) : clamped;
  const baseShot = evaluateChapterCameraSpline(chapter, anticipated);
  const shotType = resolveDirectorShotType(chapter.index, clamped);
  const dampingWeight =
    shotType === 'Hold' ? 0.22 : shotType === 'Tracking' || shotType === 'Follow' ? 0.36 : 0.3;

  return {
    ...baseShot,
    shotType,
    dampingWeight
  };
}

export function computeContinuousTickForChapter(
  chapter: ScenarioChapter,
  progress: number
): number {
  const u = Math.max(0, Math.min(1, progress));
  return chapter.tickStart + (chapter.tickEnd - chapter.tickStart) * u;
}
