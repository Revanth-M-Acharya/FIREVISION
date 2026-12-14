import { useEffect, useState } from 'react';
import { AnimatePresence, motion } from 'framer-motion';
import { Cpu, MessageSquareText, Volume2, VolumeX } from 'lucide-react';
import { getScenarioById } from '../director/ScenarioCatalog';
import { evaluateStoryClock, resolveSpokenSentenceIndex } from '../director/StoryClock';
import {
  pauseNarration,
  resumeNarration,
  speakSentenceSequence,
  stopNarration
} from '../director/VoiceNarrationService';
import { useScenarioDirectorStore } from '../state/useScenarioDirectorStore';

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
      stopNarration();
      setVoiceSpeaking(false);
      setActiveVoiceSentenceIndex(null);
      return;
    }
    speakSentenceSequence(ch.voiceScript, Math.min(1.35, Math.max(0.85, speed * 0.96)), {
      onStart: () => setVoiceSpeaking(true),
      onSentenceStart: (idx) => setActiveVoiceSentenceIndex(idx),
      onEnd: () => {
        setVoiceSpeaking(false);
        setActiveVoiceSentenceIndex(null);
        setSpokenCharIndex(null);
      },
      onBoundary: (charIdx) => setSpokenCharIndex(charIdx)
    });
    return () => {
      stopNarration();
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
      pauseNarration();
    } else {
      resumeNarration();
    }
  }, [voiceEnabled, voiceMuted, voicePaused]);

  if (!narratorVisible) {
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

  return (
    <AnimatePresence mode="wait">
      <motion.section
        key={ch.id}
        initial={{ opacity: 0, y: 4 }}
        animate={{ opacity: 1, y: 0 }}
        exit={{ opacity: 0, y: -3 }}
        transition={{ duration: 0.28, ease: [0.22, 1, 0.36, 1] }}
        aria-label="Story Narrator Box"
        className="fv-glass w-full border-amber-500/30 px-4 py-2.5 text-xs"
      >
        <div className="flex flex-wrap items-center justify-between gap-2 border-b border-white/[0.07] pb-1.5">
          <div className="flex items-center gap-2">
            <MessageSquareText className="h-3.5 w-3.5 text-amber-400" aria-hidden="true" />
            <span className="fv-type-telemetry text-[10px] font-semibold uppercase tracking-widest text-amber-300">
              Chapter {String(ch.index).padStart(2, '0')} • {scenario.originZone}
            </span>
            <span className="text-[11px] font-semibold text-fv-text">— {ch.title}</span>
          </div>
          <div className="flex items-center gap-2">
            {voiceEnabled && !voiceMuted ? (
              <span className="inline-flex items-center gap-1">
                {voiceSpeaking && (
                  <span
                    className="h-1.5 w-1.5 animate-pulse rounded-full bg-emerald-400"
                    aria-hidden="true"
                  />
                )}
                <Volume2 className="h-3.5 w-3.5 text-emerald-400" aria-label="Voice Active" />
              </span>
            ) : (
              <VolumeX className="h-3.5 w-3.5 text-fv-muted" aria-label="Voice Muted" />
            )}
            <span className="fv-type-telemetry text-[10px] text-emerald-300">
              Next Objective: {ch.leftOverlay.objective}
            </span>
            {awaitingManualContinue && (
              <button
                type="button"
                onClick={nextChapter}
                className="rounded bg-amber-600 px-2 py-0.5 text-[10px] font-semibold text-black transition-colors hover:bg-amber-500 active:scale-[0.97]"
              >
                Continue →
              </button>
            )}
          </div>
        </div>

        {/* Netflix-style Documentary Captions: current highlighted, previous faded, future dimmed, zero reflow */}
        <p className="mt-2 max-w-5xl text-pretty text-[13px] leading-[1.65] tracking-[0.01em]">
          {sentences.map((sentence, idx) => {
            const isCurrent = idx === activeSentenceIdx;
            const isPrevious = idx < activeSentenceIdx;
            return (
              <motion.span
                key={`${ch.id}-${idx}`}
                initial={false}
                animate={{ opacity: isCurrent ? 1 : isPrevious ? 0.36 : 0.6 }}
                transition={{ duration: 0.35, ease: [0.22, 1, 0.36, 1] }}
                className={`mr-1.5 inline transition-colors duration-300 ${
                  isCurrent
                    ? 'font-medium text-amber-50 drop-shadow-[0_0_8px_rgba(245,158,11,0.28)]'
                    : 'text-fv-muted'
                }`}
              >
                {sentence}
              </motion.span>
            );
          })}
        </p>

        <div className="mt-2 flex flex-wrap items-center justify-between gap-2 border-t border-white/[0.06] pt-1.5">
          <span className="fv-type-caption inline-flex items-center gap-1 text-sky-300">
            <Cpu className="h-3 w-3" aria-hidden="true" />
            Why QNX: {ch.qnxCapabilityHighlight}
          </span>
          {subtitlesVisible && (
            <motion.span
              key={`cc-${ch.id}`}
              initial={{ opacity: 0 }}
              animate={{ opacity: 0.85 }}
              transition={{ duration: 0.25 }}
              className="fv-type-footnote"
            >
              [CC] {ch.rightOverlay.safetyImpact}
            </motion.span>
          )}
        </div>
      </motion.section>
    </AnimatePresence>
  );
}
