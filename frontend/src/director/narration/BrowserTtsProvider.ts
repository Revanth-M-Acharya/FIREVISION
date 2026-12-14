import {
  isTtsAvailable,
  pauseNarration,
  resumeNarration,
  speakSentenceSequence,
  stopNarration
} from '../VoiceNarrationService';
import type { NarrationPlaybackRequest, VoiceProviderAdapter } from './types';

export class BrowserTtsProvider implements VoiceProviderAdapter {
  readonly id = 'browser' as const;
  readonly label = 'Browser Neural/System TTS';
  readonly priority = 50;

  isAvailable(): boolean {
    return isTtsAvailable();
  }

  async warmUp(): Promise<void> {
    if (isTtsAvailable()) {
      window.speechSynthesis.getVoices();
    }
  }

  async speakSequence(request: NarrationPlaybackRequest): Promise<boolean> {
    if (!this.isAvailable()) {
      return false;
    }
    const t0 = typeof performance !== 'undefined' ? performance.now() : Date.now();
    speakSentenceSequence(request.sentences, request.rate, {
      pitch: request.pitch,
      pauseGapMs: request.pauseGapMs,
      onStart: () => {
        const t1 = typeof performance !== 'undefined' ? performance.now() : Date.now();
        request.callbacks?.onLatencyMs?.(Math.max(0, Math.round(t1 - t0)), this.id);
        request.callbacks?.onStart?.();
      },
      onSentenceStart: request.callbacks?.onSentenceStart,
      onBoundary: request.callbacks?.onBoundary,
      onEnd: request.callbacks?.onEnd
    });
    return true;
  }

  pause(): void {
    pauseNarration();
  }

  resume(): void {
    resumeNarration();
  }

  stop(): void {
    stopNarration();
  }
}
