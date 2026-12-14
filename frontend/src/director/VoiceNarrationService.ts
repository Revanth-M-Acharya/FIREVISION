/**
 * Browser Web Speech API (TTS) wrapper with natural human voice ranking,
 * pronunciation normalization, sentence-by-sentence cadence, and cancellation safety.
 */

export interface SpeakNarrationCallbacks {
  readonly onStart?: () => void;
  readonly onEnd?: () => void;
  readonly onBoundary?: (charIndex: number) => void;
  readonly onSentenceStart?: (sentenceIndex: number) => void;
  readonly pitch?: number;
  readonly pauseGapMs?: number;
}

let activeSequenceToken = 0;
let interSentenceTimer: number | null = null;

export function isTtsAvailable(): boolean {
  return (
    typeof window !== 'undefined' &&
    'speechSynthesis' in window &&
    typeof window.SpeechSynthesisUtterance === 'function'
  );
}

const AVOID_VOICE_PATTERNS = [
  'albert',
  'bad news',
  'bahh',
  'bells',
  'boing',
  'bubbles',
  'cellos',
  'fred',
  'good news',
  'jester',
  'organ',
  'trinoids',
  'whisper',
  'zarvox'
];

/**
 * Selects the most natural, human-sounding English voice available in the browser.
 */
export function selectBestHumanVoice(
  voices: readonly SpeechSynthesisVoice[]
): SpeechSynthesisVoice | null {
  if (voices.length === 0) return null;

  let bestVoice: SpeechSynthesisVoice | null = null;
  let bestScore = -Infinity;

  for (const voice of voices) {
    const lang = voice.lang.toLowerCase();
    if (!lang.startsWith('en')) continue;

    const name = voice.name.toLowerCase();
    let score = 0;

    if (AVOID_VOICE_PATTERNS.some((bad) => name.includes(bad))) {
      score -= 120;
    }
    if (name.includes('natural') || name.includes('neural')) score += 60;
    if (name.includes('enhanced') || name.includes('premium') || name.includes('siri')) score += 45;
    if (name.includes('google us english') || name.includes('google uk english')) score += 35;
    if (
      name.includes('aria') ||
      name.includes('guy') ||
      name.includes('jenny') ||
      name.includes('ava') ||
      name.includes('allison') ||
      name.includes('samantha') ||
      name.includes('daniel') ||
      name.includes('alex')
    ) {
      score += 25;
    }
    if (lang === 'en-us' || lang === 'en-gb') score += 12;
    if (!voice.localService) score += 8;

    if (score > bestScore) {
      bestScore = score;
      bestVoice = voice;
    }
  }

  return bestVoice;
}

/**
 * Normalizes technical acronyms, unit abbreviations, and punctuation for natural
 * human-like TTS pronunciation without altering the displayed UI captions.
 */
export function formatTextForHumanSpeech(text: string): string {
  return text
    .replace(/\bQNX\b/g, 'Q-N-X')
    .replace(/\bHVAC\b/g, 'H-vac')
    .replace(/\bSCBA\b/g, 'S-C-B-A')
    .replace(/\bBMS\b/g, 'B-M-S')
    .replace(/\bAGV\b/g, 'A-G-V')
    .replace(/\bSOP\b/g, 'S-O-P')
    .replace(/\bAMC-01\b/g, 'A-M-C zero one')
    .replace(/\bFD-12\b/g, 'F-D twelve')
    .replace(/(\d+)\s*°C\b/g, '$1 degrees Celsius')
    .replace(/(\d+)\s*ms\b/g, '$1 milliseconds')
    .replace(/(\d+)\s*Hz\b/g, '$1 hertz')
    .replace(/\s*—\s*/g, ', ')
    .replace(/;\s*/g, ', ');
}

function clearPendingTimer(): void {
  if (interSentenceTimer !== null && typeof window !== 'undefined') {
    window.clearTimeout(interSentenceTimer);
    interSentenceTimer = null;
  }
}

/**
 * Speaks an ordered list of sentences one by one with natural human breath pauses
 * and deterministic per-sentence synchronization callbacks.
 */
export function speakSentenceSequence(
  sentences: readonly string[],
  rate = 1.0,
  callbacks?: SpeakNarrationCallbacks
): void {
  if (!isTtsAvailable() || sentences.length === 0) {
    callbacks?.onEnd?.();
    return;
  }

  const token = ++activeSequenceToken;
  clearPendingTimer();

  try {
    window.speechSynthesis.cancel();
  } catch {
    // Ignore cancel errors
  }

  const clampedRate = Math.max(0.75, Math.min(1.65, rate * 0.96));
  const targetPitch = Math.max(0.9, Math.min(1.1, callbacks?.pitch ?? 1.0));
  const basePause = callbacks?.pauseGapMs ?? 260;
  const breathPauseMs = Math.round(basePause / Math.max(0.75, Math.min(1.5, rate)));
  const sentenceOffsets: number[] = [];
  let offset = 0;
  for (const s of sentences) {
    sentenceOffsets.push(offset);
    offset += s.length + 1;
  }

  const voices = window.speechSynthesis.getVoices();
  const preferredVoice = selectBestHumanVoice(voices);
  let started = false;

  const speakIndex = (idx: number) => {
    if (token !== activeSequenceToken) return;
    if (idx >= sentences.length) {
      callbacks?.onEnd?.();
      return;
    }

    const raw = sentences[idx] ?? '';
    if (!raw.trim()) {
      speakIndex(idx + 1);
      return;
    }

    try {
      const utterance = new window.SpeechSynthesisUtterance(formatTextForHumanSpeech(raw));
      if (preferredVoice) {
        utterance.voice = preferredVoice;
      }
      utterance.lang = preferredVoice?.lang || 'en-US';
      utterance.rate = clampedRate;
      utterance.pitch = targetPitch;
      utterance.volume = 0.94;

      utterance.onstart = () => {
        if (token !== activeSequenceToken) return;
        if (!started) {
          started = true;
          callbacks?.onStart?.();
        }
        callbacks?.onSentenceStart?.(idx);
        callbacks?.onBoundary?.(sentenceOffsets[idx] ?? 0);
      };

      utterance.onboundary = (ev) => {
        if (token !== activeSequenceToken) return;
        if (typeof ev.charIndex === 'number') {
          callbacks?.onBoundary?.((sentenceOffsets[idx] ?? 0) + ev.charIndex);
        }
      };

      utterance.onend = () => {
        if (token !== activeSequenceToken) return;
        if (idx + 1 >= sentences.length) {
          callbacks?.onEnd?.();
          return;
        }
        clearPendingTimer();
        interSentenceTimer = window.setTimeout(() => {
          speakIndex(idx + 1);
        }, breathPauseMs);
      };

      utterance.onerror = () => {
        if (token !== activeSequenceToken) return;
        callbacks?.onEnd?.();
      };

      window.speechSynthesis.speak(utterance);
    } catch {
      if (token === activeSequenceToken) {
        callbacks?.onEnd?.();
      }
    }
  };

  speakIndex(0);
}

export function speakNarration(
  text: string,
  rate = 1.0,
  callbacks?: SpeakNarrationCallbacks
): void {
  const sentences = text
    .split(/(?<=[.!?])\s+/)
    .map((s) => s.trim())
    .filter(Boolean);
  speakSentenceSequence(sentences.length > 0 ? sentences : [text], rate, callbacks);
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
  activeSequenceToken += 1;
  clearPendingTimer();
  if (!isTtsAvailable()) return;
  try {
    window.speechSynthesis.cancel();
  } catch {
    // No-op
  }
}
