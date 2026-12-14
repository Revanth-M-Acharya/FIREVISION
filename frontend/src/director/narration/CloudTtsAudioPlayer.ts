import type { NarrationPlaybackRequest, VoiceProviderId } from './types';

export type SynthesizeSentenceFn = (
  sentence: string,
  rate: number,
  signal: AbortSignal
) => Promise<Blob | null>;

const MAX_CACHE_ENTRIES = 64;

/**
 * Shared cloud-TTS audio player supporting LRU blob caching, abortable streaming/fetch,
 * sentence-by-sentence playback, pause/resume/cancel, latency telemetry, and word-boundary estimation.
 */
export class CloudTtsAudioPlayer {
  private readonly cache = new Map<string, string>();
  private activeAudio: HTMLAudioElement | null = null;
  private abortController: AbortController | null = null;
  private boundaryTimer: number | null = null;
  private token = 0;

  constructor(private readonly providerId: VoiceProviderId) {}

  private clearBoundaryTimer(): void {
    if (this.boundaryTimer !== null && typeof window !== 'undefined') {
      window.clearInterval(this.boundaryTimer);
      this.boundaryTimer = null;
    }
  }

  private putCachedUrl(key: string, blob: Blob): string {
    if (this.cache.size >= MAX_CACHE_ENTRIES) {
      const oldestKey = this.cache.keys().next().value;
      if (oldestKey !== undefined) {
        const oldUrl = this.cache.get(oldestKey);
        if (oldUrl) URL.revokeObjectURL(oldUrl);
        this.cache.delete(oldestKey);
      }
    }
    const url = URL.createObjectURL(blob);
    this.cache.set(key, url);
    return url;
  }

  async playSequence(
    request: NarrationPlaybackRequest,
    modelKey: string,
    synthesize: SynthesizeSentenceFn
  ): Promise<boolean> {
    if (typeof Audio === 'undefined' || request.sentences.length === 0) {
      return false;
    }

    this.stop();
    const myToken = ++this.token;
    this.abortController = new AbortController();
    const signal = this.abortController.signal;

    const sentenceOffsets: number[] = [];
    let offset = 0;
    for (const s of request.sentences) {
      sentenceOffsets.push(offset);
      offset += s.length + 1;
    }

    const t0 = typeof performance !== 'undefined' ? performance.now() : Date.now();
    let started = false;

    for (let i = 0; i < request.sentences.length; i++) {
      if (myToken !== this.token || signal.aborted) return started;
      const sentence = request.sentences[i]!.trim();
      if (!sentence) continue;

      const cacheKey = `${this.providerId}:${modelKey}:${request.tone ?? 'calm'}:${request.rate.toFixed(2)}:${sentence}`;
      let audioUrl = this.cache.get(cacheKey);
      if (!audioUrl) {
        let blob: Blob | null = null;
        try {
          blob = await synthesize(sentence, request.rate, signal);
        } catch {
          blob = null;
        }
        if (!blob || myToken !== this.token || signal.aborted) {
          return started;
        }
        audioUrl = this.putCachedUrl(cacheKey, blob);
      }

      const played = await this.playClip(
        audioUrl,
        sentence,
        sentenceOffsets[i] ?? 0,
        i,
        myToken,
        request,
        () => {
          if (!started) {
            started = true;
            const t1 = typeof performance !== 'undefined' ? performance.now() : Date.now();
            request.callbacks?.onLatencyMs?.(Math.max(0, Math.round(t1 - t0)), this.providerId);
            request.callbacks?.onStart?.();
          }
        }
      );
      if (!played) {
        return started;
      }
    }

    if (myToken === this.token && started) {
      request.callbacks?.onEnd?.();
    }
    return started;
  }

  private playClip(
    url: string,
    sentence: string,
    baseOffset: number,
    sentenceIndex: number,
    myToken: number,
    request: NarrationPlaybackRequest,
    onFirstPlay: () => void
  ): Promise<boolean> {
    return new Promise((resolve) => {
      if (myToken !== this.token) {
        resolve(false);
        return;
      }
      const audio = new Audio(url);
      this.activeAudio = audio;
      audio.playbackRate = Math.max(0.85, Math.min(1.6, request.rate * 0.85));

      const cleanup = () => {
        this.clearBoundaryTimer();
        if (this.activeAudio === audio) {
          this.activeAudio = null;
        }
      };

      audio.onplay = () => {
        if (myToken !== this.token) return;
        onFirstPlay();
        request.callbacks?.onSentenceStart?.(sentenceIndex);
        request.callbacks?.onBoundary?.(baseOffset);
        this.clearBoundaryTimer();
        this.boundaryTimer = window.setInterval(() => {
          if (myToken !== this.token || !audio.duration || audio.paused) return;
          const ratio = Math.min(1, audio.currentTime / audio.duration);
          request.callbacks?.onBoundary?.(baseOffset + Math.floor(ratio * sentence.length));
        }, 90);
      };

      audio.onended = () => {
        cleanup();
        resolve(myToken === this.token);
      };

      audio.onerror = () => {
        cleanup();
        resolve(false);
      };

      void audio.play().catch(() => {
        cleanup();
        resolve(false);
      });
    });
  }

  pause(): void {
    this.activeAudio?.pause();
  }

  resume(): void {
    if (this.activeAudio && this.activeAudio.paused) {
      void this.activeAudio.play().catch(() => undefined);
    }
  }

  stop(): void {
    this.token += 1;
    this.clearBoundaryTimer();
    this.abortController?.abort();
    this.abortController = null;
    if (this.activeAudio) {
      this.activeAudio.pause();
      this.activeAudio.currentTime = 0;
      this.activeAudio = null;
    }
  }
}
