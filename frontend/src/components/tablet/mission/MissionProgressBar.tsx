interface MissionProgressBarProps {
  readonly overallProgressPct: number;
  readonly completedCount: number;
  readonly totalCount: number;
  readonly failedCount: number;
  readonly totalScoreDelta: number;
}

export function MissionProgressBar({
  overallProgressPct,
  completedCount,
  totalCount,
  failedCount,
  totalScoreDelta
}: MissionProgressBarProps) {
  return (
    <section className="rounded-sm border border-[#2b313d] bg-[#101319] p-2.5 font-mono">
      <div className="mb-1 flex flex-wrap items-center justify-between gap-2 text-[10px]">
        <span className="font-bold uppercase tracking-wider text-gray-200">
          Overall Mission Progression
        </span>
        <div className="flex items-center gap-2 text-[9px]">
          <span className="text-emerald-300">
            {completedCount}/{totalCount} Done
          </span>
          {failedCount > 0 && <span className="text-red-400">{failedCount} Failed/Expired</span>}
          <span
            className={`rounded-sm border px-1.5 py-0.5 font-bold ${
              totalScoreDelta >= 0
                ? 'border-emerald-700/70 bg-emerald-950/40 text-emerald-300'
                : 'border-red-700/70 bg-red-950/40 text-red-300'
            }`}
          >
            SCORE {totalScoreDelta >= 0 ? `+${totalScoreDelta}` : totalScoreDelta}
          </span>
        </div>
      </div>

      <div className="h-2 w-full overflow-hidden rounded-sm bg-[#1c222e]">
        <div
          className="h-full bg-emerald-500 transition-all duration-300"
          style={{ width: `${Math.max(2, Math.min(100, overallProgressPct))}%` }}
        />
      </div>
      <div className="mt-1 flex justify-between text-[9px] text-gray-400">
        <span>SYNCHRONIZED WITH QNX STORYCLOCK & COMMANDER AUTHORITY</span>
        <span className="font-bold text-gray-100">{overallProgressPct}%</span>
      </div>
    </section>
  );
}
