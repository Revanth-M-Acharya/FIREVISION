import type { NarrationPlaybackRequest, VoiceProviderAdapter, VoiceProviderId } from './types';

/**
 * Provider-agnostic Narration Engine orchestrating interchangeable voice backends
 * (OpenAI, ElevenLabs, Azure, Google, Browser, Offline) with automatic fallback
 * and zero provider leakage into Story Director UI.
 */
export class NarrationEngine {
  private readonly providers = new Map<VoiceProviderId, VoiceProviderAdapter>();
  private activeProvider: VoiceProviderAdapter | null = null;
  private lastLatencyMs = 0;

  registerProvider(adapter: VoiceProviderAdapter): void {
    this.providers.set(adapter.id, adapter);
  }

  getProviders(): readonly VoiceProviderAdapter[] {
    return [...this.providers.values()].sort((a, b) => a.priority - b.priority);
  }

  getActiveProviderId(): VoiceProviderId | null {
    return this.activeProvider?.id ?? null;
  }

  getLastLatencyMs(): number {
    return this.lastLatencyMs;
  }

  private resolveCandidates(preferred?: VoiceProviderId): readonly VoiceProviderAdapter[] {
    const ordered = this.getProviders().filter((p) => p.isAvailable());
    if (!preferred) return ordered;
    const preferredAdapter = ordered.find((p) => p.id === preferred);
    if (!preferredAdapter) return ordered;
    return [preferredAdapter, ...ordered.filter((p) => p.id !== preferred)];
  }

  async warmUp(preferred?: VoiceProviderId): Promise<void> {
    const candidates = this.resolveCandidates(preferred);
    const first = candidates[0];
    if (first) {
      await first.warmUp().catch(() => undefined);
    }
  }

  async speak(request: NarrationPlaybackRequest): Promise<VoiceProviderId | null> {
    this.stop();
    const candidates = this.resolveCandidates(request.preferredProvider);
    for (let i = 0; i < candidates.length; i++) {
      const candidate = candidates[i]!;
      const wrappedRequest: NarrationPlaybackRequest = {
        ...request,
        callbacks: {
          ...request.callbacks,
          onLatencyMs: (ms, provider) => {
            this.lastLatencyMs = ms;
            request.callbacks?.onLatencyMs?.(ms, provider);
          }
        }
      };
      const started = await candidate.speakSequence(wrappedRequest);
      if (started) {
        this.activeProvider = candidate;
        return candidate.id;
      }
      const next = candidates[i + 1];
      if (next) {
        request.callbacks?.onProviderFallback?.(candidate.id, next.id, 'Provider unavailable');
      }
    }
    this.activeProvider = null;
    request.callbacks?.onEnd?.();
    return null;
  }

  pause(): void {
    this.activeProvider?.pause();
  }

  resume(): void {
    this.activeProvider?.resume();
  }

  stop(): void {
    if (this.activeProvider) {
      this.activeProvider.stop();
      this.activeProvider = null;
    } else {
      for (const provider of this.providers.values()) {
        provider.stop();
      }
    }
  }
}
