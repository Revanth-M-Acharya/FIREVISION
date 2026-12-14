import { useEffect, useState } from 'react';
import { AnimatePresence, motion } from 'framer-motion';
import { getScenarioById } from '../director/ScenarioCatalog';
import { evaluateStoryClock, resolveSpokenSentenceIndex } from '../director/StoryClock';
import { narrationEngine } from '../director/narration';
import { useScenarioDirectorStore } from '../state/useScenarioDirectorStore';

const KEYWORD_PATTERN =
  /\b(QNX|Smoke|Thermal|Fire|Lithium|Isolation|Isolated|Evacuation|Rerouted|Rescue|Rescued|Suppressed|Verified|Confirmed|Blocked|Safe|Hazard|Telemetry)\b/gi;

/**
 * Condenses a full spoken sentence into 1–2 concise Hollywood subtitle lines (~65% shorter)
 * without altering the underlying Story Chapter voiceScript.
 */
function distillSubtitleLines(sentence: string, fallbackObjective: string): readonly string[] {
  const cleaned = sentence
    .replace(/\s*\([^)]*\)/g, '')
    .replace(/^(Meanwhile|Additionally|Furthermore|At the same time),?\s+/i, '')
    .trim();
  const clauses = cleaned
    .split(/(?:,|;|—|\band\b|\bwhile\b)\s+/i)
    .map((c) => c.trim())
    .filter((c) => c.length > 4);
  if (clauses.length === 0) {
    return [fallbackObjective];
  }
  const lines = clauses.slice(0, 2).map((c) => (/[.!?]$/.test(c) ? c : `${c}.`));
  return lines;
}

function renderHighlightedLine(line: string) {
  const parts = line.split(KEYWORD_PATTERN);
  return parts.map((part, i) =>
    KEYWORD_PATTERN.test(part) ? (
      <span key={i} className="font-semibold text-amber-300">
        {part}
      </span>
    ) : (
      <span key={i}>{part}</span>
    )
  );
}

export function StoryNarratorBox() {
  const scenarioId = useScenarioDirectorStore((s) => s.scenarioId);
  const chapterIndex = useScenarioDirectorStore((s) => s.chapterIndex);
  const chapterProgress = useScenarioDirectorStore((s) => s.chapterProgress);
  const narratorVisible = useScenarioDirectorStore((s) => s.narratorVisible);
  const subtitlesVisible = useScenarioDirectorStore((s) => s.subtitlesVisible);
  const voiceEnabled = useScenarioDirectorStore((s) => s.voiceEnabled);
  const voicePaused = useScenarioDirectorStore((s) => s.voicePaused);
  const voiceMuted = useScenarioDirectorStore((s) => s.voiceMuted);
  const voiceSpeaking = useScenarioDirectorStore((s) => s.voiceSpeaking);
  const activeVoiceSentenceIndex = useScenarioDirectorStore((s) => s.activeVoiceSentenceIndex);
  const voiceReplayNonce = useScenarioDirectorStore((s) => s.voiceReplayNonce);
  const speed = useScenarioDirectorStore((s) => s.speed);
  const awaitingManualContinue = useScenarioDirectorStore((s) => s.awaitingManualContinue);
  const nextChapter = useScenarioDirectorStore((s) => s.nextChapter);
  const setVoiceSpeaking = useScenarioDirectorStore((s) => s.setVoiceSpeaking);
  const setActiveVoiceSentenceIndex = useScenarioDirectorStore(
    (s) => s.setActiveVoiceSentenceIndex
  );

  const scenario = getScenarioById(scenarioId);
  const ch = scenario.chapters[chapterIndex] ?? scenario.chapters[0]!;
  const [spokenCharIndex, setSpokenCharIndex] = useState<number | null>(null);

  useEffect(() => {
    setSpokenCharIndex(null);
    if (!voiceEnabled || voiceMuted) {
      narrationEngine.stop();
      setVoiceSpeaking(false);
      setActiveVoiceSentenceIndex(null);
      return;
    }
    void narrationEngine.speak({
      sentences: ch.voiceScript,
      rate: Math.min(1.85, Math.max(1.25, speed * 1.45)),
      callbacks: {
        onStart: () => setVoiceSpeaking(true),
        onSentenceStart: (idx) => setActiveVoiceSentenceIndex(idx),
        onEnd: () => {
          setVoiceSpeaking(false);
          setActiveVoiceSentenceIndex(null);
          setSpokenCharIndex(null);
        },
        onBoundary: (charIdx) => setSpokenCharIndex(charIdx)
      }
    });
    return () => {
      narrationEngine.stop();
      setVoiceSpeaking(false);
      setActiveVoiceSentenceIndex(null);
    };
  }, [
    voiceEnabled,
    voiceMuted,
    ch.voiceScript,
    voiceReplayNonce,
    speed,
    setVoiceSpeaking,
    setActiveVoiceSentenceIndex
  ]);

  useEffect(() => {
    if (!voiceEnabled || voiceMuted) return;
    if (voicePaused) {
      narrationEngine.pause();
    } else {
      narrationEngine.resume();
    }
  }, [voiceEnabled, voiceMuted, voicePaused]);

  if (!narratorVisible || !subtitlesVisible) {
    return null;
  }

  const clockFrame = evaluateStoryClock(ch, chapterIndex, chapterProgress);
  const sentences = ch.voiceScript;
  const activeSentenceIdx =
    voiceEnabled && !voiceMuted && voiceSpeaking && activeVoiceSentenceIndex !== null
      ? Math.max(0, Math.min(sentences.length - 1, activeVoiceSentenceIndex))
      : resolveSpokenSentenceIndex(
          sentences,
          voiceEnabled && !voiceMuted ? spokenCharIndex : null,
          clockFrame.captionSentenceIndex
        );

  const activeSentence = sentences[activeSentenceIdx] ?? ch.leftOverlay.objective;
  const subtitleLines = distillSubtitleLines(activeSentence, ch.leftOverlay.objective);

  return (
    <AnimatePresence mode="wait">
      <motion.section
        key={`${ch.id}-${activeSentenceIdx}`}
        initial={{ opacity: 0, y: 4 }}
        animate={{ opacity: 1, y: 0 }}
        exit={{ opacity: 0, y: -2 }}
        transition={{ duration: 0.24, ease: [0.22, 1, 0.36, 1] }}
        aria-label="Story Narrator Box"
        className="mx-auto w-full max-w-2xl px-4 py-1 text-center"
      >
        <div className="font-mono text-[10px] font-semibold uppercase tracking-[0.18em] text-amber-300/95 [text-shadow:0_2px_10px_rgba(0,0,0,0.95)]">
          {scenario.originZone}
        </div>
        <div className="mt-0.5 space-y-0.5 text-[14px] font-medium leading-snug text-white [text-shadow:0_2px_12px_rgba(0,0,0,0.95),0_1px_3px_rgba(0,0,0,0.95)]">
          {subtitleLines.slice(0, 2).map((line, i) => (
            <p key={i} className="text-pretty">
              {renderHighlightedLine(line)}
            </p>
          ))}
        </div>
        {awaitingManualContinue && (
          <div className="mt-1.5">
            <button
              type="button"
              onClick={nextChapter}
              className="rounded bg-amber-500 px-3 py-0.5 text-[11px] font-semibold text-black shadow-lg transition-colors hover:bg-amber-400 active:scale-[0.97]"
            >
              Continue →
            </button>
          </div>
        )}
      </motion.section>
    </AnimatePresence>
  );
}
