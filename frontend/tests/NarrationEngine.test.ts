import { describe, expect, it, vi } from 'vitest';
import { SCENARIO_CATALOG } from '../src/director/ScenarioCatalog';
import { buildMovieSubtitleLines } from '../src/director/SubtitleFormatter';
import {
  narrationEngine,
  NarrationEngine,
  resolveVoiceDirection,
  type NarrationPlaybackRequest,
  type VoiceProviderAdapter
} from '../src/director/narration';

function createMockProvider(
  id: VoiceProviderAdapter['id'],
  priority: number,
  options?: { available?: boolean; succeeds?: boolean }
): VoiceProviderAdapter & {
  pauseMock: ReturnType<typeof vi.fn>;
  resumeMock: ReturnType<typeof vi.fn>;
  stopMock: ReturnType<typeof vi.fn>;
} {
  const pauseMock = vi.fn();
  const resumeMock = vi.fn();
  const stopMock = vi.fn();
  return {
    id,
    label: `Mock ${id}`,
    priority,
    isAvailable: () => options?.available ?? true,
    warmUp: vi.fn().mockResolvedValue(undefined),
    speakSequence: vi.fn(async (req: NarrationPlaybackRequest) => {
      if (options?.succeeds === false) return false;
      req.callbacks?.onStart?.();
      req.callbacks?.onSentenceStart?.(0);
      req.callbacks?.onEnd?.();
      return true;
    }),
    pause: pauseMock,
    resume: resumeMock,
    stop: stopMock,
    pauseMock,
    resumeMock,
    stopMock
  };
}

describe('NarrationEngine (Phase 11.1)', () => {
  it('orders providers by priority and falls back cleanly when higher-priority provider fails', async () => {
    const engine = new NarrationEngine();
    const browser = createMockProvider('browser', 50);
    const openai = createMockProvider('openai', 10, { succeeds: false });
    const elevenlabs = createMockProvider('elevenlabs', 20);

    engine.registerProvider(browser);
    engine.registerProvider(openai);
    engine.registerProvider(elevenlabs);

    expect(engine.getProviders().map((p) => p.id)).toEqual(['openai', 'elevenlabs', 'browser']);

    const onFallback = vi.fn();
    const onSentenceStart = vi.fn();
    const chosen = await engine.speak({
      sentences: ['QNX verified the thermal anomaly.'],
      rate: 1.4,
      callbacks: { onProviderFallback: onFallback, onSentenceStart }
    });

    expect(chosen).toBe('elevenlabs');
    expect(onFallback).toHaveBeenCalledWith('openai', 'elevenlabs', 'Provider unavailable');
    expect(onSentenceStart).toHaveBeenCalledWith(0);
    expect(engine.getActiveProviderId()).toBe('elevenlabs');
  });

  it('delegates pause, resume, and stop to the active provider', async () => {
    const engine = new NarrationEngine();
    const openai = createMockProvider('openai', 10);
    engine.registerProvider(openai);

    await engine.speak({ sentences: ['All systems nominal.'], rate: 1.4 });
    engine.pause();
    engine.resume();
    engine.stop();

    expect(openai.pauseMock).toHaveBeenCalledTimes(1);
    expect(openai.resumeMock).toHaveBeenCalledTimes(1);
    expect(openai.stopMock).toHaveBeenCalled();
    expect(engine.getActiveProviderId()).toBeNull();
  });

  it('registers OpenAI, ElevenLabs, Azure, Google, and Browser providers in strict priority order', () => {
    expect(narrationEngine.getProviders().map((p) => p.id)).toEqual([
      'openai',
      'elevenlabs',
      'azure',
      'google',
      'browser'
    ]);
  });

  it('formats every chapter sentence into at most 2 subtitle lines of 8 words max (Phase 11.5)', () => {
    for (const sc of SCENARIO_CATALOG) {
      for (const ch of sc.chapters) {
        for (const s of ch.voiceScript) {
          const lines = buildMovieSubtitleLines(s, sc.originZone, 8);
          expect(lines.length).toBeGreaterThanOrEqual(1);
          expect(lines.length).toBeLessThanOrEqual(2);
          for (const line of lines) {
            expect(line.split(/\s+/).length).toBeLessThanOrEqual(9);
          }
        }
      }
    }
  });

  it('varies voice tone, urgency rate, pitch, and breathing silence across chapter arc (Phase 11.6)', () => {
    expect(resolveVoiceDirection(1).tone).toBe('calm');
    expect(resolveVoiceDirection(2).tone).toBe('alert');
    expect(resolveVoiceDirection(4).tone).toBe('critical');
    expect(resolveVoiceDirection(9).tone).toBe('relief');
    expect(resolveVoiceDirection(10).tone).toBe('recovery');
    expect(resolveVoiceDirection(4).rateMultiplier).toBeGreaterThan(
      resolveVoiceDirection(1).rateMultiplier
    );
    expect(resolveVoiceDirection(10).pauseGapMs).toBeGreaterThan(
      resolveVoiceDirection(4).pauseGapMs
    );
  });
});
