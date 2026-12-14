import { Activity, Droplets } from 'lucide-react';
import type { CommandQualityMetrics } from './CommandQualityEngine';
import type { LiveConsequenceMetrics } from './OutcomeEngine';
import type { ResourceImpactMetrics } from './ResourceAnalysisEngine';

interface PerformanceMetricsProps {
  readonly liveMetrics: LiveConsequenceMetrics;
  readonly commandQuality: CommandQualityMetrics;
  readonly resources: ResourceImpactMetrics;
}

export function PerformanceMetrics({
  liveMetrics,
  commandQuality,
  resources
}: PerformanceMetricsProps) {
  const liveBars: readonly { label: string; value: number }[] = [
    { label: 'Mission Success', value: liveMetrics.missionSuccessPct },
    { label: 'Building Stability', value: liveMetrics.buildingStabilityPct },
    { label: 'Responder Safety', value: liveMetrics.responderSafetyPct },
    { label: 'Civilian Safety', value: liveMetrics.civilianSafetyPct },
    { label: 'Hazard Containment', value: liveMetrics.hazardContainmentPct },
    { label: 'Command Confidence', value: liveMetrics.commandConfidencePct }
  ];

  const qualityRows: readonly { label: string; value: string }[] = [
    { label: 'Decision Timing', value: `${commandQuality.decisionTimingPct}%` },
    { label: 'Correct Team', value: `${commandQuality.correctTeamPct}%` },
    { label: 'Correct Priority', value: `${commandQuality.correctPriorityPct}%` },
    { label: 'Correct Order', value: `${commandQuality.correctOrderPct}%` },
    { label: 'Correct Resource', value: `${commandQuality.correctResourcePct}%` },
    { label: 'Avg Response', value: `${commandQuality.avgResponseTimeS}s` },
    { label: 'Missed / Expired', value: `${commandQuality.missedOpportunitiesCount}` },
    { label: 'Tactical Quality', value: `${commandQuality.overallTacticalQualityPct}%` }
  ];

  return (
    <div className="space-y-2.5 font-mono">
      {/* Live 6-Metric Bars */}
      <section className="rounded-sm border border-[#2b313d] bg-[#101319] p-2.5">
        <div className="mb-2 flex items-center gap-1.5 border-b border-[#1f242e] pb-1 text-[10px] font-bold uppercase tracking-wider text-gray-200">
          <Activity className="h-3.5 w-3.5 text-emerald-400" aria-hidden="true" />
          Live Consequence & Safety Metrics
        </div>
        <div className="grid grid-cols-1 gap-2 sm:grid-cols-2">
          {liveBars.map((bar) => (
            <div key={bar.label} className="rounded-sm border border-[#222833] bg-[#0b0d12] p-1.5">
              <div className="flex items-center justify-between text-[9px]">
                <span className="text-gray-300">{bar.label}</span>
                <span className="font-bold text-gray-100">{bar.value}%</span>
              </div>
              <div className="mt-1 h-1.5 w-full overflow-hidden rounded-sm bg-[#1c222e]">
                <div
                  className={`h-full transition-all duration-300 ${
                    bar.value >= 75
                      ? 'bg-emerald-500'
                      : bar.value >= 50
                        ? 'bg-amber-500'
                        : 'bg-red-500'
                  }`}
                  style={{ width: `${bar.value}%` }}
                />
              </div>
            </div>
          ))}
        </div>
      </section>

      {/* Command Quality Evaluation */}
      <section className="rounded-sm border border-[#2b313d] bg-[#101319] p-2.5">
        <div className="mb-1.5 border-b border-[#1f242e] pb-1 text-[10px] font-bold uppercase tracking-wider text-gray-200">
          Command Quality Evaluation
        </div>
        <div className="grid grid-cols-2 gap-1.5 text-[9px] sm:grid-cols-4">
          {qualityRows.map((row) => (
            <div
              key={row.label}
              className="rounded-sm border border-[#222833] bg-[#0b0d12] px-2 py-1"
            >
              <div className="text-[8px] uppercase text-gray-400">{row.label}</div>
              <div className="font-bold text-gray-100">{row.value}</div>
            </div>
          ))}
        </div>
      </section>

      {/* Resource Consumption & Responder Fatigue Effects */}
      <section className="rounded-sm border border-[#2b313d] bg-[#101319] p-2.5">
        <div className="mb-1.5 flex items-center gap-1.5 border-b border-[#1f242e] pb-1 text-[10px] font-bold uppercase tracking-wider text-gray-200">
          <Droplets className="h-3.5 w-3.5 text-blue-400" aria-hidden="true" />
          Resource Consumption & Mission Capacity
        </div>
        <div className="grid grid-cols-2 gap-1.5 text-[9px] sm:grid-cols-4">
          <div className="rounded-sm border border-[#222833] bg-[#0b0d12] px-2 py-1">
            <div className="text-[8px] text-gray-400">SCBA USAGE</div>
            <div className="font-bold text-gray-100">{resources.scbaUsagePct}%</div>
          </div>
          <div className="rounded-sm border border-[#222833] bg-[#0b0d12] px-2 py-1">
            <div className="text-[8px] text-gray-400">MEDICAL KITS</div>
            <div className="font-bold text-gray-100">{resources.medicalKitsUsed} used</div>
          </div>
          <div className="rounded-sm border border-[#222833] bg-[#0b0d12] px-2 py-1">
            <div className="text-[8px] text-gray-400">WATER / FOAM</div>
            <div className="font-bold text-gray-100">
              {resources.waterUsageL}L / {resources.foamUsageL}L
            </div>
          </div>
          <div className="rounded-sm border border-[#222833] bg-[#0b0d12] px-2 py-1">
            <div className="text-[8px] text-gray-400">PERSONNEL AVAIL</div>
            <div className="font-bold text-emerald-300">{resources.personnelAvailabilityPct}%</div>
          </div>
          <div className="rounded-sm border border-[#222833] bg-[#0b0d12] px-2 py-1">
            <div className="text-[8px] text-gray-400">RESPONDER FATIGUE</div>
            <div className="font-bold text-amber-300">{resources.responderFatiguePct}%</div>
          </div>
          <div className="rounded-sm border border-[#222833] bg-[#0b0d12] px-2 py-1 sm:col-span-3">
            <div className="text-[8px] text-gray-400">REMAINING MISSION CAPACITY</div>
            <div className="font-bold text-blue-300">{resources.missionCapacityPct}%</div>
          </div>
        </div>
      </section>
    </div>
  );
}
