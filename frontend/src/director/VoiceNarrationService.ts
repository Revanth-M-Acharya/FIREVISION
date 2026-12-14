/**
 * Browser Web Speech API (TTS) wrapper with lifecycle callbacks and graceful fallback
 * when speechSynthesis is unavailable (e.g. headless test runners).
 */

export interface SpeakNarrationCallbacks {
  readonly onStart?: () => void;
  readonly onEnd?: () => void;
  readonly onBoundary?: (charIndex: number) => void;
}

export function isTtsAvailable(): boolean {
  return (
    typeof window !== 'undefined' &&
    'speechSynthesis' in window &&
    typeof window.SpeechSynthesisUtterance === 'function'
  );
}

export function speakNarration(
  text: string,
  rate = 1.0,
  callbacks?: SpeakNarrationCallbacks
): void {
  if (!isTtsAvailable() || !text.trim()) {
    callbacks?.onEnd?.();
    return;
  }
  try {
    window.speechSynthesis.cancel();
    const utterance = new window.SpeechSynthesisUtterance(text);
    utterance.rate = Math.max(0.7, Math.min(1.5, rate));
    utterance.pitch = 0.96;
    utterance.volume = 0.9;
    utterance.onstart = () => callbacks?.onStart?.();
    utterance.onend = () => callbacks?.onEnd?.();
    utterance.onerror = () => callbacks?.onEnd?.();
    utterance.onboundary = (ev) => {
      if (typeof ev.charIndex === 'number') {
        callbacks?.onBoundary?.(ev.charIndex);
      }
    };
    window.speechSynthesis.speak(utterance);
  } catch {
    callbacks?.onEnd?.();
  }
}

export function pauseNarration(): void {
  if (!isTtsAvailable()) return;
  try {
    window.speechSynthesis.pause();
  } catch {
    // No-op
  }
}

export function resumeNarration(): void {
  if (!isTtsAvailable()) return;
  try {
    window.speechSynthesis.resume();
  } catch {
    // No-op
  }
}

export function stopNarration(): void {
  if (!isTtsAvailable()) return;
  try {
    window.speechSynthesis.cancel();
  } catch {
    // No-op
  }
}
