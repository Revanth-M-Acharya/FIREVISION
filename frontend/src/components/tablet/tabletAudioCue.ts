export type TabletUiSoundKind =
  | 'click'
  | 'command'
  | 'warning'
  | 'radio'
  | 'complete'
  | 'keyBeep'
  | 'relayClick'
  | 'powerOn'
  | 'bootHum'
  | 'cameraFocus'
  | 'floorChanged'
  | 'missionPause'
  | 'missionResume'
  | 'mapSync'
  | 'routeUpdate';

let sharedUiAudioCtx: AudioContext | null = null;

function getSharedUiAudioContext(): AudioContext | null {
  if (typeof window === 'undefined') return null;
  const AudioCtx =
    window.AudioContext ??
    (window as unknown as { webkitAudioContext?: typeof AudioContext }).webkitAudioContext;
  if (!AudioCtx) return null;
  try {
    if (!sharedUiAudioCtx || sharedUiAudioCtx.state === 'closed') {
      sharedUiAudioCtx = new AudioCtx();
    }
    if (sharedUiAudioCtx.state === 'suspended' && typeof sharedUiAudioCtx.resume === 'function') {
      void sharedUiAudioCtx.resume().catch(() => {});
    }
    return sharedUiAudioCtx;
  } catch {
    return null;
  }
}

/**
 * Plays subtle, low-gain UI feedback chimes via a shared Web Audio Context.
 * Zero per-click AudioContext allocation and degrades cleanly in headless/test DOMs.
 */
export function playTabletUiCue(kind: TabletUiSoundKind, enabled: boolean): void {
  if (!enabled) return;
  const ctx = getSharedUiAudioContext();
  if (!ctx) return;

  try {
    const osc = ctx.createOscillator();
    const gain = ctx.createGain();
    osc.connect(gain);
    gain.connect(ctx.destination);

    const now = ctx.currentTime;
    const config: Record<
      TabletUiSoundKind,
      { freq: number; dur: number; type: OscillatorType; peakGain: number }
    > = {
      click: { freq: 680, dur: 0.032, type: 'sine', peakGain: 0.02 },
      command: { freq: 880, dur: 0.068, type: 'triangle', peakGain: 0.025 },
      warning: { freq: 420, dur: 0.11, type: 'sawtooth', peakGain: 0.022 },
      radio: { freq: 1020, dur: 0.045, type: 'sine', peakGain: 0.022 },
      complete: { freq: 760, dur: 0.12, type: 'sine', peakGain: 0.028 },
      keyBeep: { freq: 1180, dur: 0.018, type: 'square', peakGain: 0.008 },
      relayClick: { freq: 240, dur: 0.026, type: 'triangle', peakGain: 0.018 },
      powerOn: { freq: 520, dur: 0.16, type: 'sine', peakGain: 0.022 },
      bootHum: { freq: 110, dur: 0.25, type: 'sine', peakGain: 0.014 },
      cameraFocus: { freq: 740, dur: 0.04, type: 'sine', peakGain: 0.016 },
      floorChanged: { freq: 620, dur: 0.035, type: 'triangle', peakGain: 0.016 },
      missionPause: { freq: 460, dur: 0.06, type: 'sine', peakGain: 0.02 },
      missionResume: { freq: 660, dur: 0.06, type: 'sine', peakGain: 0.02 },
      mapSync: { freq: 820, dur: 0.05, type: 'sine', peakGain: 0.016 },
      routeUpdate: { freq: 940, dur: 0.06, type: 'triangle', peakGain: 0.02 }
    };

    const { freq, dur, type, peakGain } = config[kind];
    osc.type = type;
    osc.frequency.setValueAtTime(freq, now);
    gain.gain.setValueAtTime(peakGain, now);
    gain.gain.exponentialRampToValueAtTime(0.0001, now + dur);

    osc.onended = () => {
      try {
        osc.disconnect();
        gain.disconnect();
      } catch {
        // Ignore already disconnected nodes
      }
    };
    osc.start(now);
    osc.stop(now + dur + 0.01);
  } catch {
    // Graceful no-op when audio hardware is blocked
  }
}
