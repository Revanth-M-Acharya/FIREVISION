export type TabletUiSoundKind =
  | 'click'
  | 'command'
  | 'warning'
  | 'radio'
  | 'complete'
  | 'keyBeep'
  | 'relayClick'
  | 'powerOn'
  | 'bootHum';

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
    const config: Record<
      TabletUiSoundKind,
      { freq: number; dur: number; type: OscillatorType; peakGain: number }
    > = {
      click: { freq: 680, dur: 0.035, type: 'sine', peakGain: 0.025 },
      command: { freq: 880, dur: 0.07, type: 'triangle', peakGain: 0.03 },
      warning: { freq: 420, dur: 0.11, type: 'sawtooth', peakGain: 0.022 },
      radio: { freq: 1020, dur: 0.05, type: 'sine', peakGain: 0.025 },
      complete: { freq: 760, dur: 0.12, type: 'sine', peakGain: 0.03 },
      keyBeep: { freq: 1180, dur: 0.02, type: 'square', peakGain: 0.008 },
      relayClick: { freq: 240, dur: 0.028, type: 'triangle', peakGain: 0.02 },
      powerOn: { freq: 520, dur: 0.18, type: 'sine', peakGain: 0.025 },
      bootHum: { freq: 110, dur: 0.28, type: 'sine', peakGain: 0.015 }
    };

    const { freq, dur, type, peakGain } = config[kind];
    osc.type = type;
    osc.frequency.setValueAtTime(freq, now);
    gain.gain.setValueAtTime(peakGain, now);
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
