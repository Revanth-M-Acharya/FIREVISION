import { formatDurationSeconds } from '../../utils/formatters';

interface TabletStatusBarProps {
  readonly missionElapsedS: number;
  readonly tick: number;
  readonly chapterIndex: number;
  readonly totalChapters: number;
  readonly storyProgressPct: number;
  readonly playing: boolean;
  readonly threatLevel: string;
  readonly qnxStatus: string;
  readonly snapshotVersion: number;
}

export function TabletStatusBar({
  missionElapsedS,
  tick,
  chapterIndex,
  totalChapters,
  storyProgressPct,
  playing,
  threatLevel,
  qnxStatus,
  snapshotVersion
}: TabletStatusBarProps) {
  return (
    <footer
      role="status"
      aria-label="Commander Tablet Synchronization Status Bar"
      className="flex flex-wrap items-center justify-between gap-2 border-t border-[#2b313d] bg-[#08090c] px-3 py-1.5 font-mono text-[10px] tabular-nums text-gray-300"
    >
      <div className="flex flex-wrap items-center gap-3">
        <span>
          MISSION <strong className="text-white">{formatDurationSeconds(missionElapsedS)}</strong>
        </span>
        <span className="border-l border-[#262c37] pl-2.5">
          TICK <strong className="text-blue-400">{tick.toFixed(1)}</strong>
        </span>
        <span className="border-l border-[#262c37] pl-2.5">
          CHAPTER{' '}
          <strong className="text-white">
            {String(chapterIndex + 1).padStart(2, '0')}/{totalChapters}
          </strong>
        </span>
        <span className="border-l border-[#262c37] pl-2.5">
          PROGRESS <strong className="text-amber-400">{storyProgressPct}%</strong>
        </span>
      </div>

      <div className="flex flex-wrap items-center gap-2.5">
        <span
          className={`inline-flex items-center gap-1 rounded-sm border px-1.5 py-0.5 text-[9px] font-bold uppercase ${
            playing
              ? 'border-emerald-700 bg-emerald-950 text-emerald-300'
              : 'border-amber-700 bg-amber-950 text-amber-300'
          }`}
        >
          <span
            className={`h-1.5 w-1.5 rounded-full ${playing ? 'animate-pulse bg-emerald-400' : 'bg-amber-400'}`}
          />
          {playing ? 'PLAYING' : 'PAUSED'}
        </span>

        <span className="border-l border-[#262c37] pl-2.5">
          EMERGENCY{' '}
          <strong
            className={
              threatLevel === 'Critical'
                ? 'text-red-400'
                : threatLevel === 'Elevated'
                  ? 'text-amber-400'
                  : 'text-emerald-400'
            }
          >
            {threatLevel.toUpperCase()}
          </strong>
        </span>

        <span className="hidden border-l border-[#262c37] pl-2.5 md:inline">
          QNX <strong className="text-emerald-400">{qnxStatus}</strong>
        </span>

        <span className="border-l border-[#262c37] pl-2.5 text-emerald-400">
          SYNC LOCKED • v{snapshotVersion}
        </span>
      </div>
    </footer>
  );
}
