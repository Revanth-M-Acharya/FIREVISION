import type { CategoryScoreSet } from './MissionScoringEngine';

interface PerformanceBreakdownProps {
  readonly categoryScores: CategoryScoreSet;
}

export function PerformanceBreakdown({ categoryScores }: PerformanceBreakdownProps) {
  const rows: readonly { label: string; score: number }[] = [
    { label: 'Life Safety', score: categoryScores.lifeSafety },
    { label: 'Hazard Containment', score: categoryScores.hazardContainment },
    { label: 'Evacuation', score: categoryScores.evacuation },
    { label: 'Fire Suppression', score: categoryScores.fireSuppression },
    { label: 'Medical', score: categoryScores.medical },
    { label: 'Command', score: categoryScores.command },
    { label: 'Communication', score: categoryScores.communication },
    { label: 'Resource Management', score: categoryScores.resourceManagement },
    { label: 'Decision Timing', score: categoryScores.decisionTiming },
    { label: 'Situation Awareness', score: categoryScores.situationAwareness }
  ];

  return (
    <section className="rounded-sm border border-[#2b313d] bg-[#101319] p-2.5 font-mono">
      <div className="mb-2 border-b border-[#1f242e] pb-1 text-[10px] font-bold uppercase tracking-wider text-gray-200">
        10-Category ICS Performance Breakdown (0–100)
      </div>

      <div className="grid grid-cols-1 gap-1.5 sm:grid-cols-2">
        {rows.map((row) => (
          <div
            key={row.label}
            className="rounded-sm border border-[#222833] bg-[#0b0d12] px-2 py-1.5 text-[9px]"
          >
            <div className="flex items-center justify-between">
              <span className="text-gray-300">{row.label}</span>
              <span className="font-bold text-gray-100">{row.score}/100</span>
            </div>
            <div className="mt-1 h-1.5 w-full overflow-hidden rounded-sm bg-[#1c222e]">
              <div
                className={`h-full transition-all duration-300 ${
                  row.score >= 80
                    ? 'bg-emerald-500'
                    : row.score >= 55
                      ? 'bg-amber-500'
                      : 'bg-red-500'
                }`}
                style={{ width: `${row.score}%` }}
              />
            </div>
          </div>
        ))}
      </div>
    </section>
  );
}
