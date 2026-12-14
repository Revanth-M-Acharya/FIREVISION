import { useEffect, useState } from 'react';
import { motion } from 'framer-motion';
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
    <motion.section
      key={ch.id}
      initial={{ opacity: 0.72, y: 4 }}
      animate={{ opacity: 1, y: 0 }}
      transition={{ duration: 0.22 }}
      aria-label="Story Narrator Box"
      className="fv-glass w-full border-amber-500/35 px-4 py-2 text-xs"
    >
      <div className="flex flex-wrap items-center justify-between gap-2 border-b border-fv-border/70 pb-1.5">
        <div className="flex items-center gap-2">
          <MessageSquareText className="h-3.5 w-3.5 text-amber-400" aria-hidden="true" />
          <span className="font-mono text-[10px] font-semibold uppercase tracking-widest text-amber-300">
            Chapter {String(ch.index).padStart(2, '0')} • {scenario.originZone}
          </span>
          <span className="text-[11px] font-semibold text-fv-text">— {ch.title}</span>
        </div>
        <div className="flex items-center gap-2">
          {voiceEnabled && !voiceMuted ? (
            <Volume2 className="h-3.5 w-3.5 text-emerald-400" aria-label="Voice Active" />
          ) : (
            <VolumeX className="h-3.5 w-3.5 text-fv-muted" aria-label="Voice Muted" />
          )}
          <span className="font-mono text-[10px] text-emerald-300">
            Next Objective: {ch.leftOverlay.objective}
          </span>
          {awaitingManualContinue && (
            <button
              type="button"
              onClick={nextChapter}
              className="rounded bg-amber-600 px-2 py-0.5 text-[10px] font-semibold text-black hover:bg-amber-500"
            >
              Continue →
            </button>
          )}
        </div>
      </div>

      {/* Synchronized Sentence Highlighting (Fade previous, highlight active) */}
      <p className="mt-1.5 text-[12px] leading-relaxed">
        {sentences.map((sentence, idx) => (
          <span
            key={sentence}
            className={`mr-1.5 transition-all duration-300 ${
              idx === activeSentenceIdx
                ? 'font-medium text-amber-100 opacity-100'
                : idx < activeSentenceIdx
                  ? 'text-fv-muted opacity-45'
                  : 'text-fv-muted opacity-70'
            }`}
          >
            {sentence}
          </span>
        ))}
      </p>

      <div className="mt-1.5 flex flex-wrap items-center justify-between gap-2 border-t border-fv-border/50 pt-1">
        <span className="fv-type-caption inline-flex items-center gap-1 text-sky-300">
          <Cpu className="h-3 w-3" aria-hidden="true" />
          Why QNX: {ch.qnxCapabilityHighlight}
        </span>
        {subtitlesVisible && (
          <span className="fv-type-footnote">[CC] {ch.rightOverlay.safetyImpact}</span>
        )}
      </div>
    </motion.section>
  );
}
