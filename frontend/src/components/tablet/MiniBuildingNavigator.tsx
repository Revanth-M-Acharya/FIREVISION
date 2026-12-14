import { AlertTriangle, Bot, Camera, DoorOpen, Users } from 'lucide-react';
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
      className="flex flex-col border-b border-[#2b313d] bg-[#111318] lg:border-b-0 lg:border-r"
    >
      <div className="border-b border-[#2b313d] bg-[#0d0f14] px-2.5 py-2">
        <div className="text-[10px] font-semibold uppercase tracking-wider text-gray-300">
          Building Navigator
        </div>
        <div className="mt-0.5 truncate font-mono text-[10px] text-amber-400" title={originZone}>
          Origin: {originZone}
        </div>
      </div>

      {/* Building Floor Cross-Section Stack */}
      <div className="flex flex-1 flex-col gap-1.5 overflow-y-auto p-2">
        {floorSummaries.map((fl) => {
          const isCurrent = fl.floorId === selectedFloorId;
          return (
            <button
              key={fl.floorId}
              type="button"
              onClick={() => onSelectFloor(fl.floorId)}
              aria-pressed={isCurrent}
              className={`w-full rounded-sm border p-2 text-left transition-colors ${
                isCurrent
                  ? 'border-blue-500 bg-[#182030]'
                  : fl.hasIncident
                    ? 'border-red-700/80 bg-[#1d1215] hover:border-red-500'
                    : 'border-[#2b313d] bg-[#15181f] hover:border-gray-500'
              }`}
            >
              <div className="flex items-center justify-between gap-1 font-mono text-[10px]">
                <span className="font-bold text-white">
                  FL {fl.label} • {fl.kind}
                </span>
                <span className="text-gray-400">{fl.elevationM}m</span>
              </div>

              {/* Status Indicators: Incident, Restricted, Evacuated, Selected Team, Responder */}
              <div className="mt-1 flex flex-wrap items-center gap-1 font-mono text-[9px]">
                {fl.hasIncident && (
                  <span className="inline-flex items-center gap-0.5 rounded-sm bg-red-950 px-1 py-0.5 text-red-300">
                    <AlertTriangle className="h-2.5 w-2.5 text-red-400" aria-hidden="true" />
                    INCIDENT
                  </span>
                )}
                {fl.isRestricted && (
                  <span className="rounded-sm bg-amber-950 px-1 py-0.5 text-amber-300">
                    RESTRICTED
                  </span>
                )}
                {fl.isEvacuated && (
                  <span className="rounded-sm bg-emerald-950 px-1 py-0.5 text-emerald-300">
                    EVACUATED
                  </span>
                )}
                {fl.hasSelectedTeam && (
                  <span className="inline-flex items-center gap-0.5 rounded-sm bg-blue-950 px-1 py-0.5 text-blue-300">
                    <Users className="h-2.5 w-2.5 text-blue-400" aria-hidden="true" />
                    SEL TEAM
                  </span>
                )}
                {fl.firefighterCount > 0 && !fl.hasSelectedTeam && (
                  <span className="rounded-sm bg-[#162238] px-1 py-0.5 text-blue-300">
                    {fl.firefighterCount} FF
                  </span>
                )}
                {!fl.hasIncident && !fl.isRestricted && !fl.isEvacuated && !fl.hasSelectedTeam && (
                  <span className="rounded-sm bg-[#0c0e12] px-1 py-0.5 text-gray-400">
                    {fl.roomCount} ROOMS
                  </span>
                )}
              </div>

              {/* Per-Floor Tactical Asset Icons (Camera, Robot, Evacuation) */}
              <div className="mt-1.5 flex items-center justify-between border-t border-[#232834] pt-1 font-mono text-[9px] text-gray-300">
                <span className="inline-flex items-center gap-1" title="Cameras on floor">
                  <Camera className="h-2.5 w-2.5 text-blue-400" aria-hidden="true" />
                  {fl.cameraCount}
                </span>
                <span className="inline-flex items-center gap-1" title="Robots / Drones on floor">
                  <Bot className="h-2.5 w-2.5 text-amber-400" aria-hidden="true" />
                  {fl.robotCount}
                </span>
                <span className="inline-flex items-center gap-1" title="Clear evacuation exits">
                  <DoorOpen className="h-2.5 w-2.5 text-emerald-400" aria-hidden="true" />
                  {fl.evacCount}
                </span>
              </div>
            </button>
          );
        })}
      </div>

      {/* Explicit Floor Selector Strip */}
      <div className="border-t border-[#2b313d] bg-[#0d0f14] p-2">
        <div className="mb-1 text-[9px] font-semibold uppercase tracking-wider text-gray-400">
          Floor Selector
        </div>
        <div className="grid grid-cols-3 gap-1">
          {[...floorSummaries]
            .sort((a, b) => a.floorId - b.floorId)
            .map((fl) => {
              const active = fl.floorId === selectedFloorId;
              return (
                <button
                  key={`sel-${fl.floorId}`}
                  type="button"
                  onClick={() => onSelectFloor(fl.floorId)}
                  aria-label={`Select Floor ${fl.label}`}
                  className={`rounded-sm border py-1 font-mono text-[10px] font-semibold transition-colors ${
                    active
                      ? 'border-blue-500 bg-blue-600 text-white'
                      : 'border-[#2b313d] bg-[#161920] text-gray-300 hover:border-gray-500'
                  }`}
                >
                  F{fl.label}
                </button>
              );
            })}
        </div>
      </div>
    </aside>
  );
}
