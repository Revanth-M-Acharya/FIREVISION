import { memo } from 'react';
import { Radio, Shield } from 'lucide-react';
import { formatDurationSeconds } from '../../utils/formatters';
import type { TabletMissionStatus } from './tabletSyncSelectors';

interface TabletHeaderBarProps {
  readonly scenarioTitle: string;
  readonly missionStatus: TabletMissionStatus;
  readonly feedStatus: string;
  readonly activeFloorLabel: string;
  readonly commanderName: string;
  readonly missionElapsedS: number;
  readonly timestampMs: number;
  readonly chapterIndex?: number;
  readonly totalChapters?: number;
}

export const TabletHeaderBar = memo(function TabletHeaderBar({
  scenarioTitle,
  missionStatus,
  feedStatus,
  commanderName,
  missionElapsedS
}: TabletHeaderBarProps) {
  const modeColor =
    missionStatus === 'SUPPRESSION' ||
    missionStatus === 'CONTAINMENT' ||
    missionStatus === 'EVACUATION'
      ? 'border-red-600/80 bg-red-950 text-red-200'
      : missionStatus === 'HAZARD DETECTED' ||
          missionStatus === 'ACTIVE' ||
          missionStatus === 'SEARCH' ||
          missionStatus === 'RESCUE'
        ? 'border-amber-600/80 bg-amber-950 text-amber-200'
        : missionStatus === 'RECOVERY' || missionStatus === 'MISSION COMPLETE'
          ? 'border-emerald-700/80 bg-emerald-950 text-emerald-200'
          : 'border-[#323946] bg-[#161920] text-gray-200';

  const feedOk = feedStatus === 'Nominal';

  return (
    <header
      aria-label="Commander Tablet Hardware Header"
      className="flex items-center justify-between gap-4 border-b border-[#2b313d] bg-gradient-to-b from-[#0f131a] to-[#0a0c10] px-4 py-2.5 text-xs shadow-[inset_0_1px_0_rgba(255,255,255,0.05)]"
    >
      {/* Left: Project FireVision + Scenario + Status */}
      <div className="flex min-w-0 items-center gap-3">
        <div className="flex shrink-0 items-center gap-2 font-semibold tracking-wide text-white">
          <Shield className="h-4 w-4 text-red-500" aria-hidden="true" />
          <span>PROJECT FIREVISION</span>
        </div>
        <span className="hidden shrink-0 font-mono text-[11px] text-blue-400 sm:inline">
          QNX Neutrino RTOS
        </span>
        <span className="truncate font-medium text-gray-200">{scenarioTitle}</span>
        <span
          className={`shrink-0 rounded border px-2 py-0.5 font-mono text-[11px] font-semibold uppercase ${modeColor}`}
        >
          {missionStatus}
        </span>
      </div>

      {/* Right: Mission Timer, Connection Status & Commander */}
      <div className="flex shrink-0 items-center gap-4 font-mono text-xs tabular-nums text-gray-300">
        <span title="Mission Elapsed Time" className="text-sm font-bold text-white">
          {formatDurationSeconds(missionElapsedS)}
        </span>
        <span
          className={`inline-flex items-center gap-1.5 rounded px-2 py-0.5 text-[11px] ${
            feedOk ? 'bg-emerald-950/60 text-emerald-300' : 'bg-amber-950/60 text-amber-300'
          }`}
          title="Telemetry Connection Status"
        >
          <Radio className="h-3.5 w-3.5" aria-hidden="true" />
          {feedStatus}
        </span>
        <span className="hidden text-gray-200 md:inline">{commanderName}</span>
      </div>
    </header>
  );
});
