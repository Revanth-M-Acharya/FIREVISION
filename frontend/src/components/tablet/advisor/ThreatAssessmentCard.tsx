import { AlertTriangle, Flame, ShieldAlert } from 'lucide-react';
import type {
  AdvisorAlertCard,
  AdvisorAlertSeverity,
  AdvisorRiskTier,
  LiveBuildingAnalysis,
  TeamAdvisorEvaluation
} from './advisorTypes';

interface ThreatAssessmentCardProps {
  readonly buildingAnalysis: LiveBuildingAnalysis;
  readonly teamEvaluations: readonly TeamAdvisorEvaluation[];
  readonly alerts: readonly AdvisorAlertCard[];
}

function severityStyle(severity: AdvisorAlertSeverity): string {
  switch (severity) {
    case 'CRITICAL':
      return 'border-red-700/80 bg-[#1a0d10] text-red-200';
    case 'HIGH':
      return 'border-amber-700/80 bg-[#1a130b] text-amber-200';
    case 'WARNING':
      return 'border-amber-600/60 bg-[#15120c] text-amber-300';
    case 'MISSION':
      return 'border-emerald-700/70 bg-[#0d1612] text-emerald-200';
    case 'INFO':
    default:
      return 'border-blue-700/70 bg-[#0d131d] text-blue-200';
  }
}

function tierBadgeStyle(tier: AdvisorRiskTier): string {
  switch (tier) {
    case 'CRITICAL':
      return 'border-red-600/80 bg-red-950/60 text-red-300';
    case 'WARNING':
      return 'border-amber-600/80 bg-amber-950/50 text-amber-300';
    case 'GOOD':
    default:
      return 'border-emerald-600/80 bg-emerald-950/50 text-emerald-300';
  }
}

export function ThreatAssessmentCard({
  buildingAnalysis,
  teamEvaluations,
  alerts
}: ThreatAssessmentCardProps) {
  return (
    <div className="space-y-2.5">
      {/* Live Building Analysis Telemetry */}
      <section className="rounded-sm border border-[#2b313d] bg-[#101319] p-2.5">
        <div className="mb-2 flex items-center justify-between border-b border-[#1f242e] pb-1">
          <div className="flex items-center gap-1.5 font-mono text-[10px] font-bold uppercase tracking-wider text-gray-200">
            <Flame className="h-3.5 w-3.5 text-amber-400" aria-hidden="true" />
            Live Building Hazard Analysis
          </div>
          <span className="font-mono text-[9px] text-gray-400">
            STRUCTURAL {buildingAnalysis.structuralStabilityPct}%
          </span>
        </div>

        <div className="grid grid-cols-3 gap-1.5 font-mono text-[10px] sm:grid-cols-5">
          <div className="rounded-sm border border-[#222833] bg-[#0b0d12] px-2 py-1">
            <div className="text-[8px] uppercase text-gray-400">Fire Output</div>
            <div className="font-bold text-gray-100">{buildingAnalysis.fireGrowthKw} kW</div>
          </div>
          <div className="rounded-sm border border-[#222833] bg-[#0b0d12] px-2 py-1">
            <div className="text-[8px] uppercase text-gray-400">Smoke Spread</div>
            <div className="font-bold text-gray-100">{buildingAnalysis.smokeSpreadPct}%</div>
          </div>
          <div className="rounded-sm border border-[#222833] bg-[#0b0d12] px-2 py-1">
            <div className="text-[8px] uppercase text-gray-400">Gas / CO</div>
            <div className="font-bold text-gray-100">{buildingAnalysis.gasSpreadPpm} ppm</div>
          </div>
          <div className="rounded-sm border border-[#222833] bg-[#0b0d12] px-2 py-1">
            <div className="text-[8px] uppercase text-gray-400">Peak Temp</div>
            <div className="font-bold text-gray-100">{buildingAnalysis.temperatureC}°C</div>
          </div>
          <div className="rounded-sm border border-[#222833] bg-[#0b0d12] px-2 py-1">
            <div className="text-[8px] uppercase text-gray-400">Visibility</div>
            <div className="font-bold text-gray-100">
              {buildingAnalysis.visibilityM.toFixed(1)} m
            </div>
          </div>
          <div className="rounded-sm border border-[#222833] bg-[#0b0d12] px-2 py-1">
            <div className="text-[8px] uppercase text-gray-400">Victim Risk</div>
            <div className="font-bold text-amber-300">{buildingAnalysis.victimRiskPct}%</div>
          </div>
          <div className="rounded-sm border border-[#222833] bg-[#0b0d12] px-2 py-1">
            <div className="text-[8px] uppercase text-gray-400">Responder Risk</div>
            <div className="font-bold text-gray-100">{buildingAnalysis.responderRiskPct}%</div>
          </div>
          <div className="rounded-sm border border-[#222833] bg-[#0b0d12] px-2 py-1">
            <div className="text-[8px] uppercase text-gray-400">Escape Routes</div>
            <div className="font-bold text-emerald-300">
              {buildingAnalysis.escapeRoutesClear}/{buildingAnalysis.escapeRoutesTotal} Clear
            </div>
          </div>
          <div className="rounded-sm border border-[#222833] bg-[#0b0d12] px-2 py-1">
            <div className="text-[8px] uppercase text-gray-400">Electrical</div>
            <div className="font-bold text-gray-100">{buildingAnalysis.electricalRiskLevel}</div>
          </div>
          <div className="rounded-sm border border-[#222833] bg-[#0b0d12] px-2 py-1">
            <div className="text-[8px] uppercase text-gray-400">Flood / Infra</div>
            <div className="font-bold text-gray-100">
              {buildingAnalysis.floodProgressPct}% / {buildingAnalysis.criticalInfraHealthPct}%
            </div>
          </div>
        </div>
      </section>

      {/* Priority Tactical Alerts */}
      <section className="rounded-sm border border-[#2b313d] bg-[#101319] p-2.5">
        <div className="mb-1.5 flex items-center gap-1.5 font-mono text-[10px] font-bold uppercase tracking-wider text-gray-200">
          <ShieldAlert className="h-3.5 w-3.5 text-red-400" aria-hidden="true" />
          Advisor Threat Alerts
        </div>
        <div className="space-y-1.5">
          {alerts.map((alert) => (
            <div
              key={alert.id}
              className={`rounded-sm border px-2 py-1.5 font-mono text-[10px] ${severityStyle(alert.severity)}`}
            >
              <div className="flex items-center justify-between gap-2">
                <span className="font-bold">{alert.headline}</span>
                <span className="shrink-0 rounded-sm border border-current/40 px-1 text-[8px]">
                  {alert.severity}
                </span>
              </div>
              <div className="mt-0.5 text-[9px] opacity-90">{alert.detail}</div>
            </div>
          ))}
        </div>
      </section>

      {/* Team Operational Evaluation Table */}
      <section className="rounded-sm border border-[#2b313d] bg-[#101319] p-2.5">
        <div className="mb-1.5 flex items-center justify-between font-mono text-[10px] font-bold uppercase tracking-wider text-gray-200">
          <div className="flex items-center gap-1.5">
            <AlertTriangle className="h-3.5 w-3.5 text-blue-400" aria-hidden="true" />
            Team Readiness & Risk Evaluation
          </div>
          <span className="text-[9px] text-gray-400">HUMAN UNITS ONLY</span>
        </div>
        <div className="space-y-1">
          {teamEvaluations.map((team) => (
            <div
              key={team.team}
              className="flex flex-wrap items-center justify-between gap-2 rounded-sm border border-[#222833] bg-[#0b0d12] px-2 py-1 font-mono text-[9px]"
            >
              <div className="min-w-[110px]">
                <span className="font-bold text-gray-100">{team.team}</span>
                <div className="text-[8px] text-gray-400">{team.currentTask}</div>
              </div>
              <div className="flex flex-wrap items-center gap-2 text-gray-300">
                <span>HLTH {team.healthPct}%</span>
                <span>SCBA {team.scbaRemainingPct}%</span>
                <span>ETA {team.travelTimeS}s</span>
                <span>EFF {team.missionEfficiencyPct}%</span>
                <span
                  className={`rounded-sm border px-1.5 py-0.5 text-[8px] font-bold ${tierBadgeStyle(team.riskLevel)}`}
                >
                  {team.riskLevel}
                </span>
              </div>
            </div>
          ))}
        </div>
      </section>
    </div>
  );
}
