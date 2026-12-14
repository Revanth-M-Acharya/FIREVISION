import { useState } from 'react';
import { BarChart3 } from 'lucide-react';
import { CommandTimeline } from './CommandTimeline';
import type { CommanderAnalyticsSnapshot } from './ConsequenceEngine';
import { DecisionImpactCard } from './DecisionImpactCard';
import { MissionHealthCard } from './MissionHealthCard';
import { PerformanceMetrics } from './PerformanceMetrics';

interface MissionAnalyticsPanelProps {
  readonly analytics: CommanderAnalyticsSnapshot;
}

type AnalyticsTabId = 'overview' | 'impacts' | 'timeline' | 'resources';

export function MissionAnalyticsPanel({ analytics }: MissionAnalyticsPanelProps) {
  const [activeTab, setActiveTab] = useState<AnalyticsTabId>('overview');

  return (
    <section
      aria-label="Mission Analytics & Consequence Console"
      className="flex h-full min-h-0 flex-col bg-[#0d1016]"
    >
      {/* Header + Sub-Tabs */}
      <div className="flex flex-wrap items-center justify-between gap-2 border-b border-[#2b313d] bg-[#11141c] px-3 py-1.5 font-mono">
        <div className="flex items-center gap-1.5 text-[10px] font-bold uppercase tracking-wider text-blue-300">
          <BarChart3 className="h-3.5 w-3.5 text-emerald-400" aria-hidden="true" />
          Mission Analytics & Consequence Engine
        </div>

        <div className="flex items-center gap-1 text-[9px]">
          {(
            [
              ['overview', 'Health & Outcome'],
              ['impacts', `Impacts (${analytics.impacts.length})`],
              ['timeline', 'Timeline'],
              ['resources', 'Metrics & Resources']
            ] as const
          ).map(([id, label]) => (
            <button
              key={id}
              type="button"
              onClick={() => setActiveTab(id)}
              aria-pressed={activeTab === id}
              className={`rounded-sm border px-2 py-0.5 uppercase ${
                activeTab === id
                  ? 'border-blue-500 bg-[#182235] font-bold text-white'
                  : 'border-[#2b313d] bg-[#0b0d12] text-gray-300 hover:border-blue-500/60'
              }`}
            >
              {label}
            </button>
          ))}
        </div>
      </div>

      {/* Scrollable Body */}
      <div className="min-h-0 flex-1 space-y-2.5 overflow-y-auto p-2.5">
        {/* Top Executive Outcome Strip */}
        <div className="grid grid-cols-2 gap-1.5 rounded-sm border border-[#2b313d] bg-[#101319] p-2 font-mono text-[9px] sm:grid-cols-5">
          <div>
            <div className="text-[8px] text-gray-400">CURRENT RATING</div>
            <div className="font-bold text-emerald-300">{analytics.outcome.rating}</div>
          </div>
          <div>
            <div className="text-[8px] text-gray-400">MISSION STABILITY</div>
            <div className="font-bold text-gray-100">
              {analytics.health.overallMissionStabilityPct}%
            </div>
          </div>
          <div>
            <div className="text-[8px] text-gray-400">DECISION QUALITY</div>
            <div className="font-bold text-blue-300">
              {analytics.commandQuality.overallTacticalQualityPct}%
            </div>
          </div>
          <div>
            <div className="text-[8px] text-gray-400">OBJECTIVES</div>
            <div className="font-bold text-gray-100">
              {analytics.outcome.completedObjectivesCount} Done /{' '}
              {analytics.outcome.pendingObjectivesCount} Pending
            </div>
          </div>
          <div>
            <div className="text-[8px] text-gray-400">FAILURES</div>
            <div
              className={`font-bold ${
                analytics.outcome.failureCount > 0 ? 'text-red-400' : 'text-emerald-300'
              }`}
            >
              {analytics.outcome.failureCount}
            </div>
          </div>
        </div>

        {activeTab === 'overview' && (
          <MissionHealthCard health={analytics.health} outcome={analytics.outcome} />
        )}

        {activeTab === 'impacts' && (
          <DecisionImpactCard
            impacts={analytics.impacts}
            postObjectiveReviews={analytics.postObjectiveReviews}
          />
        )}

        {activeTab === 'timeline' && <CommandTimeline timeline={analytics.commandTimeline} />}

        {activeTab === 'resources' && (
          <PerformanceMetrics
            liveMetrics={analytics.outcome.liveMetrics}
            commandQuality={analytics.commandQuality}
            resources={analytics.resources}
          />
        )}
      </div>
    </section>
  );
}
