import { motion } from 'framer-motion';
import { MessageSquareText } from 'lucide-react';
import { getScenarioById } from '../director/ScenarioCatalog';
import { useScenarioDirectorStore } from '../state/useScenarioDirectorStore';

export function StoryNarratorBox() {
  const scenarioId = useScenarioDirectorStore((s) => s.scenarioId);
  const chapterIndex = useScenarioDirectorStore((s) => s.chapterIndex);
  const narratorVisible = useScenarioDirectorStore((s) => s.narratorVisible);
  const subtitlesVisible = useScenarioDirectorStore((s) => s.subtitlesVisible);
  const awaitingManualContinue = useScenarioDirectorStore((s) => s.awaitingManualContinue);
  const nextChapter = useScenarioDirectorStore((s) => s.nextChapter);

  if (!narratorVisible) {
    return null;
  }

  const scenario = getScenarioById(scenarioId);
  const ch = scenario.chapters[chapterIndex] ?? scenario.chapters[0]!;

  return (
    <motion.section
      key={ch.id}
      initial={{ opacity: 0.7, y: 4 }}
      animate={{ opacity: 1, y: 0 }}
      transition={{ duration: 0.2 }}
      aria-label="Story Narrator Box"
      className="mx-auto w-full max-w-3xl rounded-lg border border-amber-600/50 bg-[#0b0d12]/95 px-4 py-2.5 text-xs shadow-fv-elevated backdrop-blur-sm"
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

      <p className="mt-1.5 text-[12px] leading-relaxed text-fv-text">
        {ch.rightOverlay.liveExplanation} {ch.rightOverlay.whyItHappened}{' '}
        <span className="text-amber-200">{ch.rightOverlay.aiDecision}</span>
      </p>

      {subtitlesVisible && (
        <p className="mt-1 font-mono text-[10px] text-fv-muted">
          [CC] {ch.rightOverlay.systemResponded} • {ch.rightOverlay.safetyImpact}
        </p>
      )}
    </motion.section>
  );
}
