import { motion } from 'framer-motion';
import { Building2, Cloud, Play, Shield, Users } from 'lucide-react';
import type { MissionBriefingModel } from './guidedGameplayTypes';

interface MissionBriefingCardProps {
  readonly briefing: MissionBriefingModel;
  readonly onBeginMission: () => void;
  readonly onSwitchToClassic?: () => void;
}

export function MissionBriefingCard({
  briefing,
  onBeginMission,
  onSwitchToClassic
}: MissionBriefingCardProps) {
  return (
    <motion.section
      initial={{ opacity: 0, y: 6 }}
      animate={{ opacity: 1, y: 0 }}
      transition={{ duration: 0.18, ease: 'easeOut' }}
      aria-label="Mission Briefing"
      className="flex h-full min-h-0 flex-col justify-between overflow-y-auto bg-[#0b0e14] p-3 font-mono"
    >
      <div className="space-y-2.5">
        {/* Briefing Header */}
        <div className="flex flex-wrap items-center justify-between gap-2 border-b border-[#2b313d] pb-2">
          <div>
            <div className="flex items-center gap-1.5 text-[10px] font-bold uppercase tracking-wider text-blue-300">
              <Shield className="h-3.5 w-3.5 text-emerald-400" aria-hidden="true" />
              QNX Tactical Mission Briefing
            </div>
            <h2 className="mt-0.5 text-sm font-bold text-white">{briefing.missionName}</h2>
          </div>
          <span className="rounded-sm border border-blue-600/70 bg-blue-950/60 px-2 py-0.5 text-[9px] font-bold text-blue-200">
            CMD: {briefing.commanderName}
          </span>
        </div>

        {/* Building & Weather */}
        <div className="grid grid-cols-1 gap-2 text-[9px] sm:grid-cols-2">
          <div className="rounded-sm border border-[#222833] bg-[#10131a] p-2">
            <div className="flex items-center gap-1.5 text-[8px] uppercase text-gray-400">
              <Building2 className="h-3 w-3 text-blue-400" aria-hidden="true" />
              Facility Envelope
            </div>
            <div className="mt-0.5 font-bold text-gray-100">{briefing.buildingName}</div>
            <div className="mt-0.5 text-amber-300">{briefing.knownHazards.join(' • ')}</div>
          </div>
          <div className="rounded-sm border border-[#222833] bg-[#10131a] p-2">
            <div className="flex items-center gap-1.5 text-[8px] uppercase text-gray-400">
              <Cloud className="h-3 w-3 text-emerald-400" aria-hidden="true" />
              Ambient Weather & Assets
            </div>
            <div className="mt-0.5 font-bold text-gray-100">{briefing.weatherLabel}</div>
            <div className="mt-0.5 text-gray-300">
              {briefing.availableResources.slice(0, 2).join(' • ')}
            </div>
          </div>
        </div>

        {/* Initial Team Deployment */}
        <div className="rounded-sm border border-[#222833] bg-[#10131a] p-2 text-[9px]">
          <div className="mb-1 flex items-center gap-1.5 text-[8px] font-bold uppercase text-gray-400">
            <Users className="h-3 w-3 text-blue-400" aria-hidden="true" />
            Initial Team Deployment (7 Human Units)
          </div>
          <div className="grid grid-cols-1 gap-1 sm:grid-cols-2">
            {briefing.initialDeployment.map((d) => (
              <div
                key={d.team}
                className="flex items-center justify-between rounded-sm border border-[#1d222c] bg-[#0b0d12] px-2 py-1"
              >
                <span className="font-bold text-blue-200">{d.team}</span>
                <span className="text-gray-400">{d.sector}</span>
              </div>
            ))}
          </div>
        </div>

        {/* Primary Objectives Preview */}
        <div className="rounded-sm border border-[#222833] bg-[#10131a] p-2 text-[9px]">
          <div className="mb-1 text-[8px] font-bold uppercase text-gray-400">
            Initial Mission Objectives
          </div>
          <ul className="space-y-0.5 text-gray-200">
            {briefing.objectivesPreview.map((obj, idx) => (
              <li key={idx}>
                {idx + 1}. {obj}
              </li>
            ))}
          </ul>
        </div>
      </div>

      {/* Action Footer */}
      <div className="mt-3 flex flex-wrap items-center justify-between gap-2 border-t border-[#2b313d] pt-2.5">
        {onSwitchToClassic && (
          <button
            type="button"
            onClick={onSwitchToClassic}
            className="rounded-sm border border-[#2b313d] bg-[#14171f] px-2.5 py-1.5 text-[9px] text-gray-300 hover:border-blue-500"
          >
            Inspect Tactical Map First
          </button>
        )}
        <button
          type="button"
          onClick={onBeginMission}
          className="ml-auto inline-flex items-center gap-1.5 rounded-sm border border-emerald-500 bg-emerald-600 px-4 py-1.5 text-[10px] font-bold uppercase tracking-wider text-black hover:bg-emerald-500 focus-visible:outline focus-visible:outline-2 focus-visible:outline-emerald-300"
        >
          <Play className="h-3.5 w-3.5 fill-current" aria-hidden="true" />
          BEGIN MISSION
        </button>
      </div>
    </motion.section>
  );
}
