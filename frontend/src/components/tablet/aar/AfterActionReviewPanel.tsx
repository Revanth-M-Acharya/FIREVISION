import { useState } from 'react';
import { Award } from 'lucide-react';
import { AchievementPanel } from './AchievementPanel';
import { DecisionReplayPanel } from './DecisionReplayPanel';
import { LearningInsightsCard } from './LearningInsightsCard';
import { MissionCertification } from './MissionCertification';
import type { AfterActionReviewSnapshot } from './MissionReportEngine';
import { MissionScoreCard } from './MissionScoreCard';
import { PerformanceBreakdown } from './PerformanceBreakdown';

interface AfterActionReviewPanelProps {
  readonly aar: AfterActionReviewSnapshot;
  readonly commanderName: string;
}

type AarTabId = 'debrief' | 'replay' | 'insights';

export function AfterActionReviewPanel({ aar, commanderName }: AfterActionReviewPanelProps) {
  const [subTab, setSubTab] = useState<AarTabId>('debrief');

  return (
    <section
      aria-label="After Action Review Console"
      className="flex h-full min-h-0 flex-col bg-[#0d1016]"
    >
      {/* Header + Tabs */}
      <div className="flex flex-wrap items-center justify-between gap-2 border-b border-[#2b313d] bg-[#11141c] px-3 py-1.5 font-mono">
        <div className="flex items-center gap-1.5 text-[10px] font-bold uppercase tracking-wider text-blue-300">
          <Award className="h-3.5 w-3.5 text-amber-400" aria-hidden="true" />
          ICS After Action Review & Command Debrief
        </div>

        <div className="flex items-center gap-1 text-[9px]">
          {(
            [
              ['debrief', 'Score & Breakdown'],
              ['replay', `Replay & Heatmap (${aar.replayTimeline.length})`],
              ['insights', 'Insights & Badges']
            ] as const
          ).map(([id, label]) => (
            <button
              key={id}
              type="button"
              onClick={() => setSubTab(id)}
              aria-pressed={subTab === id}
              className={`rounded-sm border px-2 py-0.5 uppercase ${
                subTab === id
                  ? 'border-blue-500 bg-[#182235] font-bold text-white'
                  : 'border-[#2b313d] bg-[#0b0d12] text-gray-300 hover:border-blue-500/60'
              }`}
            >
              {label}
            </button>
          ))}
        </div>
      </div>

      {/* Body */}
      <div className="min-h-0 flex-1 space-y-2.5 overflow-y-auto p-2.5">
        <MissionScoreCard scoring={aar.scoring} grade={aar.grade} />

        {subTab === 'debrief' && (
          <>
            <PerformanceBreakdown categoryScores={aar.scoring.categoryScores} />
            <MissionCertification certification={aar.certification} commanderName={commanderName} />
          </>
        )}

        {subTab === 'replay' && (
          <DecisionReplayPanel
            replayTimeline={aar.replayTimeline}
            decisionAudit={aar.decisionAudit}
            zoneHeatmap={aar.zoneHeatmap}
          />
        )}

        {subTab === 'insights' && (
          <>
            <LearningInsightsCard insights={aar.insights} />
            <AchievementPanel badges={aar.badges} />
          </>
        )}
      </div>
    </section>
  );
}
