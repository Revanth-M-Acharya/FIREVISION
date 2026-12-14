import { CheckCircle2, Clock } from 'lucide-react';
import type { DecisionReviewItem, PredictionForecastOutput } from './advisorTypes';

interface PredictionTimelineProps {
  readonly predictions: PredictionForecastOutput;
  readonly decisionReviews: readonly DecisionReviewItem[];
}

function reviewBadgeStyle(score: DecisionReviewItem['scoreLabel']): string {
  switch (score) {
    case 'Excellent':
      return 'border-emerald-600/80 bg-emerald-950/60 text-emerald-300';
    case 'Good':
      return 'border-blue-600/80 bg-blue-950/60 text-blue-300';
    case 'Delayed':
      return 'border-amber-600/80 bg-amber-950/60 text-amber-300';
    case 'Missed':
    default:
      return 'border-red-600/80 bg-red-950/60 text-red-300';
  }
}

export function PredictionTimeline({ predictions, decisionReviews }: PredictionTimelineProps) {
  return (
    <div className="space-y-2.5">
      {/* Deterministic 30/60/90/120s Forecast Timeline */}
      <section className="rounded-sm border border-[#2b313d] bg-[#101319] p-2.5">
        <div className="mb-1.5 flex items-center justify-between border-b border-[#1f242e] pb-1 font-mono text-[10px]">
          <div className="flex items-center gap-1.5 font-bold uppercase tracking-wider text-gray-200">
            <Clock className="h-3.5 w-3.5 text-blue-400" aria-hidden="true" />
            QNX Predictive Hazard Trajectory
          </div>
          <span className="text-[9px] text-gray-400">T+30s TO T+120s</span>
        </div>

        <p className="mb-2 font-mono text-[10px] text-blue-200">
          {predictions.missionOutcomeForecast}
        </p>

        <div className="grid grid-cols-1 gap-1.5 sm:grid-cols-2">
          {predictions.timeline.map((step) => (
            <div
              key={step.offsetLabel}
              className="rounded-sm border border-[#222833] bg-[#0b0d12] p-2 font-mono text-[9px]"
            >
              <div className="flex items-center justify-between font-bold text-gray-100">
                <span>+{step.offsetLabel}</span>
                <span className="text-red-300">No Action: {step.noActionRiskPct}%</span>
              </div>
              <div className="mt-1 flex items-center justify-between text-emerald-300">
                <span>With Recommended Action:</span>
                <span className="font-bold">{step.recommendedRiskPct}%</span>
              </div>
              <div className="mt-0.5 flex items-center justify-between text-amber-300">
                <span>With Alternative Option:</span>
                <span>{step.alternativeRiskPct}%</span>
              </div>
              <div className="mt-1 border-t border-[#1e2430] pt-1 text-[8px] text-gray-400">
                <div>Unmitigated: {step.noActionNote}</div>
                <div className="text-emerald-300">Mitigated: {step.recommendedNote}</div>
              </div>
            </div>
          ))}
        </div>
      </section>

      {/* Commander Decision Review History */}
      <section className="rounded-sm border border-[#2b313d] bg-[#101319] p-2.5">
        <div className="mb-1.5 flex items-center gap-1.5 font-mono text-[10px] font-bold uppercase tracking-wider text-gray-200">
          <CheckCircle2 className="h-3.5 w-3.5 text-emerald-400" aria-hidden="true" />
          Commander Decision Review
        </div>

        {decisionReviews.length === 0 ? (
          <div className="rounded-sm border border-[#222833] bg-[#0b0d12] p-2 font-mono text-[10px] text-gray-400">
            No Commander commands issued yet. QNX will score tactical timing once commands execute.
          </div>
        ) : (
          <div className="space-y-1.5">
            {decisionReviews.map((rev) => (
              <div
                key={rev.id}
                className="rounded-sm border border-[#222833] bg-[#0b0d12] p-2 font-mono text-[9px]"
              >
                <div className="flex flex-wrap items-center justify-between gap-2">
                  <span className="font-bold text-gray-100">
                    {rev.commandLabel} ({rev.team})
                  </span>
                  <span
                    className={`rounded-sm border px-1.5 py-0.5 text-[8px] font-bold ${reviewBadgeStyle(rev.scoreLabel)}`}
                  >
                    {rev.analysis} ({rev.scoreLabel})
                  </span>
                </div>
                <div className="mt-1 text-gray-300">{rev.reason}</div>
                <div className="mt-0.5 text-emerald-300">Outcome: {rev.expectedResult}</div>
              </div>
            ))}
          </div>
        )}
      </section>
    </div>
  );
}
