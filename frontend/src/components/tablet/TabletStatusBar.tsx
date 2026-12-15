import { memo } from 'react';
import { formatDurationSeconds } from '../../utils/formatters';
import type { TabletEmergencyLevel } from './tabletSyncSelectors';

interface TabletStatusBarProps {
  readonly missionElapsedS: number;
  readonly tick: number;
  readonly chapterIndex: number;
  readonly totalChapters: number;
  readonly storyProgressPct: number;
  readonly playing: boolean;
  readonly emergencyLevel: TabletEmergencyLevel;
  readonly qnxStatus: string;
  readonly snapshotVersion: number;
  readonly fps: number;
}

export const TabletStatusBar = memo(function TabletStatusBar({
  missionElapsedS,
  tick,
  chapterIndex,
  totalChapters,
  storyProgressPct,
  playing,
  emergencyLevel,
  qnxStatus,
  snapshotVersion,
  fps
}: TabletStatusBarProps) {
  const emergencyClass =
    emergencyLevel === 'CRITICAL' || emergencyLevel === 'RED'
      ? 'text-red-400'
      : emergencyLevel === 'ORANGE' || emergencyLevel === 'YELLOW'
        ? 'text-amber-400'
        : 'text-emerald-400';

  return (
    <footer
      role="status"
      aria-label="Commander Tablet Synchronization Status Bar"
      className="flex flex-wrap items-center justify-between gap-2 border-t border-[#2b313d] bg-gradient-to-b from-[#0b0d12] to-[#07080b] px-3 py-1.5 font-mono text-[10px] tabular-nums text-gray-300 shadow-[inset_0_1px_0_rgba(255,255,255,0.04)]"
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
          LEVEL{' '}
          <strong
            className={`${emergencyClass} ${emergencyLevel === 'CRITICAL' ? 'animate-pulse' : ''}`}
          >
            {emergencyLevel}
          </strong>
        </span>

        <span className="hidden border-l border-[#262c37] pl-2.5 md:inline">
          QNX <strong className="text-emerald-400">{qnxStatus}</strong>
        </span>

        <span className="hidden border-l border-[#262c37] pl-2.5 lg:inline">
          <strong className="text-gray-200">{fps} FPS</strong>
        </span>

        <span className="border-l border-[#262c37] pl-2.5 text-emerald-400">
          SYNC LOCKED • v{snapshotVersion}
        </span>
      </div>
    </footer>
  );
});
