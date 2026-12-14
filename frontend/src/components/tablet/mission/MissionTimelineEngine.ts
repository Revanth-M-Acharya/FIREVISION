import { formatDurationSeconds } from '../../../utils/formatters';
import { priorityWeight } from './MissionObjectiveEngine';
import type { EvaluatedMissionObjective, MissionTimelineNode } from './missionTypes';

export function buildMissionTimelineAndQueue(objectives: readonly EvaluatedMissionObjective[]): {
  readonly currentObjectives: readonly EvaluatedMissionObjective[];
  readonly upcomingObjectives: readonly EvaluatedMissionObjective[];
  readonly completedObjectives: readonly EvaluatedMissionObjective[];
  readonly failedObjectives: readonly EvaluatedMissionObjective[];
  readonly priorityQueue: readonly EvaluatedMissionObjective[];
  readonly timeline: readonly MissionTimelineNode[];
} {
  const currentObjectives = objectives.filter(
    (o) =>
      o.status === 'ACTIVE' ||
      o.status === 'IN_PROGRESS' ||
      o.status === 'WAITING' ||
      o.status === 'AVAILABLE'
  );
  const upcomingObjectives = objectives.filter((o) => o.status === 'LOCKED');
  const completedObjectives = objectives.filter((o) => o.status === 'COMPLETED');
  const failedObjectives = objectives.filter(
    (o) => o.status === 'FAILED' || o.status === 'EXPIRED' || o.status === 'CANCELLED'
  );

  const priorityQueue = [...currentObjectives].sort((a, b) => {
    const pDiff = priorityWeight(b.priority) - priorityWeight(a.priority);
    if (pDiff !== 0) return pDiff;
    return a.order - b.order;
  });

  const timeline: MissionTimelineNode[] = objectives.map((o) => {
    const phaseBucket: MissionTimelineNode['phaseBucket'] =
      o.status === 'COMPLETED' ||
      o.status === 'FAILED' ||
      o.status === 'EXPIRED' ||
      o.status === 'CANCELLED'
        ? 'Past'
        : o.status === 'LOCKED'
          ? 'Future'
          : 'Current';

    return {
      objectiveId: o.id,
      title: o.title,
      category: o.category,
      phaseBucket,
      status: o.status,
      priority: o.priority,
      etaLabel: o.remainingEtaS > 0 ? formatDurationSeconds(o.remainingEtaS) : 'DONE',
      progressPct: o.progressPct
    };
  });

  return {
    currentObjectives,
    upcomingObjectives,
    completedObjectives,
    failedObjectives,
    priorityQueue,
    timeline
  };
}
