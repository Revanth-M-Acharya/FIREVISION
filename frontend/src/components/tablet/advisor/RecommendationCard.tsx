import { Compass, Layers } from 'lucide-react';
import type { AdvisorRecommendationOutput } from './advisorTypes';

interface RecommendationCardProps {
  readonly recommendation: AdvisorRecommendationOutput;
}

function riskBadge(risk: 'LOW' | 'MEDIUM' | 'HIGH'): string {
  switch (risk) {
    case 'HIGH':
      return 'border-red-600/80 bg-red-950/60 text-red-300';
    case 'MEDIUM':
      return 'border-amber-600/80 bg-amber-950/50 text-amber-300';
    case 'LOW':
    default:
      return 'border-emerald-600/80 bg-emerald-950/50 text-emerald-300';
  }
}

export function RecommendationCard({ recommendation }: RecommendationCardProps) {
  return (
    <div className="space-y-2.5">
      {/* Primary Advisory Recommendation & Why Explanation */}
      <section className="rounded-sm border border-blue-700/60 bg-[#0d121a] p-2.5">
        <div className="mb-1.5 flex items-center justify-between border-b border-[#1f2937] pb-1 font-mono text-[10px]">
          <div className="flex items-center gap-1.5 font-bold uppercase tracking-wider text-blue-300">
            <Compass className="h-3.5 w-3.5" aria-hidden="true" />
            QNX Primary Recommendation
          </div>
          <div className="flex items-center gap-1.5">
            <span className="rounded-sm border border-blue-600/60 bg-blue-950/60 px-1.5 py-0.5 text-[9px] font-bold text-blue-200">
              CONF {recommendation.confidencePct}%
            </span>
            <span
              className={`rounded-sm border px-1.5 py-0.5 text-[9px] font-bold ${riskBadge(recommendation.riskLevel)}`}
            >
              RISK {recommendation.riskLevel}
            </span>
          </div>
        </div>

        <div className="font-mono text-[11px] font-bold text-white">
          Recommended Action: {recommendation.primaryAction}
        </div>
        <div className="mt-1 font-mono text-[10px] text-gray-300">
          Target Team: <span className="text-blue-300">{recommendation.primaryTeam}</span> • ETA{' '}
          <span className="text-emerald-300">{recommendation.expectedCompletionLabel}</span>
        </div>
        <p className="mt-1.5 text-[11px] text-gray-200">{recommendation.reasonSummary}</p>

        {/* Transparent "Why" Reasoning Engine */}
        <div className="mt-2 rounded-sm border border-[#222833] bg-[#0b0d12] p-2">
          <div className="mb-1 font-mono text-[9px] font-bold uppercase tracking-wider text-gray-400">
            Deterministic Reasoning Chain
          </div>
          <ul className="space-y-0.5 font-mono text-[10px] text-gray-200">
            {recommendation.reasoningPoints.map((pt, i) => (
              <li key={i}>• {pt}</li>
            ))}
          </ul>
        </div>

        <div className="mt-2 grid grid-cols-1 gap-1.5 font-mono text-[9px] sm:grid-cols-2">
          <div className="rounded-sm border border-emerald-800/60 bg-[#0d1612] p-1.5 text-emerald-200">
            <span className="font-bold uppercase">Expected Outcome: </span>
            {recommendation.expectedOutcome}
          </div>
          <div className="rounded-sm border border-amber-800/60 bg-[#16120c] p-1.5 text-amber-200">
            <span className="font-bold uppercase">If Delayed / Unacted: </span>
            {recommendation.potentialConsequences}
          </div>
        </div>
      </section>

      {/* Alternative Options Comparison (Read-Only Advisory) */}
      <section className="rounded-sm border border-[#2b313d] bg-[#101319] p-2.5">
        <div className="mb-1.5 flex items-center justify-between font-mono text-[10px] font-bold uppercase tracking-wider text-gray-200">
          <div className="flex items-center gap-1.5">
            <Layers className="h-3.5 w-3.5 text-gray-400" aria-hidden="true" />
            Alternative Tactical Options (Read-Only)
          </div>
          <span className="text-[8px] text-gray-400">COMMANDER AUTHORIZES VIA DECISIONS TAB</span>
        </div>

        <div className="space-y-1.5">
          {recommendation.alternatives.map((alt) => (
            <div
              key={alt.optionLabel}
              className="rounded-sm border border-[#222833] bg-[#0b0d12] p-2 font-mono text-[9px]"
            >
              <div className="flex flex-wrap items-center justify-between gap-2">
                <span className="font-bold text-gray-100">
                  {alt.optionLabel}: {alt.title}
                </span>
                <div className="flex items-center gap-1.5">
                  <span className="text-gray-400">ETA {alt.etaLabel}</span>
                  <span
                    className={`rounded-sm border px-1 py-0.5 text-[8px] font-bold ${riskBadge(alt.risk)}`}
                  >
                    {alt.risk}
                  </span>
                </div>
              </div>
              <div className="mt-1 text-emerald-300">+ {alt.advantages}</div>
              <div className="mt-0.5 text-amber-300">- {alt.disadvantages}</div>
            </div>
          ))}
        </div>
      </section>
    </div>
  );
}
