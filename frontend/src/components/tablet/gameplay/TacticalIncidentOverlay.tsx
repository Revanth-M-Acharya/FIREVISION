import { useEffect, useState } from 'react';
import { motion } from 'framer-motion';
import { ChevronRight, Radio, ShieldAlert, ShieldCheck, Star } from 'lucide-react';
import type { DecisionChoiceOption } from '../decisions/decisionTypes';
import type { GuidedCheckpointPackage } from './guidedGameplayTypes';

interface TacticalIncidentOverlayProps {
  readonly pkg: GuidedCheckpointPackage;
  readonly onSelectChoice: (option: DecisionChoiceOption) => void;
}

export function TacticalIncidentOverlay({ pkg, onSelectChoice }: TacticalIncidentOverlayProps) {
  // Progressive reveal counter for Evidence items (1 -> all 6)
  const [revealedCount, setRevealedCount] = useState(1);

  useEffect(() => {
    setRevealedCount(1);
    const id = window.setInterval(() => {
      setRevealedCount((prev) => {
        if (prev >= pkg.evidenceChain.length) {
          window.clearInterval(id);
          return prev;
        }
        return prev + 1;
      });
    }, 320);
    return () => window.clearInterval(id);
  }, [pkg.checkpoint.id, pkg.evidenceChain.length]);

  return (
    <motion.section
      initial={{ opacity: 0, y: 6 }}
      animate={{ opacity: 1, y: 0 }}
      transition={{ duration: 0.18, ease: 'easeOut' }}
      aria-label="Guided Tactical Checkpoint"
      className="flex h-full min-h-0 flex-col overflow-y-auto bg-[#0a0c11] p-3 font-mono"
    >
      {/* STEP 3: Cinematic Incident Card */}
      <div className="rounded-sm border border-red-600/80 bg-[#1a0d10] p-2.5">
        <div className="flex flex-wrap items-center justify-between gap-2">
          <div className="flex items-center gap-1.5 text-[10px] font-bold uppercase tracking-wider text-red-300">
            <ShieldAlert className="h-4 w-4 animate-pulse text-red-400" aria-hidden="true" />
            CHECKPOINT #{pkg.checkpoint.order} • SIM PAUSED FOR COMMAND
          </div>
          <span className="rounded-sm border border-red-500/70 bg-red-950 px-2 py-0.5 text-[9px] font-bold text-red-200">
            ESCALATION IN {pkg.escalationEtaS}s
          </span>
        </div>

        <h2 className="mt-1 text-sm font-bold tracking-wide text-white">{pkg.headline}</h2>

        <div className="mt-1.5 grid grid-cols-2 gap-1.5 text-[9px] text-gray-200 sm:grid-cols-4">
          <div>
            <span className="text-gray-400">TYPE: </span>
            {pkg.incidentType}
          </div>
          <div>
            <span className="text-gray-400">FLOOR: </span>
            {pkg.floorLabel}
          </div>
          <div>
            <span className="text-gray-400">TIME: </span>
            {pkg.timeLabel}
          </div>
          <div>
            <span className="text-gray-400">PRIORITY: </span>
            <span className="font-bold text-amber-300">{pkg.severityLabel}</span>
          </div>
        </div>
      </div>

      {/* STEP 4: Progressive Evidence Collection */}
      <div className="mt-2.5 rounded-sm border border-[#2b313d] bg-[#10131a] p-2.5">
        <div className="mb-1.5 flex items-center justify-between text-[9px]">
          <span className="font-bold uppercase tracking-wider text-gray-200">
            Progressive Sensor Evidence ({Math.min(revealedCount, pkg.evidenceChain.length)}/
            {pkg.evidenceChain.length})
          </span>
          {revealedCount < pkg.evidenceChain.length && (
            <button
              type="button"
              onClick={() => setRevealedCount(pkg.evidenceChain.length)}
              className="inline-flex items-center gap-0.5 text-blue-300 hover:text-white"
            >
              Reveal All <ChevronRight className="h-3 w-3" aria-hidden="true" />
            </button>
          )}
        </div>

        <div className="grid grid-cols-1 gap-1.5 text-[9px] sm:grid-cols-2">
          {pkg.evidenceChain.slice(0, revealedCount).map((ev) => (
            <motion.div
              key={ev.id}
              initial={{ opacity: 0, x: -4 }}
              animate={{ opacity: 1, x: 0 }}
              transition={{ duration: 0.14 }}
              className={`rounded-sm border px-2 py-1 ${
                ev.status === 'CRITICAL'
                  ? 'border-red-700/80 bg-[#180c10] text-red-200'
                  : ev.status === 'HIGH'
                    ? 'border-amber-700/80 bg-[#17120b] text-amber-200'
                    : 'border-[#222833] bg-[#0b0d12] text-gray-200'
              }`}
            >
              <div className="flex items-center justify-between font-bold">
                <span>{ev.sensorType}</span>
                <span>{ev.value}</span>
              </div>
              <div className="text-[8px] opacity-80">{ev.label}</div>
            </motion.div>
          ))}
        </div>
      </div>

      {/* STEP 5: Scenario-Specific Radio Report */}
      <div className="mt-2.5 rounded-sm border border-amber-700/60 bg-[#14110b] p-2 text-[9px]">
        <div className="flex items-center gap-1.5 font-bold uppercase text-amber-300">
          <Radio className="h-3.5 w-3.5" aria-hidden="true" />
          INCOMING RADIO • [{pkg.radioChannel}] {pkg.radioSpeaker}
        </div>
        <p className="mt-1 italic text-gray-100">"{pkg.radioTranscript}"</p>
      </div>

      {/* STEP 6: QNX Tactical Assessment */}
      <div className="mt-2.5 rounded-sm border border-blue-700/70 bg-[#0d121b] p-2.5 text-[9px]">
        <div className="flex items-center justify-between font-bold uppercase text-blue-300">
          <div className="flex items-center gap-1.5">
            <ShieldCheck className="h-3.5 w-3.5 text-emerald-400" aria-hidden="true" />
            QNX Tactical Assessment
          </div>
          <span className="rounded-sm border border-blue-600/60 bg-blue-950 px-1.5 py-0.5 text-[8px] text-blue-200">
            CONFIDENCE {pkg.qnxAssessment.confidencePct}%
          </span>
        </div>
        <div className="mt-1 text-gray-100">{pkg.qnxAssessment.situation}</div>
        <div className="mt-1 text-blue-200">Prediction: {pkg.qnxAssessment.prediction}</div>
        <div className="mt-1 text-amber-300">If Ignored: {pkg.qnxAssessment.ifIgnored}</div>
      </div>

      {/* STEP 7: Large Guided Tactical Choices (3-4 Options) */}
      <div className="mt-2.5 space-y-1.5">
        <div className="text-[10px] font-bold uppercase tracking-wider text-gray-200">
          Select ONE Tactical Command
        </div>

        {pkg.choices.map((c) => (
          <button
            key={c.option.id}
            type="button"
            onClick={() => onSelectChoice(c.option)}
            className={`w-full rounded-sm border p-2.5 text-left transition-colors focus-visible:outline focus-visible:outline-2 focus-visible:outline-blue-400 ${
              c.isRecommended
                ? 'border-emerald-500/80 bg-[#0d1914] hover:border-emerald-400 hover:bg-[#10221a]'
                : 'border-[#2b313d] bg-[#101319] hover:border-blue-500 hover:bg-[#151a24]'
            }`}
          >
            <div className="flex flex-wrap items-center justify-between gap-2">
              <div className="flex items-center gap-2">
                <span className="rounded-sm border border-current/40 px-1.5 py-0.5 text-[10px] font-bold text-white">
                  {c.letter}
                </span>
                <span className="text-[11px] font-bold text-white">{c.option.label}</span>
                {c.isRecommended && (
                  <span className="rounded-sm bg-emerald-600 px-1.5 py-0.5 text-[8px] font-bold uppercase text-black">
                    Recommended
                  </span>
                )}
              </div>

              <div
                className="flex items-center gap-0.5 text-amber-400"
                aria-label={`${c.stars} out of 5 stars`}
              >
                {Array.from({ length: 5 }).map((_, i) => (
                  <Star
                    key={i}
                    className={`h-3 w-3 ${i < c.stars ? 'fill-amber-400' : 'text-gray-600'}`}
                    aria-hidden="true"
                  />
                ))}
              </div>
            </div>

            <div className="mt-1 grid grid-cols-1 gap-1 text-[9px] text-gray-300 sm:grid-cols-2">
              <div>
                <span className="text-emerald-300">+ </span>
                {c.advantages}
              </div>
              <div>
                <span className="text-amber-300">Risk: </span>
                {c.risks}
              </div>
              <div>
                <span className="text-gray-400">Resource: </span>
                {c.resourceUsage} (~{c.estimatedTimeS}s)
              </div>
              <div>
                <span className="text-gray-400">Outcome: </span>
                {c.expectedOutcome}
              </div>
            </div>
          </button>
        ))}
      </div>
    </motion.section>
  );
}
