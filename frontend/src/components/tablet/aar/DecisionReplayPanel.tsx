import { useState } from 'react';
import { Flame, History } from 'lucide-react';
import type {
  CommandReplayStep,
  DecisionAuditRow,
  MissionZoneHeatmapMetric
} from './CommandReplayEngine';

interface DecisionReplayPanelProps {
  readonly replayTimeline: readonly CommandReplayStep[];
  readonly decisionAudit: readonly DecisionAuditRow[];
  readonly zoneHeatmap: readonly MissionZoneHeatmapMetric[];
}

export function DecisionReplayPanel({
  replayTimeline,
  decisionAudit,
  zoneHeatmap
}: DecisionReplayPanelProps) {
  const maxIdx = Math.max(0, replayTimeline.length - 1);
  const [scrubIndex, setScrubIndex] = useState(maxIdx);
  const clampedIdx = Math.min(scrubIndex, maxIdx);
  const activeStep = replayTimeline[clampedIdx] ?? replayTimeline[0];

  return (
    <div className="space-y-2.5 font-mono">
      {/* Interactive Read-Only Timeline Scrubber */}
      <section className="rounded-sm border border-[#2b313d] bg-[#101319] p-2.5">
        <div className="mb-1.5 flex items-center justify-between border-b border-[#1f242e] pb-1 text-[10px]">
          <div className="flex items-center gap-1.5 font-bold uppercase tracking-wider text-gray-200">
            <History className="h-3.5 w-3.5 text-blue-400" aria-hidden="true" />
            Read-Only Command Timeline Replay ({replayTimeline.length} Events)
          </div>
          <span className="text-[9px] text-gray-400">
            STEP {clampedIdx + 1} / {replayTimeline.length}
          </span>
        </div>

        <input
          type="range"
          min={0}
          max={maxIdx}
          value={clampedIdx}
          onChange={(e) => setScrubIndex(Number(e.target.value))}
          aria-label="Scrub AAR Timeline Replay"
          className="w-full accent-blue-500"
        />

        {activeStep && (
          <div className="mt-1.5 rounded-sm border border-blue-700/60 bg-[#0d131d] px-2 py-1.5 text-[9px]">
            <div className="flex items-center justify-between font-bold text-blue-300">
              <span>
                [{activeStep.timestampLabel}] {activeStep.actor}
              </span>
              <span>{activeStep.kind}</span>
            </div>
            <div className="mt-0.5 text-gray-100">{activeStep.label}</div>
          </div>
        )}

        <div className="mt-2 max-h-[140px] space-y-1 overflow-y-auto pr-1 text-[9px]">
          {replayTimeline.map((step, i) => (
            <button
              key={step.id}
              type="button"
              onClick={() => setScrubIndex(i)}
              className={`flex w-full items-center justify-between rounded-sm border px-2 py-1 text-left ${
                i === clampedIdx
                  ? 'border-blue-500 bg-[#182235] text-white'
                  : 'border-[#222833] bg-[#0b0d12] text-gray-300 hover:border-[#3b4559]'
              }`}
            >
              <span className="truncate">
                [{step.timestampLabel}] {step.label}
              </span>
              <span className="ml-2 shrink-0 text-[8px] text-gray-400">{step.actor}</span>
            </button>
          ))}
        </div>
      </section>

      {/* Per-Decision Comparison Table */}
      <section className="rounded-sm border border-[#2b313d] bg-[#101319] p-2.5">
        <div className="mb-1.5 border-b border-[#1f242e] pb-1 text-[10px] font-bold uppercase tracking-wider text-gray-200">
          Decision vs QNX Benchmark Review ({decisionAudit.length})
        </div>
        {decisionAudit.length === 0 ? (
          <div className="rounded-sm border border-[#222833] bg-[#0b0d12] p-2 text-[9px] text-gray-400">
            No Commander interventions logged yet. Issue decisions to populate QNX delta audit.
          </div>
        ) : (
          <div className="space-y-1.5 text-[9px]">
            {decisionAudit.map((row) => (
              <div key={row.id} className="rounded-sm border border-[#222833] bg-[#0b0d12] p-2">
                <div className="flex flex-wrap items-center justify-between gap-2 font-bold text-gray-100">
                  <span>
                    [{row.timeLabel}] {row.decision}
                  </span>
                  <span className={row.scoreDelta >= 0 ? 'text-emerald-300' : 'text-red-300'}>
                    {row.result} ({row.scoreDelta >= 0 ? `+${row.scoreDelta}` : row.scoreDelta})
                  </span>
                </div>
                <div className="mt-1 grid grid-cols-1 gap-1 text-gray-300 sm:grid-cols-3">
                  <div>Chosen: {row.chosenOption}</div>
                  <div>QNX: {row.recommendedOption}</div>
                  <div>Delta: {row.difference}</div>
                </div>
              </div>
            ))}
          </div>
        )}
      </section>

      {/* Building Floor Zone Heatmap Summary (Visualization Only) */}
      <section className="rounded-sm border border-[#2b313d] bg-[#101319] p-2.5">
        <div className="mb-1.5 flex items-center gap-1.5 border-b border-[#1f242e] pb-1 text-[10px] font-bold uppercase tracking-wider text-gray-200">
          <Flame className="h-3.5 w-3.5 text-amber-400" aria-hidden="true" />
          Mission Incident Zone Heatmap Summary
        </div>
        <div className="grid grid-cols-1 gap-1.5 text-[9px] sm:grid-cols-2">
          {zoneHeatmap.map((cell) => (
            <div
              key={cell.id}
              className="rounded-sm border border-[#222833] bg-[#0b0d12] px-2 py-1.5"
            >
              <div className="flex items-center justify-between text-[8px] uppercase text-gray-400">
                <span>{cell.category}</span>
                <span>{cell.floorLabel}</span>
              </div>
              <div className="mt-0.5 font-bold text-gray-100">{cell.zoneName}</div>
              <div className="text-amber-300">{cell.metricLabel}</div>
            </div>
          ))}
        </div>
      </section>
    </div>
  );
}
