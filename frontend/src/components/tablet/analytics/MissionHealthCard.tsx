import { HeartPulse, ShieldCheck } from 'lucide-react';
import type { MissionHealthMetrics } from './MissionHealthEngine';
import type { CommandEvaluationRating, MissionOutcomeEvaluation } from './OutcomeEngine';

interface MissionHealthCardProps {
  readonly health: MissionHealthMetrics;
  readonly outcome: MissionOutcomeEvaluation;
}

function ratingBadgeStyle(rating: CommandEvaluationRating): string {
  switch (rating) {
    case 'PERFECT':
    case 'EXCELLENT':
      return 'border-emerald-500 bg-emerald-950/60 text-emerald-200';
    case 'GOOD':
      return 'border-blue-500 bg-blue-950/60 text-blue-200';
    case 'SATISFACTORY':
      return 'border-amber-500 bg-amber-950/50 text-amber-200';
    case 'POOR':
    case 'CRITICAL FAILURE':
    default:
      return 'border-red-600 bg-red-950/60 text-red-200';
  }
}

export function MissionHealthCard({ health, outcome }: MissionHealthCardProps) {
  const dimensions: readonly { label: string; value: number }[] = [
    { label: 'Life Safety', value: health.lifeSafetyPct },
    { label: 'Building Safety', value: health.buildingSafetyPct },
    { label: 'Hazard Control', value: health.hazardControlPct },
    { label: 'Infrastructure', value: health.infrastructurePct },
    { label: 'Communication', value: health.communicationPct },
    { label: 'Medical Readiness', value: health.medicalPct },
    { label: 'Containment', value: health.containmentPct },
    { label: 'Evacuation', value: health.evacuationPct },
    { label: 'Resources', value: health.resourceAvailabilityPct }
  ];

  return (
    <div className="space-y-2.5 font-mono">
      {/* Command Rating & Mission Health Matrix */}
      <section className="rounded-sm border border-[#2b313d] bg-[#101319] p-2.5">
        <div className="mb-2 flex flex-wrap items-center justify-between gap-2 border-b border-[#1f242e] pb-1.5 text-[10px]">
          <div className="flex items-center gap-1.5 font-bold uppercase tracking-wider text-gray-200">
            <HeartPulse className="h-3.5 w-3.5 text-emerald-400" aria-hidden="true" />
            Mission Health & Command Evaluation
          </div>
          <div className="flex items-center gap-1.5">
            <span className="text-gray-300">SCORE {outcome.compositeScore}/100</span>
            <span
              className={`rounded-sm border px-2 py-0.5 text-[9px] font-bold ${ratingBadgeStyle(outcome.rating)}`}
            >
              {outcome.rating}
            </span>
          </div>
        </div>

        <div className="grid grid-cols-3 gap-1.5 text-[9px]">
          {dimensions.map((d) => (
            <div
              key={d.label}
              className="rounded-sm border border-[#222833] bg-[#0b0d12] px-2 py-1"
            >
              <div className="text-[8px] uppercase text-gray-400">{d.label}</div>
              <div
                className={`font-bold ${
                  d.value >= 75
                    ? 'text-emerald-300'
                    : d.value >= 50
                      ? 'text-amber-300'
                      : 'text-red-300'
                }`}
              >
                {d.value}%
              </div>
            </div>
          ))}
        </div>
      </section>

      {/* QNX Causal Analysis */}
      <section className="rounded-sm border border-blue-700/60 bg-[#0d121a] p-2.5">
        <div className="mb-1.5 flex items-center gap-1.5 border-b border-[#1f2937] pb-1 text-[10px] font-bold uppercase tracking-wider text-blue-300">
          <ShieldCheck className="h-3.5 w-3.5" aria-hidden="true" />
          QNX Causal Consequence Analysis
        </div>
        <ul className="space-y-1 text-[9px] text-gray-200">
          <li>• {outcome.qnxExplanations.whyScoreChanged}</li>
          <li>• {outcome.qnxExplanations.whyRiskChanged}</li>
          <li>• {outcome.qnxExplanations.whyRecommendationChanged}</li>
          <li>• {outcome.qnxExplanations.whyMissionHealthChanged}</li>
        </ul>
      </section>
    </div>
  );
}
