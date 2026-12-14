import { ChevronLeft, ChevronRight, Film, Pause, Play, RotateCcw } from 'lucide-react';
import { ProgressBar } from '../components/ui';
import { getScenarioById, SCENARIO_CATALOG } from '../director/ScenarioCatalog';
import {
  type DirectorPlaybackSpeed,
  useScenarioDirectorStore
} from '../state/useScenarioDirectorStore';
import { useUiStore } from '../state/useUiStore';

export function ScenarioDirectorBar() {
  const scenarioId = useScenarioDirectorStore((s) => s.scenarioId);
  const chapterIndex = useScenarioDirectorStore((s) => s.chapterIndex);
  const chapterProgress = useScenarioDirectorStore((s) => s.chapterProgress);
  const playing = useScenarioDirectorStore((s) => s.playing);
  const autoPlay = useScenarioDirectorStore((s) => s.autoPlay);
  const speed = useScenarioDirectorStore((s) => s.speed);
  const directorMode = useScenarioDirectorStore((s) => s.directorMode);
  const awaitingManualContinue = useScenarioDirectorStore((s) => s.awaitingManualContinue);
  const narratorVisible = useScenarioDirectorStore((s) => s.narratorVisible);
  const voiceEnabled = useScenarioDirectorStore((s) => s.voiceEnabled);
  const voicePaused = useScenarioDirectorStore((s) => s.voicePaused);
  const voiceMuted = useScenarioDirectorStore((s) => s.voiceMuted);
  const subtitlesVisible = useScenarioDirectorStore((s) => s.subtitlesVisible);

  const setScenarioId = useScenarioDirectorStore((s) => s.setScenarioId);
  const nextChapter = useScenarioDirectorStore((s) => s.nextChapter);
  const previousChapter = useScenarioDirectorStore((s) => s.previousChapter);
  const restartScenario = useScenarioDirectorStore((s) => s.restartScenario);
  const setPlaying = useScenarioDirectorStore((s) => s.setPlaying);
  const setAutoPlay = useScenarioDirectorStore((s) => s.setAutoPlay);
  const setDirectorMode = useScenarioDirectorStore((s) => s.setDirectorMode);
  const setSpeed = useScenarioDirectorStore((s) => s.setSpeed);
  const setNarratorVisible = useScenarioDirectorStore((s) => s.setNarratorVisible);
  const setVoiceEnabled = useScenarioDirectorStore((s) => s.setVoiceEnabled);
  const setVoicePaused = useScenarioDirectorStore((s) => s.setVoicePaused);
  const setVoiceMuted = useScenarioDirectorStore((s) => s.setVoiceMuted);
  const triggerVoiceReplay = useScenarioDirectorStore((s) => s.triggerVoiceReplay);
  const setSubtitlesVisible = useScenarioDirectorStore((s) => s.setSubtitlesVisible);

  const setCurrentTick = useUiStore((s) => s.setCurrentTick);
  const setCameraPreset = useUiStore((s) => s.setCameraPreset);

  const scenario = getScenarioById(scenarioId);
  const prevCh = chapterIndex > 0 ? scenario.chapters[chapterIndex - 1] : null;
  const currentCh = scenario.chapters[chapterIndex] ?? scenario.chapters[0]!;
  const nextCh =
    chapterIndex < scenario.chapters.length - 1 ? scenario.chapters[chapterIndex + 1] : null;

  const syncTickToChapter = (idx: number) => {
    const ch = scenario.chapters[idx];
    if (ch) {
      setCurrentTick(Math.floor(ch.tickStart));
    }
  };

  return (
    <section
      aria-label="Scenario Director Controls"
      className="fv-glass flex flex-wrap items-center justify-between gap-2.5 px-3.5 py-2 text-[11px]"
    >
      {/* Left: Scenario Library + Play/Pause/Prev/Next/Restart */}
      <div className="flex flex-wrap items-center gap-1.5">
        <span className="inline-flex items-center gap-1 font-semibold uppercase tracking-wider text-amber-400">
          <Film className="h-3.5 w-3.5" aria-hidden="true" />
          Story
        </span>

        <label htmlFor="scenario-library-select" className="visually-hidden">
          Select Scenario
        </label>
        <select
          id="scenario-library-select"
          value={scenarioId}
          onChange={(e) => {
            setScenarioId(e.target.value);
            setCurrentTick(0);
          }}
          className="fv-input min-h-[26px] bg-fv-secondary py-0.5 text-[11px]"
        >
          {SCENARIO_CATALOG.map((sc) => (
            <option key={sc.id} value={sc.id}>
              {sc.title}
            </option>
          ))}
        </select>

        <button
          type="button"
          onClick={() => {
            previousChapter();
            syncTickToChapter(Math.max(0, chapterIndex - 1));
          }}
          disabled={chapterIndex === 0}
          aria-label="Previous Chapter"
          title="Jump to previous chapter"
          className="fv-btn fv-btn-secondary min-h-[26px] px-2 py-0.5 text-[11px] transition-all duration-150 active:scale-[0.97] disabled:cursor-not-allowed disabled:opacity-40"
        >
          <ChevronLeft className="h-3.5 w-3.5" aria-hidden="true" />
          Prev
        </button>

        <button
          type="button"
          onClick={() => {
            if (!playing) {
              setCameraPreset('GuidedTour');
            }
            setPlaying(!playing);
          }}
          aria-label={playing ? 'Pause Story' : 'Play Story'}
          title={playing ? 'Pause documentary playback' : 'Start documentary playback'}
          className="fv-btn fv-btn-primary min-h-[26px] px-2.5 py-0.5 text-[11px] transition-all duration-150 active:scale-[0.97]"
        >
          {playing ? (
            <>
              <Pause className="h-3 w-3" aria-hidden="true" />
              Pause Story
            </>
          ) : (
            <>
              <Play className="h-3 w-3" aria-hidden="true" />
              Play Story
            </>
          )}
        </button>

        <button
          type="button"
          onClick={() => {
            const nextIdx = Math.min(scenario.chapters.length - 1, chapterIndex + 1);
            nextChapter();
            syncTickToChapter(nextIdx);
          }}
          disabled={!nextCh}
          aria-label="Next Chapter"
          title={awaitingManualContinue ? 'Continue to next chapter' : 'Advance to next chapter'}
          className={`fv-btn min-h-[26px] px-2 py-0.5 text-[11px] transition-all duration-150 active:scale-[0.97] disabled:cursor-not-allowed disabled:opacity-40 ${
            awaitingManualContinue
              ? 'border-amber-500 bg-amber-600 text-black hover:bg-amber-500'
              : 'fv-btn-secondary'
          }`}
        >
          {awaitingManualContinue ? 'Continue' : 'Next'}
          <ChevronRight className="h-3.5 w-3.5" aria-hidden="true" />
        </button>

        <button
          type="button"
          onClick={() => {
            restartScenario();
            setCurrentTick(0);
          }}
          aria-label="Restart Scenario"
          title="Restart scenario from Chapter 01"
          className="fv-btn fv-btn-secondary min-h-[26px] px-2 py-0.5 text-[11px] transition-all duration-150 active:scale-[0.97]"
        >
          <RotateCcw className="h-3 w-3" aria-hidden="true" />
          Restart
        </button>
      </div>

      {/* Center: Previous / Current / Next Chapter + Smooth Animated Progress */}
      <div className="flex min-w-[240px] flex-1 items-center gap-2.5">
        <span className="hidden truncate font-mono text-[10px] text-fv-muted xl:inline">
          {prevCh ? `Prev: Ch${prevCh.index}` : 'Start'}
        </span>
        <div className="min-w-0 flex-1">
          <div className="flex items-center justify-between gap-2 text-[10px]">
            <span className="truncate font-semibold text-fv-text">
              Ch {String(currentCh.index).padStart(2, '0')}/10 — {currentCh.title}
            </span>
            <span className="shrink-0 font-mono tabular-nums text-fv-muted">
              {Math.round(chapterProgress * 100)}%
            </span>
          </div>
          <ProgressBar
            valuePct={chapterProgress * 100}
            tone="accent"
            ariaLabel="Chapter playback progress"
            className="mt-1"
          />
        </div>
        <span className="hidden truncate font-mono text-[10px] text-fv-muted xl:inline">
          {nextCh ? `Next: Ch${nextCh.index}` : 'End'}
        </span>
      </div>

      {/* Right: Auto Play / Manual Mode + Speed (0.5x, 1x, 2x, 5x) */}
      <div className="flex items-center gap-1.5">
        <button
          type="button"
          onClick={() => {
            const nextMode = directorMode === 'presentation' ? 'story' : 'presentation';
            setDirectorMode(nextMode);
            if (nextMode === 'presentation') {
              setCameraPreset('GuidedTour');
              setPlaying(true);
            }
          }}
          aria-pressed={directorMode === 'presentation'}
          title="Judge Presentation Mode: slower pacing, longer pauses, cleaner HUD, narration-first"
          className={`fv-btn min-h-[26px] px-2 py-0.5 text-[10px] transition-all duration-150 active:scale-[0.97] ${
            directorMode === 'presentation'
              ? 'border-amber-500/80 bg-amber-500 text-black font-semibold'
              : 'fv-btn-secondary'
          }`}
        >
          Presentation
        </button>

        <button
          type="button"
          onClick={() => {
            const nextMode = directorMode === 'live' ? 'story' : 'live';
            setDirectorMode(nextMode);
            if (nextMode === 'live') {
              setCameraPreset('Isometric');
              setPlaying(true);
            }
          }}
          aria-pressed={directorMode === 'live'}
          title="Live Operation Mode: minimal narration, critical alerts only, fast updates, zero cinematic pauses"
          className={`fv-btn min-h-[26px] px-2 py-0.5 text-[10px] transition-all duration-150 active:scale-[0.97] ${
            directorMode === 'live'
              ? 'border-red-500/80 bg-red-700 text-white font-semibold'
              : 'fv-btn-secondary'
          }`}
        >
          Live Ops
        </button>

        <button
          type="button"
          onClick={() => setAutoPlay(!autoPlay)}
          aria-pressed={autoPlay}
          title="Toggle automatic vs manual chapter progression"
          className={`fv-btn min-h-[26px] px-2 py-0.5 text-[11px] transition-all duration-150 active:scale-[0.97] ${
            autoPlay
              ? 'border-emerald-700/60 bg-emerald-950/50 text-emerald-200'
              : 'fv-btn-secondary'
          }`}
        >
          {autoPlay ? 'Auto Play' : 'Manual Mode'}
        </button>

        <label htmlFor="director-speed-select" className="visually-hidden">
          Scenario Speed
        </label>
        <select
          id="director-speed-select"
          value={speed}
          onChange={(e) => setSpeed(Number(e.target.value) as DirectorPlaybackSpeed)}
          className="fv-input min-h-[26px] bg-fv-secondary py-0.5 font-mono text-[11px]"
        >
          <option value={0.5}>0.5x</option>
          <option value={1}>1x</option>
          <option value={2}>2x</option>
          <option value={5}>5x</option>
        </select>

        <button
          type="button"
          onClick={() => setNarratorVisible(!narratorVisible)}
          aria-pressed={narratorVisible}
          title="Show or hide Story Narrator Box"
          className={`fv-btn min-h-[26px] px-2 py-0.5 text-[10px] transition-all duration-150 active:scale-[0.97] ${
            narratorVisible
              ? 'border-amber-700/60 bg-amber-950/40 text-amber-200'
              : 'fv-btn-secondary'
          }`}
        >
          Narrator
        </button>
        <button
          type="button"
          onClick={() => {
            if (!voiceEnabled) {
              setVoiceEnabled(true);
            } else {
              setVoicePaused(!voicePaused);
            }
          }}
          aria-pressed={voiceEnabled && !voicePaused}
          title="Play, pause, or resume voice narration"
          className={`fv-btn min-h-[26px] px-2 py-0.5 text-[10px] transition-all duration-150 active:scale-[0.97] ${
            voiceEnabled && !voicePaused
              ? 'border-emerald-700/60 bg-emerald-950/40 text-emerald-200'
              : 'fv-btn-secondary'
          }`}
        >
          {!voiceEnabled ? 'Play Voice' : voicePaused ? 'Resume Voice' : 'Pause Voice'}
        </button>
        <button
          type="button"
          onClick={() => {
            setVoiceEnabled(true);
            triggerVoiceReplay();
          }}
          title="Replay current chapter voice narration"
          className="fv-btn fv-btn-secondary min-h-[26px] px-2 py-0.5 text-[10px] transition-all duration-150 active:scale-[0.97]"
        >
          Replay Voice
        </button>
        <button
          type="button"
          onClick={() => setVoiceMuted(!voiceMuted)}
          aria-pressed={voiceMuted}
          title="Mute or unmute narration audio"
          className={`fv-btn min-h-[26px] px-2 py-0.5 text-[10px] transition-all duration-150 active:scale-[0.97] ${
            voiceMuted ? 'border-red-700/60 bg-red-950/40 text-red-200' : 'fv-btn-secondary'
          }`}
        >
          {voiceMuted ? 'Muted' : 'Mute'}
        </button>
        <button
          type="button"
          onClick={() => setSubtitlesVisible(!subtitlesVisible)}
          aria-pressed={subtitlesVisible}
          title="Toggle synchronized narrator subtitles"
          className={`fv-btn min-h-[26px] px-2 py-0.5 text-[10px] transition-all duration-150 active:scale-[0.97] ${
            subtitlesVisible ? 'border-sky-700/60 bg-sky-950/40 text-sky-200' : 'fv-btn-secondary'
          }`}
        >
          CC
        </button>
      </div>
    </section>
  );
}
