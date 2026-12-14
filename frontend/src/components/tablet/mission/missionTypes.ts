import type { TeamUnitId } from '../tabletTeamModels';

export type ObjectiveCategory =
  | 'Primary'
  | 'Secondary'
  | 'Optional'
  | 'Critical'
  | 'Hidden'
  | 'Emergency';

export type ObjectiveState =
  | 'LOCKED'
  | 'AVAILABLE'
  | 'ACTIVE'
  | 'IN_PROGRESS'
  | 'WAITING'
  | 'COMPLETED'
  | 'FAILED'
  | 'EXPIRED'
  | 'CANCELLED';

export type ObjectivePriority =
  | 'LOW'
  | 'NORMAL'
  | 'HIGH'
  | 'CRITICAL'
  | 'LIFE SAFETY'
  | 'MISSION CRITICAL';

export type DynamicEventType =
  | 'INFORMATION'
  | 'WARNING'
  | 'HAZARD'
  | 'CRITICAL'
  | 'MISSION'
  | 'SYSTEM'
  | 'TEAM'
  | 'QNX';

export type DynamicEventLifecycle = 'Appears' | 'Escalates' | 'Resolves' | 'Expires';

export interface MissionObjectiveDefinition {
  readonly id: string;
  readonly order: number;
  readonly title: string;
  readonly description: string;
  readonly category: ObjectiveCategory;
  readonly priority: ObjectivePriority;
  readonly requiredTeams: readonly TeamUnitId[];
  readonly location: string;
  readonly estimatedTimeS: number;
  readonly unlockChapter: number;
  readonly completeChapter: number;
  readonly deadlineElapsedS: number | null;
  readonly dependencies: readonly string[];
  readonly rewardPoints: number;
  readonly penaltyPoints: number;
  readonly matchingCommands: readonly string[];
  readonly hiddenUntilElapsedS?: number;
}

export interface EvaluatedMissionObjective extends MissionObjectiveDefinition {
  readonly status: ObjectiveState;
  readonly progressPct: number;
  readonly remainingEtaS: number;
  readonly assignedTeam: TeamUnitId | null;
  readonly currentStage: string;
  readonly riskLevel: 'LOW' | 'MEDIUM' | 'HIGH' | 'CRITICAL';
  readonly isBlocked: boolean;
  readonly dependencyReasons: readonly string[];
  readonly outcomeNote: string;
}

export interface DynamicIncidentEvent {
  readonly id: string;
  readonly timestampLabel: string;
  readonly elapsedS: number;
  readonly type: DynamicEventType;
  readonly severity: 'INFO' | 'WARNING' | 'HIGH' | 'CRITICAL';
  readonly location: string;
  readonly description: string;
  readonly affectedTeams: readonly TeamUnitId[];
  readonly lifecycle: DynamicEventLifecycle;
}

export interface MissionHistoryRecord {
  readonly id: string;
  readonly objectiveId: string;
  readonly objectiveTitle: string;
  readonly timestampLabel: string;
  readonly elapsedS: number;
  readonly transition: 'Started' | 'Updated' | 'Completed' | 'Failed' | 'Cancelled';
  readonly detail: string;
}

export interface MissionTimelineNode {
  readonly objectiveId: string;
  readonly title: string;
  readonly category: ObjectiveCategory;
  readonly phaseBucket: 'Past' | 'Current' | 'Future';
  readonly status: ObjectiveState;
  readonly priority: ObjectivePriority;
  readonly etaLabel: string;
  readonly progressPct: number;
}

export interface TeamObjectiveSummary {
  readonly team: TeamUnitId;
  readonly objectiveTitle: string;
  readonly status: ObjectiveState;
  readonly progressPct: number;
  readonly location: string;
}

export interface MissionStateSnapshot {
  readonly objectives: readonly EvaluatedMissionObjective[];
  readonly currentObjectives: readonly EvaluatedMissionObjective[];
  readonly upcomingObjectives: readonly EvaluatedMissionObjective[];
  readonly completedObjectives: readonly EvaluatedMissionObjective[];
  readonly failedObjectives: readonly EvaluatedMissionObjective[];
  readonly priorityQueue: readonly EvaluatedMissionObjective[];
  readonly teamObjectives: readonly TeamObjectiveSummary[];
  readonly events: readonly DynamicIncidentEvent[];
  readonly timeline: readonly MissionTimelineNode[];
  readonly history: readonly MissionHistoryRecord[];
  readonly overallProgressPct: number;
  readonly totalScoreDelta: number;
  readonly activeFailureReasons: readonly string[];
}
