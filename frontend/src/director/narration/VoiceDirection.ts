import type { NarrationTone } from './types';

export interface VoiceDirectionProfile {
  readonly tone: NarrationTone;
  readonly rateMultiplier: number;
  readonly pitch: number;
  readonly pauseGapMs: number;
}

/**
 * Resolves dramatic vocal direction per chapter arc so opening, escalation,
 * rescue relief, and recovery convey natural human urgency and reflective silence.
 */
export function resolveVoiceDirection(chapterIndex1Based: number): VoiceDirectionProfile {
  if (chapterIndex1Based <= 1) {
    return { tone: 'calm', rateMultiplier: 0.94, pitch: 1.0, pauseGapMs: 360 };
  }
  if (chapterIndex1Based <= 3) {
    return { tone: 'alert', rateMultiplier: 1.02, pitch: 1.02, pauseGapMs: 280 };
  }
  if (chapterIndex1Based <= 8) {
    return { tone: 'critical', rateMultiplier: 1.08, pitch: 1.04, pauseGapMs: 240 };
  }
  if (chapterIndex1Based === 9) {
    return { tone: 'relief', rateMultiplier: 0.97, pitch: 0.99, pauseGapMs: 380 };
  }
  return { tone: 'recovery', rateMultiplier: 0.93, pitch: 0.98, pauseGapMs: 420 };
}
