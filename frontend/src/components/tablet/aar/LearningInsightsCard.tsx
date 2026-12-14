import { ArrowUpRight, CheckCircle2 } from 'lucide-react';
import type { LearningInsightsOutput } from './LearningInsightsEngine';

interface LearningInsightsCardProps {
  readonly insights: LearningInsightsOutput;
}

export function LearningInsightsCard({ insights }: LearningInsightsCardProps) {
  return (
    <div className="grid grid-cols-1 gap-2.5 font-mono sm:grid-cols-2">
      <section className="rounded-sm border border-emerald-700/60 bg-[#0d1612] p-2.5">
        <div className="mb-1.5 flex items-center gap-1.5 border-b border-emerald-900/60 pb-1 text-[10px] font-bold uppercase tracking-wider text-emerald-300">
          <CheckCircle2 className="h-3.5 w-3.5" aria-hidden="true" />
          Top 5 Command Strengths
        </div>
        <ul className="space-y-1 text-[9px] text-emerald-100">
          {insights.strengths.map((s, idx) => (
            <li key={idx}>+ {s}</li>
          ))}
        </ul>
      </section>

      <section className="rounded-sm border border-amber-700/60 bg-[#16120c] p-2.5">
        <div className="mb-1.5 flex items-center gap-1.5 border-b border-amber-900/60 pb-1 text-[10px] font-bold uppercase tracking-wider text-amber-300">
          <ArrowUpRight className="h-3.5 w-3.5" aria-hidden="true" />
          Top 5 Tactical Improvements
        </div>
        <ul className="space-y-1 text-[9px] text-amber-100">
          {insights.improvements.map((imp, idx) => (
            <li key={idx}>• {imp}</li>
          ))}
        </ul>
      </section>
    </div>
  );
}
