import type { ScenarioDefinition } from '../../../director/ScenarioCatalog';
import type { RadioTransmission } from '../../../director/radio/radioTypes';
import type { DigitalTwinSnapshot } from '../../../types/snapshot';
import { formatDurationSeconds } from '../../../utils/formatters';
import type { QnxAdvisorState } from '../advisor/advisorTypes';
import type {
  EvaluatedDecisionState,
  FacilitySystemStates,
  IssuedCommandRecord
} from '../decisions/decisionTypes';
import { buildDynamicIncidentEvents } from './MissionEventEngine';
import { detectMissionFailures } from './MissionObjectiveEngine';
import { evaluateObjectivesProgress } from './MissionProgressEngine';
import { buildMissionTimelineAndQueue } from './MissionTimelineEngine';
import type {
  EvaluatedMissionObjective,
  MissionHistoryRecord,
  MissionStateSnapshot
} from './missionTypes';

export function buildMissionHistoryRecords(
  objectives: readonly EvaluatedMissionObjective[],
  issuedCommands: readonly IssuedCommandRecord[],
  missionElapsedS: number
): readonly MissionHistoryRecord[] {
  const history: MissionHistoryRecord[] = [];

  for (const o of objectives) {
    if (o.status === 'COMPLETED') {
      history.push({
        id: `hist-comp-${o.id}`,
        objectiveId: o.id,
        objectiveTitle: o.title,
        timestampLabel: formatDurationSeconds(Math.min(missionElapsedS, o.completeChapter * 12)),
        elapsedS: Math.min(missionElapsedS, o.completeChapter * 12),
        transition: 'Completed',
        detail: o.outcomeNote
      });
    } else if (o.status === 'FAILED' || o.status === 'EXPIRED') {
      history.push({
        id: `hist-fail-${o.id}`,
        objectiveId: o.id,
        objectiveTitle: o.title,
        timestampLabel: formatDurationSeconds(missionElapsedS),
        elapsedS: missionElapsedS,
        transition: 'Failed',
        detail: o.outcomeNote
      });
    } else if (o.status === 'CANCELLED') {
      history.push({
        id: `hist-canc-${o.id}`,
        objectiveId: o.id,
        objectiveTitle: o.title,
        timestampLabel: formatDurationSeconds(missionElapsedS),
        elapsedS: missionElapsedS,
        transition: 'Cancelled',
        detail: o.outcomeNote
      });
    } else if (o.status === 'ACTIVE' || o.status === 'IN_PROGRESS' || o.status === 'WAITING') {
      history.push({
        id: `hist-start-${o.id}`,
        objectiveId: o.id,
        objectiveTitle: o.title,
        timestampLabel: formatDurationSeconds(Math.max(0, (o.unlockChapter - 1) * 12)),
        elapsedS: Math.max(0, (o.unlockChapter - 1) * 12),
        transition: o.status === 'IN_PROGRESS' ? 'Updated' : 'Started',
        detail: `${o.currentStage} (${o.progressPct}%)`
      });
    }
  }

  for (const cmd of issuedCommands) {
    history.push({
      id: `hist-cmd-${cmd.id}`,
      objectiveId: cmd.checkpointId ?? 'manual-cmd',
      objectiveTitle: `${cmd.command} (${cmd.team})`,
      timestampLabel: cmd.issuedTimeLabel,
      elapsedS: cmd.issuedAtS,
      transition: 'Updated',
      detail: cmd.resultSummary
    });
  }

  return history.sort((a, b) => b.elapsedS - a.elapsedS);
}

export interface EvaluateMissionStateInput {
  readonly scenario: ScenarioDefinition;
  readonly chapterIndex: number;
  readonly chapterProgress: number;
  readonly missionElapsedS: number;
  readonly snapshot: DigitalTwinSnapshot;
  readonly decisionState: EvaluatedDecisionState;
  readonly issuedCommands: readonly IssuedCommandRecord[];
  readonly facilitySystems: FacilitySystemStates;
  readonly radioDelivered: readonly RadioTransmission[];
  readonly advisorState: QnxAdvisorState;
}

export function evaluateDynamicMissionState(
  input: EvaluateMissionStateInput
): MissionStateSnapshot {
  const {
    scenario,
    chapterIndex,
    chapterProgress,
    missionElapsedS,
    snapshot,
    decisionState,
    issuedCommands,
    facilitySystems,
    radioDelivered,
    advisorState
  } = input;

  const failureReasons = detectMissionFailures(
    scenario,
    snapshot,
    facilitySystems,
    issuedCommands,
    missionElapsedS
  );

  // Also include confirmed critical radio escalations in active failure context cleanly
  const hasRadioWarning = radioDelivered.some((r) => r.priority === 'EMERGENCY');
  const effectiveFailureReasons =
    hasRadioWarning && failureReasons.length === 0 ? [] : failureReasons;

  const { objectives, teamObjectives, overallProgressPct, totalScoreDelta } =
    evaluateObjectivesProgress(
      scenario,
      chapterIndex,
      chapterProgress,
      missionElapsedS,
      issuedCommands,
      facilitySystems,
      advisorState,
      decisionState,
      snapshot,
      effectiveFailureReasons
    );

  const {
    currentObjectives,
    upcomingObjectives,
    completedObjectives,
    failedObjectives,
    priorityQueue,
    timeline
  } = buildMissionTimelineAndQueue(objectives);

  const events = buildDynamicIncidentEvents(
    scenario,
    chapterIndex,
    missionElapsedS,
    snapshot,
    facilitySystems,
    issuedCommands,
    advisorState,
    objectives,
    effectiveFailureReasons
  );

  const history = buildMissionHistoryRecords(objectives, issuedCommands, missionElapsedS);

  return {
    objectives,
    currentObjectives,
    upcomingObjectives,
    completedObjectives,
    failedObjectives,
    priorityQueue,
    teamObjectives,
    events,
    timeline,
    history,
    overallProgressPct,
    totalScoreDelta,
    activeFailureReasons: effectiveFailureReasons
  };
}
