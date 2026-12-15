import { Users } from 'lucide-react';
import type { FloorNavigatorSummary } from './tabletTypes';

interface MiniBuildingNavigatorProps {
  readonly floorSummaries: readonly FloorNavigatorSummary[];
  readonly selectedFloorId: number;
  readonly originZone: string;
  readonly onSelectFloor: (floorId: number) => void;
}

export function MiniBuildingNavigator({
  floorSummaries,
  selectedFloorId,
  originZone,
  onSelectFloor
}: MiniBuildingNavigatorProps) {
  return (
    <aside
      aria-label="Mini Building Navigator"
      className="flex flex-col bg-[#111318] lg:border-r lg:border-[#232834]"
    >
      <div className="px-3 py-2.5">
        <div className="text-xs font-semibold uppercase tracking-wider text-gray-300">Floors</div>
        <div className="mt-0.5 truncate text-xs text-gray-400" title={originZone}>
          {originZone}
        </div>
      </div>

      {/* Simple Floor List with Contextual Expand on Selection */}
      <div className="grid grid-cols-2 gap-2 px-3 pb-3 sm:grid-cols-4">
        {floorSummaries.map((fl) => {
          const isCurrent = fl.floorId === selectedFloorId;
          return (
            <button
              key={fl.floorId}
              type="button"
              onClick={() => onSelectFloor(fl.floorId)}
              aria-label={`Select Floor ${fl.label}`}
              aria-pressed={isCurrent}
              className={`w-full rounded px-2.5 py-2 text-left transition-colors ${
                isCurrent
                  ? 'bg-[#1a2436] text-white'
                  : 'bg-[#151820] text-gray-300 hover:bg-[#191d27]'
              }`}
            >
              <div className="flex items-center justify-between gap-2 text-xs">
                <span className="flex items-center gap-1.5 font-semibold">
                  <span>F{fl.label}</span>
                  {fl.hasIncident && <span aria-label="Incident active">🔴</span>}
                </span>
                <span className="inline-flex items-center gap-1 font-mono text-xs text-gray-400 tabular-nums">
                  <Users className="h-3 w-3 text-blue-400" aria-hidden="true" />
                  {fl.firefighterCount}
                </span>
              </div>

              {isCurrent && (
                <div className="mt-1 flex items-center justify-between text-[11px] text-gray-400">
                  <span>{fl.roomCount} rooms</span>
                  <span>{fl.evacCount} exits</span>
                </div>
              )}
            </button>
          );
        })}
      </div>
    </aside>
  );
}
