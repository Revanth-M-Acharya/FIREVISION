/**
 * Browser Web Speech API (TTS) wrapper with graceful fallback when speechSynthesis
 * is unavailable (e.g. headless test runners or environments without TTS voices).
 */

export function isTtsAvailable(): boolean {
  return (
    typeof window !== 'undefined' &&
    'speechSynthesis' in window &&
    typeof window.SpeechSynthesisUtterance === 'function'
  );
}

export function speakNarration(text: string, rate = 1.0): void {
  if (!isTtsAvailable() || !text.trim()) return;
  try {
    window.speechSynthesis.cancel();
    const utterance = new window.SpeechSynthesisUtterance(text);
    utterance.rate = Math.max(0.7, Math.min(1.5, rate));
    utterance.pitch = 0.96;
    utterance.volume = 0.9;
    window.speechSynthesis.speak(utterance);
  } catch {
    // Graceful no-op fallback when browser blocks autoplay audio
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
