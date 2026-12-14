import { AnimatePresence, motion } from 'framer-motion';
import { getScenarioById } from '../director/ScenarioCatalog';
import { evaluateStoryClock } from '../director/StoryClock';
import { computeQnxOrchestrationState } from '../simulation/QnxOrchestrationEngine';
import { useScenarioDirectorStore } from '../state/useScenarioDirectorStore';
import type { DigitalTwinSnapshot } from '../types/snapshot';

interface ChapterCinemaOverlaysProps {
  readonly snapshot: DigitalTwinSnapshot;
}

export function ChapterCinemaOverlays({ snapshot }: ChapterCinemaOverlaysProps) {
  const scenarioId = useScenarioDirectorStore((s) => s.scenarioId);
  const chapterIndex = useScenarioDirectorStore((s) => s.chapterIndex);
  const chapterProgress = useScenarioDirectorStore((s) => s.chapterProgress);
  const playing = useScenarioDirectorStore((s) => s.playing);
  const awaitingManualContinue = useScenarioDirectorStore((s) => s.awaitingManualContinue);
  const nextChapter = useScenarioDirectorStore((s) => s.nextChapter);

  const scenario = getScenarioById(scenarioId);
  const ch = scenario.chapters[chapterIndex] ?? scenario.chapters[0]!;
  const qnx = computeQnxOrchestrationState(snapshot);

  const clockFrame = evaluateStoryClock(ch, chapterIndex, chapterProgress);
  const showIntro = playing && clockFrame.scenePhase === 'intro';
  const showEnding = awaitingManualContinue || (playing && clockFrame.scenePhase === 'summary');

  return (
    <AnimatePresence mode="wait">
      {showIntro ? (
        <motion.div
          key={`${ch.id}-intro`}
          initial={{ opacity: 0 }}
          animate={{ opacity: 1 }}
          exit={{ opacity: 0 }}
          transition={{ duration: 0.35, ease: 'easeInOut' }}
          aria-label="Chapter Introduction Card"
          className="pointer-events-none absolute inset-0 z-20 flex items-center justify-center bg-[#06080c]/75 backdrop-blur-sm"
        >
          <motion.div
            initial={{ opacity: 0, scale: 0.96 }}
            animate={{ opacity: 1, scale: 1 }}
            exit={{ opacity: 0, scale: 0.98 }}
            transition={{ duration: 0.35, ease: 'easeOut' }}
            className="fv-glass w-full max-w-md border-amber-500/45 p-5 text-center"
          >
            <div className="font-mono text-[11px] font-semibold uppercase tracking-[0.22em] text-amber-400">
              CHAPTER {String(ch.index).padStart(2, '0')}
            </div>
            <h3 className="mt-1 text-lg font-bold tracking-wide text-fv-text">
              {scenario.title} — {ch.title}
            </h3>
            <div className="mt-3 grid grid-cols-2 gap-2 border-y border-fv-border/70 py-2.5 text-left font-mono text-[10px]">
              <div>
                <span className="text-fv-muted">Time: </span>
                <span className="text-fv-text">10:00:{String(snapshot.tick).padStart(2, '0')}</span>
              </div>
              <div>
                <span className="text-fv-muted">Weather: </span>
                <span className="text-fv-text">Clear • 21°C</span>
              </div>
              <div>
                <span className="text-fv-muted">Occupancy: </span>
                <span className="text-fv-text">{snapshot.occupants.length + 55}</span>
              </div>
              <div>
                <span className="text-fv-muted">Threat Level: </span>
                <span className="text-amber-300">{qnx.missionState.threatLevel}</span>
              </div>
            </div>
            <p className="mt-2.5 text-xs text-fv-muted">
              <span className="font-semibold text-fv-text">Mission Objective: </span>
              {ch.leftOverlay.objective}
            </p>
          </motion.div>
        </motion.div>
      ) : showEnding ? (
        <motion.div
          key={`${ch.id}-summary`}
          initial={{ opacity: 0, y: -6 }}
          animate={{ opacity: 1, y: 0 }}
          exit={{ opacity: 0, y: -4 }}
          transition={{ duration: 0.3, ease: 'easeInOut' }}
          aria-label="Chapter Mission Summary Card"
          className="fv-glass pointer-events-auto absolute inset-x-4 top-14 z-20 mx-auto max-w-lg border-emerald-500/45 p-4 text-xs"
        >
          <div className="flex items-center justify-between border-b border-fv-border pb-2">
            <div>
              <span className="font-mono text-[10px] font-semibold uppercase tracking-widest text-emerald-400">
                Chapter {String(ch.index).padStart(2, '0')} Summary • Mission Success
              </span>
              <h3 className="text-sm font-bold text-fv-text">{ch.title}</h3>
            </div>
            {awaitingManualContinue && (
              <button
                type="button"
                onClick={nextChapter}
                className="rounded bg-amber-600 px-3 py-1 font-mono text-[11px] font-semibold text-black hover:bg-amber-500"
              >
                Next Chapter →
              </button>
            )}
          </div>
          <div className="mt-2.5 grid grid-cols-2 gap-x-4 gap-y-1 font-mono text-[10px]">
            <div>
              Victims Saved: {snapshot.occupants.filter((o) => !o.trapped).length}/
              {snapshot.occupants.length}
            </div>
            <div>Response Time: {Math.max(4, snapshot.tick)}s</div>
            <div>Fire Spread Prevented: Server 202 Protected</div>
            <div>QNX Decisions: {qnx.timeline.filter((t) => t.reached).length} Executed</div>
            <div>Sensor Inputs: 10 Active Streams</div>
            <div>Robots / Firefighters: 2 / {snapshot.firefighters.length}</div>
            <div className="col-span-2 border-t border-fv-border/60 pt-1 text-sky-300">
              QNX Impact: {ch.qnxCapabilityHighlight}
            </div>
            <div className="col-span-2 text-emerald-300">
              Lessons Learned: {ch.rightOverlay.safetyImpact}
            </div>
            <div className="col-span-2 text-amber-200">
              Next Objective:{' '}
              {ch.transitionTarget
                ? ch.leftOverlay.expectedResult
                : 'Mission Archived & Verified Safe'}
            </div>
          </div>
        </motion.div>
      ) : null}
    </AnimatePresence>
  );
}
