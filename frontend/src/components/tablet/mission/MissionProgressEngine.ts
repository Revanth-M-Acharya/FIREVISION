import type { ScenarioDefinition } from '../../../director/ScenarioCatalog';
import type { DigitalTwinSnapshot } from '../../../types/snapshot';
import type { QnxAdvisorState } from '../advisor/advisorTypes';
import type {
  EvaluatedDecisionState,
  FacilitySystemStates,
  IssuedCommandRecord
} from '../decisions/decisionTypes';
import type { TeamUnitId } from '../tabletTeamModels';
import { evaluateObjectiveDependencies } from './MissionDependencyEngine';
import { buildScenarioObjectivesCatalog } from './MissionObjectiveEngine';
import type {
  EvaluatedMissionObjective,
  MissionObjectiveDefinition,
  ObjectiveState,
  TeamObjectiveSummary
} from './missionTypes';

const ALL_HUMAN_TEAMS: readonly TeamUnitId[] = [
  'ALPHA TEAM',
  'BRAVO TEAM',
  'CHARLIE TEAM',
  'HAZMAT TEAM',
  'EMS TEAM',
  'POLICE',
  'SECURITY'
];

function computeObjectiveRawStatus(
  def: MissionObjectiveDefinition,
  chapterNumber: number,
  chapterProgress: number,
  missionElapsedS: number,
  issuedCommands: readonly IssuedCommandRecord[],
  facilitySystems: FacilitySystemStates,
  completedIds: ReadonlySet<string>,
  scenarioId: string,
  failureReasons: readonly string[]
): {
  status: ObjectiveState;
  progressPct: number;
  currentStage: string;
  outcomeNote: string;
  isBlocked: boolean;
  dependencyReasons: readonly string[];
} {
  // Check hidden unlock
  if (def.hiddenUntilElapsedS !== undefined && missionElapsedS < def.hiddenUntilElapsedS) {
    return {
      status: 'LOCKED',
      progressPct: 0,
      currentStage: 'Undetected Escalation',
      outcomeNote: 'Monitors nominal until peak thermal stress.',
      isBlocked: true,
      dependencyReasons: ['Reveals dynamically if hazard escalates.']
    };
  }

  // Specific failure triggers
  if (
    def.id === 'obj-m9-restore' &&
    failureReasons.some((f) => f.includes('Electrical power restored'))
  ) {
    return {
      status: 'FAILED',
      progressPct: 25,
      currentStage: 'Aborted — Premature Energization',
      outcomeNote: 'Power restored while active hazard persisted; re-isolation mandatory.',
      isBlocked: false,
      dependencyReasons: []
    };
  }

  // Check manual Commander commands completing or progressing this objective
  const matchingCmds = issuedCommands.filter(
    (c) =>
      def.matchingCommands.includes(c.command) &&
      (def.requiredTeams.includes(c.team) ||
        c.command === 'Isolate Power' ||
        c.command === 'Seal Fire Door')
  );
  const completedBySystem =
    (def.id === 'obj-m3-electrical' && facilitySystems.powerIsolated) ||
    (def.id === 'obj-m5-protect-core' &&
      facilitySystems.fireDoorsSealed &&
      facilitySystems.dampersClosed) ||
    (def.id === 'obj-m8-ventilate' && facilitySystems.ventilationOpen) ||
    (def.id === 'obj-m7-suppress' && facilitySystems.sprinklersEnabled && chapterNumber >= 7);

  const depCheck = evaluateObjectiveDependencies(
    def,
    completedIds,
    facilitySystems,
    issuedCommands,
    scenarioId,
    chapterNumber
  );

  // Story progression natural completion
  const chapterCompleted =
    chapterNumber > def.completeChapter ||
    (chapterNumber === def.completeChapter && chapterProgress >= 0.85);

  if (
    completedBySystem ||
    (chapterCompleted && !depCheck.isBlocked) ||
    (matchingCmds.length > 0 &&
      missionElapsedS >= (matchingCmds[0]?.issuedAtS ?? 0) + 12 &&
      !depCheck.isBlocked)
  ) {
    return {
      status: 'COMPLETED',
      progressPct: 100,
      currentStage: 'Objective Verified',
      outcomeNote:
        matchingCmds.length > 0
          ? `Verified via Commander directive (${matchingCmds[0]!.command}).`
          : 'Completed in synchronization with QNX mission progression.',
      isBlocked: false,
      dependencyReasons: []
    };
  }

  // Optional/secondary cancellation at mission end
  if (chapterNumber >= 10 && def.category === 'Optional') {
    return {
      status: 'CANCELLED',
      progressPct: 30,
      currentStage: 'Stand Down — Incident Resolved',
      outcomeNote: 'Primary incident concluded; secondary recovery closed.',
      isBlocked: false,
      dependencyReasons: []
    };
  }

  // Deadline expiry check
  if (
    def.deadlineElapsedS !== null &&
    missionElapsedS > def.deadlineElapsedS &&
    issuedCommands.length === 0 &&
    chapterNumber > def.completeChapter
  ) {
    return {
      status: 'EXPIRED',
      progressPct: 45,
      currentStage: 'Window Elapsed',
      outcomeNote: `Deadline (${def.deadlineElapsedS}s) expired without manual confirmation.`,
      isBlocked: false,
      dependencyReasons: []
    };
  }

  if (chapterNumber < def.unlockChapter && matchingCmds.length === 0) {
    return {
      status: 'LOCKED',
      progressPct: 0,
      currentStage: `Awaiting Phase ${def.unlockChapter}`,
      outcomeNote: `Unlocks at Chapter ${def.unlockChapter}.`,
      isBlocked: true,
      dependencyReasons:
        depCheck.dependencyReasons.length > 0
          ? depCheck.dependencyReasons
          : [`Awaiting Phase ${def.unlockChapter} trigger.`]
    };
  }

  if (depCheck.isBlocked) {
    return {
      status: matchingCmds.length > 0 ? 'WAITING' : 'LOCKED',
      progressPct: matchingCmds.length > 0 ? 20 : 0,
      currentStage: 'Blocked by Dependency Lock',
      outcomeNote: depCheck.dependencyReasons[0] ?? 'Awaiting prerequisite completion.',
      isBlocked: true,
      dependencyReasons: depCheck.dependencyReasons
    };
  }

  // In-progress vs active vs available
  const spanChapters = Math.max(1, def.completeChapter - def.unlockChapter);
  const rawPct = Math.min(
    94,
    Math.max(
      12,
      Math.round(
        ((chapterNumber - def.unlockChapter + chapterProgress) / spanChapters) * 85 +
          matchingCmds.length * 20
      )
    )
  );

  if (matchingCmds.length > 0 || chapterNumber > def.unlockChapter) {
    return {
      status: 'IN_PROGRESS',
      progressPct: rawPct,
      currentStage:
        matchingCmds.length > 0 ? `${matchingCmds[0]!.command} Executing` : 'Team Executing',
      outcomeNote: 'Active on tactical floor.',
      isBlocked: false,
      dependencyReasons: []
    };
  }

  if (chapterNumber === def.unlockChapter) {
    return {
      status: 'ACTIVE',
      progressPct: Math.min(35, rawPct),
      currentStage: 'Awaiting Execution',
      outcomeNote: 'High-priority objective ready for team commitment.',
      isBlocked: false,
      dependencyReasons: []
    };
  }

  return {
    status: 'AVAILABLE',
    progressPct: 10,
    currentStage: 'Ready for Tasking',
    outcomeNote: 'Available for Commander assignment.',
    isBlocked: false,
    dependencyReasons: []
  };
}

export function evaluateObjectivesProgress(
  scenario: ScenarioDefinition,
  chapterIndex: number,
  chapterProgress: number,
  missionElapsedS: number,
  issuedCommands: readonly IssuedCommandRecord[],
  facilitySystems: FacilitySystemStates,
  advisorState: QnxAdvisorState,
  decisionState: EvaluatedDecisionState,
  snapshot: DigitalTwinSnapshot,
  failureReasons: readonly string[]
): {
  readonly objectives: readonly EvaluatedMissionObjective[];
  readonly teamObjectives: readonly TeamObjectiveSummary[];
  readonly overallProgressPct: number;
  readonly totalScoreDelta: number;
} {
  const catalog = buildScenarioObjectivesCatalog(scenario);
  const chapterNumber = chapterIndex + 1;
  const completedIds = new Set<string>();
  const evaluated: EvaluatedMissionObjective[] = [];

  for (const def of catalog) {
    const res = computeObjectiveRawStatus(
      def,
      chapterNumber,
      chapterProgress,
      missionElapsedS,
      issuedCommands,
      facilitySystems,
      completedIds,
      scenario.id,
      failureReasons
    );

    if (res.status === 'COMPLETED') {
      completedIds.add(def.id);
    }

    const assignedTeam = def.requiredTeams[0] ?? null;
    const teamAvail = assignedTeam ? decisionState.teamAvailability[assignedTeam] : undefined;
    const remainingEtaS =
      res.status === 'COMPLETED' || res.status === 'CANCELLED'
        ? 0
        : Math.max(2, Math.round(def.estimatedTimeS * (1 - res.progressPct / 100)));

    const hazardPeak = Math.max(
      advisorState.buildingAnalysis.victimRiskPct,
      advisorState.buildingAnalysis.responderRiskPct
    );
    const riskLevel: EvaluatedMissionObjective['riskLevel'] =
      def.priority === 'MISSION CRITICAL' || hazardPeak >= 70
        ? 'CRITICAL'
        : def.priority === 'LIFE SAFETY' || hazardPeak >= 45
          ? 'HIGH'
          : snapshot.fires.length > 0
            ? 'MEDIUM'
            : 'LOW';

    evaluated.push({
      ...def,
      status: res.status,
      progressPct: res.progressPct,
      remainingEtaS,
      assignedTeam,
      currentStage:
        teamAvail?.activeCommand && res.status === 'IN_PROGRESS'
          ? `${teamAvail.executionStage} (${teamAvail.activeCommand.command})`
          : res.currentStage,
      riskLevel,
      isBlocked: res.isBlocked,
      dependencyReasons: res.dependencyReasons,
      outcomeNote: res.outcomeNote
    });
  }

  const teamObjectives: TeamObjectiveSummary[] = ALL_HUMAN_TEAMS.map((team) => {
    const activeForTeam =
      evaluated.find(
        (o) =>
          o.requiredTeams.includes(team) &&
          (o.status === 'IN_PROGRESS' || o.status === 'ACTIVE' || o.status === 'WAITING')
      ) ??
      evaluated.find((o) => o.requiredTeams.includes(team) && o.status === 'AVAILABLE') ??
      evaluated.find((o) => o.requiredTeams.includes(team));

    return {
      team,
      objectiveTitle: activeForTeam?.title ?? 'Perimeter Standby',
      status: activeForTeam?.status ?? 'AVAILABLE',
      progressPct: activeForTeam?.progressPct ?? 0,
      location: activeForTeam?.location ?? scenario.originZone
    };
  });

  const nonOptional = evaluated.filter((o) => o.category !== 'Optional' && o.category !== 'Hidden');
  const overallProgressPct = Math.round(
    nonOptional.reduce((sum, o) => sum + o.progressPct, 0) / Math.max(1, nonOptional.length)
  );

  let totalScoreDelta = 0;
  for (const o of evaluated) {
    if (o.status === 'COMPLETED') totalScoreDelta += o.rewardPoints;
    if (o.status === 'FAILED' || o.status === 'EXPIRED') totalScoreDelta -= o.penaltyPoints;
  }

  return {
    objectives: evaluated,
    teamObjectives,
    overallProgressPct,
    totalScoreDelta
  };
}
