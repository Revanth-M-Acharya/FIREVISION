import { Radio, Server } from 'lucide-react';
import type { MissionIntelligenceGrid } from './advisorTypes';

interface MissionSummaryCardProps {
  readonly missionIntelligence: MissionIntelligenceGrid;
  readonly radioSummary: readonly string[];
}

export function MissionSummaryCard({ missionIntelligence, radioSummary }: MissionSummaryCardProps) {
  const rows: readonly { label: string; value: string }[] = [
    { label: 'Incident Severity', value: missionIntelligence.incidentSeverity },
    { label: 'Mission Progress', value: `${missionIntelligence.missionProgressPct}%` },
    { label: 'Civilian Status', value: missionIntelligence.civilianStatus },
    { label: 'Responder Status', value: missionIntelligence.responderStatus },
    { label: 'Building Integrity', value: `${missionIntelligence.buildingIntegrityPct}%` },
    { label: 'QNX Determinism', value: missionIntelligence.systemHealth },
    { label: 'Hazard Spread', value: missionIntelligence.hazardSpread },
    { label: 'Evacuation', value: `${missionIntelligence.evacuationPct}%` },
    { label: 'Power Grid', value: missionIntelligence.powerGrid },
    { label: 'Water Supply', value: missionIntelligence.waterSupply },
    { label: 'HVAC Status', value: missionIntelligence.hvacStatus },
    { label: 'Fire Doors', value: missionIntelligence.fireDoors },
    { label: 'Sensor Health', value: missionIntelligence.sensorHealth },
    { label: 'Comm Health', value: missionIntelligence.communicationHealth }
  ];

  return (
    <div className="space-y-2.5">
      {/* 14-Point Mission Intelligence Grid */}
      <section className="rounded-sm border border-[#2b313d] bg-[#101319] p-2.5">
        <div className="mb-1.5 flex items-center gap-1.5 border-b border-[#1f242e] pb-1 font-mono text-[10px] font-bold uppercase tracking-wider text-gray-200">
          <Server className="h-3.5 w-3.5 text-emerald-400" aria-hidden="true" />
          Mission Summary Intelligence
        </div>

        <div className="grid grid-cols-2 gap-1.5 font-mono text-[9px] sm:grid-cols-3">
          {rows.map((item) => (
            <div
              key={item.label}
              className="rounded-sm border border-[#222833] bg-[#0b0d12] px-2 py-1"
            >
              <div className="text-[8px] uppercase text-gray-400">{item.label}</div>
              <div className="truncate font-bold text-gray-100">{item.value}</div>
            </div>
          ))}
        </div>
      </section>

      {/* Latest Radio Intelligence Summary */}
      <section className="rounded-sm border border-[#2b313d] bg-[#101319] p-2.5">
        <div className="mb-1.5 flex items-center gap-1.5 font-mono text-[10px] font-bold uppercase tracking-wider text-gray-200">
          <Radio className="h-3.5 w-3.5 text-amber-400" aria-hidden="true" />
          Latest Radio Intelligence Summary
        </div>
        <ul className="space-y-1 font-mono text-[9px] text-gray-300">
          {radioSummary.map((line, idx) => (
            <li key={idx} className="rounded-sm border border-[#222833] bg-[#0b0d12] px-2 py-1">
              {line}
            </li>
          ))}
        </ul>
      </section>
    </div>
  );
}
