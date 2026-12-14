import { Lock } from 'lucide-react';
import { formatDurationSeconds } from '../../../utils/formatters';
import type { EvaluatedMissionObjective, ObjectivePriority, ObjectiveState } from './missionTypes';

interface ObjectiveCardProps {
  readonly objective: EvaluatedMissionObjective;
}

function statusBadgeStyle(status: ObjectiveState): string {
  switch (status) {
    case 'COMPLETED':
      return 'border-emerald-600/80 bg-emerald-950/50 text-emerald-300';
    case 'IN_PROGRESS':
    case 'ACTIVE':
      return 'border-blue-600/80 bg-blue-950/50 text-blue-200';
    case 'WAITING':
    case 'AVAILABLE':
      return 'border-amber-600/80 bg-amber-950/40 text-amber-300';
    case 'FAILED':
    case 'EXPIRED':
      return 'border-red-600/80 bg-red-950/60 text-red-300';
    case 'CANCELLED':
    case 'LOCKED':
    default:
      return 'border-[#333b4a] bg-[#141820] text-gray-400';
  }
}

function priorityStyle(priority: ObjectivePriority): string {
  switch (priority) {
    case 'MISSION CRITICAL':
    case 'LIFE SAFETY':
      return 'text-red-300';
    case 'CRITICAL':
      return 'text-amber-300';
    case 'HIGH':
      return 'text-blue-300';
    case 'NORMAL':
    case 'LOW':
    default:
      return 'text-gray-300';
  }
}

export function ObjectiveCard({ objective }: ObjectiveCardProps) {
  return (
    <article className="rounded-sm border border-[#222833] bg-[#0b0d12] p-2 font-mono text-[10px]">
      <div className="flex flex-wrap items-start justify-between gap-1.5">
        <div className="min-w-0">
          <div className="flex flex-wrap items-center gap-1.5">
            <span className="text-[9px] text-gray-400">M{objective.order}</span>
            <span className="font-bold text-gray-100">{objective.title}</span>
            <span className="rounded-sm border border-[#2b313d] bg-[#131720] px-1 text-[8px] uppercase text-gray-300">
              {objective.category}
            </span>
          </div>
          <p className="mt-0.5 text-[9px] text-gray-400">{objective.description}</p>
        </div>

        <div className="flex shrink-0 items-center gap-1.5">
          <span className={`text-[8px] font-bold uppercase ${priorityStyle(objective.priority)}`}>
            {objective.priority}
          </span>
          <span
            className={`rounded-sm border px-1.5 py-0.5 text-[8px] font-bold ${statusBadgeStyle(objective.status)}`}
          >
            {objective.status}
          </span>
        </div>
      </div>

      {/* Progress & Assignment Row */}
      <div className="mt-1.5 flex flex-wrap items-center justify-between gap-2 text-[9px] text-gray-300">
        <span>LOC: {objective.location}</span>
        <span>TEAM: {objective.assignedTeam ?? objective.requiredTeams[0]}</span>
        <span>STAGE: {objective.currentStage}</span>
        <span>
          ETA:{' '}
          {objective.remainingEtaS > 0 ? formatDurationSeconds(objective.remainingEtaS) : 'DONE'}
        </span>
      </div>

      <div className="mt-1 flex items-center gap-2">
        <div className="h-1.5 flex-1 overflow-hidden rounded-sm bg-[#1c222e]">
          <div
            className={`h-full transition-all duration-300 ${
              objective.status === 'FAILED' || objective.status === 'EXPIRED'
                ? 'bg-red-500'
                : objective.status === 'COMPLETED'
                  ? 'bg-emerald-500'
                  : 'bg-blue-500'
            }`}
            style={{ width: `${objective.progressPct}%` }}
          />
        </div>
        <span className="w-8 text-right text-[9px] font-bold text-gray-200">
          {objective.progressPct}%
        </span>
      </div>

      {/* Dependency Lock Reason */}
      {objective.isBlocked && objective.dependencyReasons.length > 0 && (
        <div className="mt-1.5 flex items-center gap-1.5 rounded-sm border border-amber-700/60 bg-[#17120b] px-2 py-1 text-[9px] text-amber-200">
          <Lock className="h-3 w-3 shrink-0 text-amber-400" aria-hidden="true" />
          <span>{objective.dependencyReasons[0]}</span>
        </div>
      )}

      <div className="mt-1 flex items-center justify-between text-[8px] text-gray-400">
        <span>{objective.outcomeNote}</span>
        <span>
          REWARD +{objective.rewardPoints} / PENALTY -{objective.penaltyPoints}
        </span>
      </div>
    </article>
  );
}
