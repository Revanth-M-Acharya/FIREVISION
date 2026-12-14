import { ShieldCheck } from 'lucide-react';
import type { QnxAdvisorState } from './advisorTypes';
import { MissionSummaryCard } from './MissionSummaryCard';
import { PredictionTimeline } from './PredictionTimeline';
import { RecommendationCard } from './RecommendationCard';
import { ThreatAssessmentCard } from './ThreatAssessmentCard';

interface AdvisorPanelProps {
  readonly advisor: QnxAdvisorState;
}

export function AdvisorPanel({ advisor }: AdvisorPanelProps) {
  return (
    <section
      aria-label="QNX Tactical Advisor"
      className="flex h-full min-h-0 flex-col bg-[#0d1016]"
    >
      {/* Fixed Header — Pure Read-Only Tactical Intelligence */}
      <div className="flex flex-wrap items-center justify-between gap-2 border-b border-[#2b313d] bg-[#11141c] px-3 py-1.5">
        <div className="flex items-center gap-1.5 font-mono text-[10px] font-bold uppercase tracking-wider text-blue-300">
          <ShieldCheck className="h-3.5 w-3.5 text-emerald-400" aria-hidden="true" />
          QNX Tactical Advisor
        </div>
        <span className="rounded-sm border border-[#2b313d] bg-[#0b0d12] px-1.5 py-0.5 font-mono text-[8px] uppercase text-gray-300">
          ADVISORY ONLY • COMMANDER DECIDES
        </span>
      </div>

      {/* Scrollable Deterministic Briefing Body */}
      <div className="min-h-0 flex-1 space-y-2.5 overflow-y-auto p-2.5">
        {/* Top Executive Assessment Strip */}
        <div className="rounded-sm border border-[#2b313d] bg-[#101319] p-2.5 font-mono text-[10px]">
          <div className="font-bold text-white">{advisor.currentSituation}</div>
          <div className="mt-1 text-amber-300">{advisor.missionAssessment}</div>
          <div className="mt-0.5 text-gray-300">{advisor.threatAnalysis}</div>
          <div className="mt-1 text-[9px] text-blue-300">
            Predicted Trajectory: {advisor.predictedRisk}
          </div>
        </div>

        <RecommendationCard recommendation={advisor.recommendation} />

        <ThreatAssessmentCard
          buildingAnalysis={advisor.buildingAnalysis}
          teamEvaluations={advisor.teamEvaluations}
          alerts={advisor.alerts}
        />

        <PredictionTimeline
          predictions={advisor.predictions}
          decisionReviews={advisor.decisionReviews}
        />

        <MissionSummaryCard
          missionIntelligence={advisor.missionIntelligence}
          radioSummary={advisor.radioSummary}
        />
      </div>
    </section>
  );
}
