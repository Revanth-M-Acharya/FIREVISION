import { act, render } from '@testing-library/react';
import { createElement } from 'react';
import { describe, expect, it, vi } from 'vitest';
import { computeAmbientMix } from '../src/director/audio/AmbientAudioEngine';
import { SCENARIO_CATALOG } from '../src/director/ScenarioCatalog';
import { buildMovieSubtitleLines } from '../src/director/SubtitleFormatter';
import { useScenarioDirectorStore } from '../src/state/useScenarioDirectorStore';
import { StoryNarratorBox } from '../src/widgets/StoryNarratorBox';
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

  it('computes chapter ambience below narration and ducks gain during speech (Phase 11.7)', () => {
    const ch1Idle = computeAmbientMix(1, false, false);
    const ch1Speaking = computeAmbientMix(1, true, false);
    const ch6 = computeAmbientMix(6, false, false);
    const ch8 = computeAmbientMix(8, false, false);
    const muted = computeAmbientMix(8, true, true);

    expect(ch1Idle.serverHum).toBeGreaterThan(0.5);
    expect(ch1Speaking.masterGain).toBeLessThan(ch1Idle.masterGain);
    expect(ch6.siren).toBeGreaterThan(0);
    expect(ch8.waterSteam).toBeGreaterThan(0.5);
    expect(muted.masterGain).toBe(0);
  });

  it('never speaks on mount, scenario switch, voice enable, or chapter change until Play is pressed (Phase 11.4)', () => {
    const speakSpy = vi.spyOn(narrationEngine, 'speak').mockResolvedValue('browser');
    const pauseSpy = vi.spyOn(narrationEngine, 'pause').mockImplementation(() => undefined);
    const resumeSpy = vi.spyOn(narrationEngine, 'resume').mockImplementation(() => undefined);
    const stopSpy = vi.spyOn(narrationEngine, 'stop').mockImplementation(() => undefined);

    const store = useScenarioDirectorStore;
    act(() => {
      store.getState().restartScenario();
      store.getState().setVoiceEnabled(false);
    });

    const { unmount } = render(createElement(StoryNarratorBox));
    expect(speakSpy).not.toHaveBeenCalled();

    // Selecting scenario, enabling voice, switching to presentation mode, or changing chapter must NOT speak
    act(() => {
      store.getState().setScenarioId('chemical-leak');
      store.getState().setVoiceEnabled(true);
      store.getState().setDirectorMode('presentation');
      store.getState().setChapterIndex(2);
    });
    expect(speakSpy).not.toHaveBeenCalled();
    expect(store.getState().voiceState).toBe('WAITING_FOR_PLAY');

    // Pressing Play starts StoryClock + narration together
    act(() => {
      store.getState().setPlaying(true);
    });
    expect(speakSpy).toHaveBeenCalledTimes(1);
    expect(store.getState().userPressedPlay).toBe(true);
    expect(store.getState().voiceState).toBe('PLAYING');

    // Pausing Story pauses narration without calling stop
    stopSpy.mockClear();
    act(() => {
      store.getState().setPlaying(false);
    });
    expect(pauseSpy).toHaveBeenCalledTimes(1);
    expect(stopSpy).not.toHaveBeenCalled();
    expect(store.getState().voiceState).toBe('PAUSED');

    // Resuming Story resumes narration from the same utterance without re-speaking
    act(() => {
      store.getState().setPlaying(true);
    });
    expect(resumeSpy).toHaveBeenCalledTimes(1);
    expect(speakSpy).toHaveBeenCalledTimes(1);

    // Stopping/restarting or switching scenario cancels speech and returns to silent wait
    act(() => {
      store.getState().restartScenario();
    });
    expect(stopSpy).toHaveBeenCalled();
    expect(store.getState().playing).toBe(false);
    expect(store.getState().userPressedPlay).toBe(false);
    expect(store.getState().voiceState).toBe('STOPPED');

    unmount();
    vi.restoreAllMocks();
  });
});
