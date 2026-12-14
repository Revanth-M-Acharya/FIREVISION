import { Shield } from 'lucide-react';
import type { CommanderCertificationStatus } from './CertificationEngine';

interface MissionCertificationProps {
  readonly certification: CommanderCertificationStatus;
  readonly commanderName: string;
}

export function MissionCertification({ certification, commanderName }: MissionCertificationProps) {
  return (
    <section className="rounded-sm border border-blue-700/60 bg-[#0d121a] p-2.5 font-mono">
      <div className="mb-1.5 flex flex-wrap items-center justify-between gap-2 border-b border-[#1f2937] pb-1 text-[10px]">
        <div className="flex items-center gap-1.5 font-bold uppercase tracking-wider text-blue-300">
          <Shield className="h-3.5 w-3.5 text-emerald-400" aria-hidden="true" />
          ICS Commander Certification Level
        </div>
        <span className="rounded-sm border border-emerald-500/70 bg-emerald-950/60 px-2 py-0.5 text-[9px] font-bold text-emerald-200">
          {certification.currentLevel}
        </span>
      </div>

      <div className="text-[9px] text-gray-200">
        Commander: <span className="font-bold text-white">{commanderName}</span> • Cumulative ICS
        Credit: <span className="font-bold text-blue-300">{certification.cumulativePoints}</span>
      </div>

      <div className="mt-2">
        <div className="flex justify-between text-[8px] text-gray-400">
          <span>RANK PROGRESSION</span>
          <span>
            {certification.nextLevel
              ? `Next: ${certification.nextLevel} (${certification.nextLevelThreshold} pts)`
              : 'Maximum Master Rank Reached'}
          </span>
        </div>
        <div className="mt-1 h-1.5 w-full overflow-hidden rounded-sm bg-[#1c222e]">
          <div
            className="h-full bg-blue-500 transition-all duration-300"
            style={{ width: `${certification.progressToNextPct}%` }}
          />
        </div>
      </div>
    </section>
  );
}
