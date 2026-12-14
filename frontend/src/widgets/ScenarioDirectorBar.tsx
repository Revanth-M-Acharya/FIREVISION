import { ChevronLeft, ChevronRight, Film, Pause, Play, RotateCcw } from 'lucide-react';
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
      className="fv-card flex flex-wrap items-center justify-between gap-2 px-3 py-1.5 text-[11px]"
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
          className="fv-btn fv-btn-secondary min-h-[26px] px-2 py-0.5 text-[11px]"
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
          className="fv-btn fv-btn-primary min-h-[26px] px-2.5 py-0.5 text-[11px]"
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
          className={`fv-btn min-h-[26px] px-2 py-0.5 text-[11px] ${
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
          className="fv-btn fv-btn-secondary min-h-[26px] px-2 py-0.5 text-[11px]"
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
          <div className="mt-1 h-1.5 w-full overflow-hidden rounded-full bg-fv-bg">
            <div
              className="h-full bg-fv-primary transition-[width] duration-75"
              style={{ width: `${Math.min(100, Math.max(0, chapterProgress * 100)).toFixed(1)}%` }}
            />
          </div>
        </div>
        <span className="hidden truncate font-mono text-[10px] text-fv-muted xl:inline">
          {nextCh ? `Next: Ch${nextCh.index}` : 'End'}
        </span>
      </div>

      {/* Right: Auto Play / Manual Mode + Speed (0.5x, 1x, 2x, 5x) */}
      <div className="flex items-center gap-1.5">
        <button
          type="button"
          onClick={() => setAutoPlay(!autoPlay)}
          aria-pressed={autoPlay}
          className={`fv-btn min-h-[26px] px-2 py-0.5 text-[11px] ${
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
          className={`fv-btn min-h-[26px] px-2 py-0.5 text-[10px] ${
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
          className={`fv-btn min-h-[26px] px-2 py-0.5 text-[10px] ${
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
          className="fv-btn fv-btn-secondary min-h-[26px] px-2 py-0.5 text-[10px]"
        >
          Replay Voice
        </button>
        <button
          type="button"
          onClick={() => setVoiceMuted(!voiceMuted)}
          aria-pressed={voiceMuted}
          className={`fv-btn min-h-[26px] px-2 py-0.5 text-[10px] ${
            voiceMuted ? 'border-red-700/60 bg-red-950/40 text-red-200' : 'fv-btn-secondary'
          }`}
        >
          {voiceMuted ? 'Muted' : 'Mute'}
        </button>
        <button
          type="button"
          onClick={() => setSubtitlesVisible(!subtitlesVisible)}
          aria-pressed={subtitlesVisible}
          className={`fv-btn min-h-[26px] px-2 py-0.5 text-[10px] ${
            subtitlesVisible ? 'border-sky-700/60 bg-sky-950/40 text-sky-200' : 'fv-btn-secondary'
          }`}
        >
          CC
        </button>
      </div>
    </section>
  );
}
