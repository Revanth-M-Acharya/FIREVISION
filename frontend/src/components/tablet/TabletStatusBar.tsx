import { memo } from 'react';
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
  storyProgressPct,
  playing,
  emergencyLevel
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
      className="flex items-center justify-between gap-4 border-t border-[#232834] bg-[#090b0f] px-4 py-2 font-mono text-xs tabular-nums text-gray-300"
    >
      <div className="flex items-center gap-3">
        <span
          className={`inline-flex items-center gap-1.5 rounded px-2 py-0.5 text-[11px] font-bold uppercase ${
            playing ? 'bg-emerald-950/70 text-emerald-300' : 'bg-amber-950/70 text-amber-300'
          }`}
        >
          <span
            className={`h-2 w-2 rounded-full ${playing ? 'animate-pulse bg-emerald-400' : 'bg-amber-400'}`}
          />
          {playing ? 'PLAYING' : 'PAUSED'}
        </span>

        <div className="flex items-center gap-2">
          <div className="h-1.5 w-24 overflow-hidden rounded-full bg-[#1a1f28]">
            <div
              className="fv-progress-fill bg-blue-500"
              style={{ width: `${storyProgressPct}%` }}
            />
          </div>
          <span className="text-[11px] text-gray-400">{storyProgressPct}%</span>
        </div>
      </div>

      <div className="flex items-center gap-2">
        <span className="text-[11px] text-gray-400">THREAT</span>
        <strong className={`text-xs font-semibold ${emergencyClass}`}>{emergencyLevel}</strong>
      </div>
    </footer>
  );
});
