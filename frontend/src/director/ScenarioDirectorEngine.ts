import type { CameraShot, ScenarioChapter } from './ScenarioCatalog';

/**
 * Quintic smootherstep (6t^5 - 15t^4 + 10t^3) for zero-jerk ease-in anticipation
 * and zero-snap ease-out settle across chapter camera trajectories.
 */
export function easeInOutCubic(t: number): number {
  const x = Math.max(0, Math.min(1, t));
  return x * x * x * (x * (x * 6 - 15) + 10);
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

export function computeContinuousTickForChapter(
  chapter: ScenarioChapter,
  progress: number
): number {
  const u = Math.max(0, Math.min(1, progress));
  return chapter.tickStart + (chapter.tickEnd - chapter.tickStart) * u;
}
