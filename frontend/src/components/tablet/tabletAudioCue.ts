export type TabletUiSoundKind = 'click' | 'command' | 'warning' | 'radio' | 'complete';

/**
 * Plays subtle, optional low-gain UI feedback chimes via Web Audio API.
 * Strictly isolated from narration speechSynthesis and degrades safely in headless/test DOMs.
 */
export function playTabletUiCue(kind: TabletUiSoundKind, enabled: boolean): void {
  if (!enabled || typeof window === 'undefined') return;
  const AudioCtx =
    window.AudioContext ??
    (window as unknown as { webkitAudioContext?: typeof AudioContext }).webkitAudioContext;
  if (!AudioCtx) return;

  try {
    const ctx = new AudioCtx();
    const osc = ctx.createOscillator();
    const gain = ctx.createGain();
    osc.connect(gain);
    gain.connect(ctx.destination);

    const now = ctx.currentTime;
    const config: Record<TabletUiSoundKind, { freq: number; dur: number; type: OscillatorType }> = {
      click: { freq: 680, dur: 0.035, type: 'sine' },
      command: { freq: 880, dur: 0.07, type: 'triangle' },
      warning: { freq: 420, dur: 0.11, type: 'sawtooth' },
      radio: { freq: 1020, dur: 0.05, type: 'sine' },
      complete: { freq: 760, dur: 0.12, type: 'sine' }
    };

    const { freq, dur, type } = config[kind];
    osc.type = type;
    osc.frequency.setValueAtTime(freq, now);
    gain.gain.setValueAtTime(0.025, now);
    gain.gain.exponentialRampToValueAtTime(0.0001, now + dur);

    osc.start(now);
    osc.stop(now + dur + 0.01);
    window.setTimeout(
      () => {
        void ctx.close().catch(() => {});
      },
      Math.round((dur + 0.05) * 1000)
    );
  } catch {
    // Graceful no-op when audio hardware is blocked
  }
}
