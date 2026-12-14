import { FileCheck2 } from 'lucide-react';

export interface BootMissionPackageInfo {
  readonly missionName: string;
  readonly threatLevel: string;
  readonly incidentType: string;
  readonly weather: string;
  readonly initialResponders: number;
  readonly buildingOccupancy: number;
  readonly durationEstimate: string;
  readonly primaryObjectives: readonly string[];
  readonly secondaryObjectives: readonly string[];
}

interface MissionPackageCardProps {
  readonly pkg: BootMissionPackageInfo;
}

export function MissionPackageCard({ pkg }: MissionPackageCardProps) {
  return (
    <div
      aria-label="Mission Package Briefing"
      className="rounded-sm border border-blue-700/60 bg-[#0d121a] p-3 font-mono text-[9px]"
    >
      <div className="mb-2 flex items-center justify-between border-b border-[#1f2937] pb-1 text-[10px]">
        <div className="flex items-center gap-1.5 font-bold uppercase tracking-wider text-blue-300">
          <FileCheck2 className="h-3.5 w-3.5 text-emerald-400" aria-hidden="true" />
          MISSION PACKAGE RECEIVED
        </div>
        <span className="rounded-sm border border-red-600/70 bg-red-950/60 px-1.5 py-0.5 text-[8px] font-bold text-red-200">
          THREAT {pkg.threatLevel}
        </span>
      </div>

      <div className="grid grid-cols-2 gap-1.5 sm:grid-cols-3">
        <div>
          <span className="text-gray-400">MISSION: </span>
          <strong className="text-white">{pkg.missionName}</strong>
        </div>
        <div>
          <span className="text-gray-400">TYPE: </span>
          <span className="text-gray-200">{pkg.incidentType}</span>
        </div>
        <div>
          <span className="text-gray-400">WEATHER: </span>
          <span className="text-gray-200">{pkg.weather}</span>
        </div>
        <div>
          <span className="text-gray-400">RESPONDERS: </span>
          <span className="text-emerald-300">{pkg.initialResponders} Ready</span>
        </div>
        <div>
          <span className="text-gray-400">OCCUPANCY: </span>
          <span className="text-amber-300">{pkg.buildingOccupancy} Civilians</span>
        </div>
        <div>
          <span className="text-gray-400">EST DURATION: </span>
          <span className="text-blue-200">{pkg.durationEstimate}</span>
        </div>
      </div>

      <div className="mt-2 grid grid-cols-1 gap-2 border-t border-[#1f2937] pt-2 sm:grid-cols-2">
        <div>
          <div className="text-[8px] font-bold uppercase text-emerald-300">Primary Objectives</div>
          <ul className="mt-0.5 space-y-0.5 text-gray-200">
            {pkg.primaryObjectives.map((o, i) => (
              <li key={i}>• {o}</li>
            ))}
          </ul>
        </div>
        <div>
          <div className="text-[8px] font-bold uppercase text-blue-300">Secondary Objectives</div>
          <ul className="mt-0.5 space-y-0.5 text-gray-300">
            {pkg.secondaryObjectives.map((o, i) => (
              <li key={i}>• {o}</li>
            ))}
          </ul>
        </div>
      </div>
    </div>
  );
}
