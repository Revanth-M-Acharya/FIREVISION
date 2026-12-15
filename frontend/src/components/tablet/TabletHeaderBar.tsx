import { memo, useEffect, useState } from 'react';
import { BatteryCharging, Radio, Shield, Wifi } from 'lucide-react';
import { formatDurationSeconds, formatUtcTimestamp } from '../../utils/formatters';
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
  activeFloorLabel,
  commanderName,
  missionElapsedS,
  timestampMs,
  chapterIndex = 0,
  totalChapters = 10
}: TabletHeaderBarProps) {
  const [realTimeLabel, setRealTimeLabel] = useState(() =>
    new Date().toLocaleTimeString([], { hour12: false })
  );

  useEffect(() => {
    const id = window.setInterval(() => {
      setRealTimeLabel(new Date().toLocaleTimeString([], { hour12: false }));
    }, 1000);
    return () => window.clearInterval(id);
  }, []);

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
      className="flex flex-wrap items-center justify-between gap-2 border-b border-[#2b313d] bg-gradient-to-b from-[#0f131a] to-[#0a0c10] px-3 py-2 text-[11px] shadow-[inset_0_1px_0_rgba(255,255,255,0.05)]"
    >
      {/* Left Brand + RTOS + Scenario */}
      <div className="flex flex-wrap items-center gap-2">
        <div className="flex items-center gap-1.5 font-semibold tracking-wider text-white">
          <Shield className="h-3.5 w-3.5 text-red-500" aria-hidden="true" />
          <span>PROJECT FIREVISION</span>
        </div>
        <span className="border-l border-[#2b313d] pl-2 font-mono text-[10px] text-blue-400">
          QNX Neutrino RTOS
        </span>
        <span className="border-l border-[#2b313d] pl-2 font-medium text-gray-200">
          {scenarioTitle}
        </span>
        <span
          className={`rounded-sm border px-1.5 py-0.5 font-mono text-[10px] font-semibold uppercase ${modeColor}`}
        >
          {missionStatus}
        </span>
      </div>

      {/* Center / Right Synchronized Clocks & Industrial Status */}
      <div className="flex flex-wrap items-center gap-2.5 font-mono text-[10px] tabular-nums text-gray-300">
        <span title="Mission Elapsed Time">
          MISSION <strong className="text-white">{formatDurationSeconds(missionElapsedS)}</strong>
        </span>
        <span className="border-l border-[#2b313d] pl-2" title="Scenario Phase">
          SCENARIO{' '}
          <strong className="text-blue-300">
            CH {String(chapterIndex + 1).padStart(2, '0')}/{totalChapters}
          </strong>
        </span>
        <span
          className="hidden border-l border-[#2b313d] pl-2 sm:inline"
          title="Wall Clock Local Time"
        >
          REAL <strong className="text-gray-100">{realTimeLabel}</strong>
        </span>
        <span className="border-l border-[#2b313d] pl-2">
          FLOOR <strong className="text-amber-400">{activeFloorLabel}</strong>
        </span>
        <span className="hidden border-l border-[#2b313d] pl-2 md:inline">
          CMD <strong className="text-white">{commanderName}</strong>
        </span>
        <span
          className="hidden border-l border-[#2b313d] pl-2 xl:inline"
          title="Snapshot Timestamp"
        >
          {formatUtcTimestamp(timestampMs)}
        </span>

        {/* Connection + Signal + Battery */}
        <span
          className={`inline-flex items-center gap-1 rounded-sm border px-1.5 py-0.5 ${
            feedOk
              ? 'border-emerald-700/70 bg-emerald-950/60 text-emerald-300'
              : 'border-amber-700/70 bg-amber-950/60 text-amber-300'
          }`}
          title="Telemetry Feed Synchronization"
        >
          <Radio className="h-3 w-3" aria-hidden="true" />
          {feedStatus}
        </span>

        <span
          className="inline-flex items-center gap-1 text-emerald-400"
          title="QNX Mesh Signal Strength"
        >
          <Wifi className="h-3 w-3" aria-hidden="true" />
          -62 dBm
        </span>

        <span
          className="inline-flex items-center gap-1 text-gray-200"
          title="Rugged Tablet Power Status"
        >
          <BatteryCharging className="h-3.5 w-3.5 text-emerald-400" aria-hidden="true" />
          94%
        </span>
      </div>
    </header>
  );
});
