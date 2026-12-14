import { useEffect, useRef, useState } from 'react';
import { AnimatePresence, motion } from 'framer-motion';
import { getScenarioById } from '../director/ScenarioCatalog';
import { evaluateStoryClock, resolveSpokenSentenceIndex } from '../director/StoryClock';
import { buildMovieSubtitleLines } from '../director/SubtitleFormatter';
import { ambientAudioEngine } from '../director/audio/AmbientAudioEngine';
import { narrationEngine, resolveVoiceDirection } from '../director/narration';
import { useScenarioDirectorStore } from '../state/useScenarioDirectorStore';

const KEYWORD_PATTERN =
  /\b(QNX|FD-12|Stair-A|Stair-B|Thermal|Smoke|Fire|Gas|Rescue|Isolated|Isolates|Pressurized|Verified|Confirmed|Blocked|Safe|Ninety-Nine|Protected|Zero)\b/gi;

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
  const playing = useScenarioDirectorStore((s) => s.playing);
  const userPressedPlay = useScenarioDirectorStore((s) => s.userPressedPlay);
  const voiceState = useScenarioDirectorStore((s) => s.voiceState);
  const voiceSpeaking = useScenarioDirectorStore((s) => s.voiceSpeaking);
  const activeVoiceSentenceIndex = useScenarioDirectorStore((s) => s.activeVoiceSentenceIndex);
  const voiceReplayNonce = useScenarioDirectorStore((s) => s.voiceReplayNonce);
  const speed = useScenarioDirectorStore((s) => s.speed);
  const directorMode = useScenarioDirectorStore((s) => s.directorMode);
  const awaitingManualContinue = useScenarioDirectorStore((s) => s.awaitingManualContinue);
  const nextChapter = useScenarioDirectorStore((s) => s.nextChapter);
  const setVoiceSpeaking = useScenarioDirectorStore((s) => s.setVoiceSpeaking);
  const setVoiceState = useScenarioDirectorStore((s) => s.setVoiceState);
  const setActiveVoiceSentenceIndex = useScenarioDirectorStore(
    (s) => s.setActiveVoiceSentenceIndex
  );

  const scenario = getScenarioById(scenarioId);
  const ch = scenario.chapters[chapterIndex] ?? scenario.chapters[0]!;
  const [spokenCharIndex, setSpokenCharIndex] = useState<number | null>(null);
  const activeUtteranceKeyRef = useRef<string | null>(null);

  // Ensure TTS is cleanly cancelled on unmount
  useEffect(() => {
    return () => {
      activeUtteranceKeyRef.current = null;
      narrationEngine.stop();
    };
  }, []);

  // Strict Play-gated Voice State Machine: NEVER speak unless playing === true && userPressedPlay === true
  useEffect(() => {
    const utteranceKey = `${scenarioId}:${ch.index}:${voiceReplayNonce}:${directorMode}:${speed}`;
    const canSpeak =
      playing && userPressedPlay && voiceEnabled && !voiceMuted && !awaitingManualContinue;

    if (!canSpeak) {
      const isPausedOnCurrentUtterance =
        voiceState === 'PAUSED' &&
        userPressedPlay &&
        voiceEnabled &&
        !voiceMuted &&
        !awaitingManualContinue &&
        activeUtteranceKeyRef.current === utteranceKey;

      if (isPausedOnCurrentUtterance) {
        narrationEngine.pause();
        return;
      }

      activeUtteranceKeyRef.current = null;
      setSpokenCharIndex(null);
      narrationEngine.stop();
      setVoiceSpeaking(false);
      setActiveVoiceSentenceIndex(null);
      void narrationEngine.warmUp().then(() => {
        const current = useScenarioDirectorStore.getState();
        if (!current.playing && !current.userPressedPlay && current.voiceState === 'IDLE') {
          setVoiceState('READY');
        }
      });
      return;
    }

    if (voicePaused) {
      narrationEngine.pause();
      return;
    }

    if (activeUtteranceKeyRef.current === utteranceKey) {
      narrationEngine.resume();
      return;
    }

    activeUtteranceKeyRef.current = utteranceKey;
    setSpokenCharIndex(null);
    const dir = resolveVoiceDirection(ch.index);
    const isPresentation = directorMode === 'presentation';
    const isLiveOps = directorMode === 'live';
    const baseRate = isPresentation ? 1.18 : isLiveOps ? 1.6 : 1.45;
    const pauseGapMs = isLiveOps ? 60 : Math.round(dir.pauseGapMs * (isPresentation ? 1.45 : 1.0));
    const liveSentences =
      isLiveOps && ch.index >= 4 && ch.index <= 8 ? [ch.leftOverlay.objective] : ch.voiceScript;
    void narrationEngine.speak({
      sentences: liveSentences,
      rate: Math.min(1.85, Math.max(1.05, speed * baseRate * dir.rateMultiplier)),
      tone: dir.tone,
      pitch: dir.pitch,
      pauseGapMs,
      callbacks: {
        onStart: () => {
          setVoiceSpeaking(true);
          setVoiceState('PLAYING');
        },
        onSentenceStart: (idx) => setActiveVoiceSentenceIndex(idx),
        onEnd: () => {
          activeUtteranceKeyRef.current = null;
          setVoiceSpeaking(false);
          setActiveVoiceSentenceIndex(null);
          setSpokenCharIndex(null);
        },
        onBoundary: (charIdx) => setSpokenCharIndex(charIdx)
      }
    });
  }, [
    scenarioId,
    playing,
    userPressedPlay,
    voiceEnabled,
    voicePaused,
    voiceMuted,
    voiceState,
    awaitingManualContinue,
    ch.index,
    ch.leftOverlay.objective,
    ch.voiceScript,
    voiceReplayNonce,
    speed,
    directorMode,
    setVoiceSpeaking,
    setVoiceState,
    setActiveVoiceSentenceIndex
  ]);

  useEffect(() => {
    ambientAudioEngine.update(
      ch.index,
      playing && voiceEnabled && directorMode !== 'live',
      voiceSpeaking,
      voiceMuted
    );
    return () => {
      ambientAudioEngine.stop();
    };
  }, [ch.index, playing, voiceEnabled, voiceSpeaking, voiceMuted, directorMode]);

  if (!narratorVisible || !subtitlesVisible) {
    return null;
  }

  // Live Operation Mode: suppress documentary narration, surface critical alert strip only
  if (directorMode === 'live') {
    if (ch.index < 4 || ch.index > 8) {
      return null;
    }
    return (
      <div
        role="status"
        aria-label="Live Operational Alert"
        className="mx-auto flex w-fit items-center gap-2 rounded border border-red-500/70 bg-red-950/80 px-3 py-1 font-mono text-[11px] font-semibold text-red-100 shadow-lg"
      >
        <span className="h-2 w-2 animate-pulse rounded-full bg-red-400" aria-hidden="true" />
        <span>CRITICAL ALERT • {ch.title.toUpperCase()}</span>
      </div>
    );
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
  const subtitleLines = buildMovieSubtitleLines(activeSentence, scenario.originZone, 8);

  return (
    <AnimatePresence mode="wait">
      <motion.section
        key={`${ch.id}-${activeSentenceIdx}`}
        initial={{ opacity: 0, y: 4 }}
        animate={{ opacity: 1, y: 0 }}
        exit={{ opacity: 0, y: -2 }}
        transition={{ duration: 0.24, ease: [0.22, 1, 0.36, 1] }}
        aria-label="Story Narrator Box"
        className="pointer-events-none mx-auto w-full max-w-xl bg-transparent px-4 py-1 text-center"
      >
        <div className="space-y-0.5 text-[15px] font-medium leading-snug tracking-[0.01em] text-white/95 [text-shadow:0_2px_10px_rgba(0,0,0,0.95),0_0_24px_rgba(0,0,0,0.85)]">
          {subtitleLines.slice(0, 2).map((line, i) => (
            <p key={i} className="text-pretty">
              {renderHighlightedLine(line)}
            </p>
          ))}
        </div>
        {awaitingManualContinue && (
          <div className="pointer-events-auto mt-1.5">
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
