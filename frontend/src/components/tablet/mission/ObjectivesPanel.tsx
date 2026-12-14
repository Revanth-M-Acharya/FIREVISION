import { useState } from 'react';
import { Target } from 'lucide-react';
import { MissionEventFeed } from './MissionEventFeed';
import { MissionProgressBar } from './MissionProgressBar';
import { MissionTimeline } from './MissionTimeline';
import type { MissionStateSnapshot } from './missionTypes';
import { ObjectiveCard } from './ObjectiveCard';

interface ObjectivesPanelProps {
  readonly missionState: MissionStateSnapshot;
}

type ObjectivesSubView = 'active' | 'all' | 'events' | 'history';

export function ObjectivesPanel({ missionState }: ObjectivesPanelProps) {
  const [subView, setSubView] = useState<ObjectivesSubView>('active');

  return (
    <section
      aria-label="Mission Objectives Console"
      className="flex h-full min-h-0 flex-col bg-[#0d1016]"
    >
      {/* Header + Sub-View Tabs */}
      <div className="flex flex-wrap items-center justify-between gap-2 border-b border-[#2b313d] bg-[#11141c] px-3 py-1.5 font-mono">
        <div className="flex items-center gap-1.5 text-[10px] font-bold uppercase tracking-wider text-blue-300">
          <Target className="h-3.5 w-3.5 text-emerald-400" aria-hidden="true" />
          Mission Objectives & Incident Evolution
        </div>

        <div className="flex items-center gap-1 text-[9px]">
          {(
            [
              ['active', `Current (${missionState.currentObjectives.length})`],
              ['all', `All (${missionState.objectives.length})`],
              ['events', `Events (${missionState.events.length})`],
              ['history', `History (${missionState.history.length})`]
            ] as const
          ).map(([id, label]) => (
            <button
              key={id}
              type="button"
              onClick={() => setSubView(id)}
              aria-pressed={subView === id}
              className={`rounded-sm border px-2 py-0.5 uppercase ${
                subView === id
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
        <MissionProgressBar
          overallProgressPct={missionState.overallProgressPct}
          completedCount={missionState.completedObjectives.length}
          totalCount={missionState.objectives.length}
          failedCount={missionState.failedObjectives.length}
          totalScoreDelta={missionState.totalScoreDelta}
        />

        {/* Active Failure Banner (if any) */}
        {missionState.activeFailureReasons.length > 0 && (
          <div className="rounded-sm border border-red-700/80 bg-[#1a0d10] px-2.5 py-1.5 font-mono text-[9px] text-red-200">
            <div className="font-bold uppercase text-red-300">Active Tactical Failure Warning</div>
            {missionState.activeFailureReasons.map((r, i) => (
              <div key={i}>{r}</div>
            ))}
          </div>
        )}

        {subView === 'active' && (
          <>
            {/* Simultaneous All-Teams Objective Matrix */}
            <section className="rounded-sm border border-[#2b313d] bg-[#101319] p-2.5 font-mono">
              <div className="mb-1.5 border-b border-[#1f242e] pb-1 text-[10px] font-bold uppercase tracking-wider text-gray-200">
                Simultaneous Team Objectives
              </div>
              <div className="grid grid-cols-1 gap-1 sm:grid-cols-2">
                {missionState.teamObjectives.map((t) => (
                  <div
                    key={t.team}
                    className="flex items-center justify-between gap-2 rounded-sm border border-[#222833] bg-[#0b0d12] px-2 py-1 text-[9px]"
                  >
                    <div className="min-w-0">
                      <div className="font-bold text-blue-300">{t.team}</div>
                      <div className="truncate text-gray-200">{t.objectiveTitle}</div>
                    </div>
                    <span className="shrink-0 text-[8px] text-emerald-300">{t.progressPct}%</span>
                  </div>
                ))}
              </div>
            </section>

            {/* Current & Priority Objectives */}
            <section className="space-y-1.5">
              <div className="font-mono text-[10px] font-bold uppercase tracking-wider text-gray-300">
                Current Active & Available Objectives
              </div>
              {missionState.currentObjectives.map((obj) => (
                <ObjectiveCard key={obj.id} objective={obj} />
              ))}
            </section>

            <MissionTimeline
              timeline={missionState.timeline}
              priorityQueue={missionState.priorityQueue}
            />
          </>
        )}

        {subView === 'all' && (
          <div className="space-y-2.5">
            {missionState.currentObjectives.length > 0 && (
              <section className="space-y-1.5">
                <div className="font-mono text-[10px] font-bold uppercase text-blue-300">
                  Current Objectives ({missionState.currentObjectives.length})
                </div>
                {missionState.currentObjectives.map((obj) => (
                  <ObjectiveCard key={obj.id} objective={obj} />
                ))}
              </section>
            )}
            {missionState.upcomingObjectives.length > 0 && (
              <section className="space-y-1.5">
                <div className="font-mono text-[10px] font-bold uppercase text-gray-300">
                  Upcoming / Locked Objectives ({missionState.upcomingObjectives.length})
                </div>
                {missionState.upcomingObjectives.map((obj) => (
                  <ObjectiveCard key={obj.id} objective={obj} />
                ))}
              </section>
            )}
            {missionState.completedObjectives.length > 0 && (
              <section className="space-y-1.5">
                <div className="font-mono text-[10px] font-bold uppercase text-emerald-300">
                  Completed Objectives ({missionState.completedObjectives.length})
                </div>
                {missionState.completedObjectives.map((obj) => (
                  <ObjectiveCard key={obj.id} objective={obj} />
                ))}
              </section>
            )}
            {missionState.failedObjectives.length > 0 && (
              <section className="space-y-1.5">
                <div className="font-mono text-[10px] font-bold uppercase text-red-300">
                  Failed / Expired / Cancelled ({missionState.failedObjectives.length})
                </div>
                {missionState.failedObjectives.map((obj) => (
                  <ObjectiveCard key={obj.id} objective={obj} />
                ))}
              </section>
            )}
          </div>
        )}

        {subView === 'events' && <MissionEventFeed events={missionState.events} />}

        {subView === 'history' && (
          <section className="rounded-sm border border-[#2b313d] bg-[#101319] p-2.5 font-mono">
            <div className="mb-1.5 border-b border-[#1f242e] pb-1 text-[10px] font-bold uppercase tracking-wider text-gray-200">
              Complete Mission Audit History
            </div>
            <ul className="space-y-1.5 text-[9px]">
              {missionState.history.map((h) => (
                <li
                  key={h.id}
                  className="rounded-sm border border-[#222833] bg-[#0b0d12] px-2 py-1"
                >
                  <div className="flex items-center justify-between gap-2">
                    <span className="font-bold text-gray-100">
                      [{h.timestampLabel}] {h.objectiveTitle}
                    </span>
                    <span className="rounded-sm border border-[#2b313d] px-1 text-[8px] uppercase text-blue-300">
                      {h.transition}
                    </span>
                  </div>
                  <div className="mt-0.5 text-gray-400">{h.detail}</div>
                </li>
              ))}
            </ul>
          </section>
        )}
      </div>
    </section>
  );
}
