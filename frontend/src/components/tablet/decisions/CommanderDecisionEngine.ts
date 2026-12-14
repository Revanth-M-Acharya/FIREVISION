import type { ScenarioDefinition } from '../../../director/ScenarioCatalog';
import type { DigitalTwinSnapshot } from '../../../types/snapshot';
import type { TabletOperationsModel, TeamUnitId } from '../tabletTeamModels';
import { buildScenarioDecisionCheckpoints } from './ScenarioDecisionCheckpoints';
import type {
  CommandActionType,
  CommandConfirmationStage,
  DecisionCheckpoint,
  EvaluatedDecisionState,
  IssuedCommandRecord,
  ResourceRequirementKind,
  TeamAvailabilityInfo,
  TeamExecutionStage
} from './decisionTypes';

const ALL_TEAMS: readonly TeamUnitId[] = [
  'ALPHA TEAM',
  'BRAVO TEAM',
  'CHARLIE TEAM',
  'HAZMAT TEAM',
  'EMS TEAM',
  'POLICE',
  'SECURITY'
];

export const CONFIRMATION_STAGES: readonly CommandConfirmationStage[] = [
  'Command Issued',
  'Team Assigned',
  'Acknowledged',
  'En Route',
  'Executing',
  'Completed',
  'Reported'
];

function executionStageForCommand(
  cmd: IssuedCommandRecord,
  elapsedS: number
): { stage: TeamExecutionStage; confirmIdx: number } {
  const dt = Math.max(0, elapsedS - cmd.issuedAtS);
  const dur = Math.max(6, cmd.executionDurationS);
  const ratio = dt / dur;

  if (cmd.command === 'Recall Team') {
    if (ratio < 0.7) return { stage: 'RETURNING', confirmIdx: 4 };
    return { stage: 'STANDBY', confirmIdx: 6 };
  }
  if (cmd.command === 'Hold Position') {
    return { stage: ratio < 0.8 ? 'STANDBY' : 'READY', confirmIdx: ratio < 0.5 ? 3 : 6 };
  }

  if (ratio < 0.12) return { stage: 'READY', confirmIdx: 1 };
  if (ratio < 0.3) return { stage: 'MOVING', confirmIdx: 3 };
  if (ratio < 0.45) return { stage: 'ARRIVED', confirmIdx: 4 };
  if (ratio < 0.85) {
    const activeStage: TeamExecutionStage =
      cmd.command === 'Prioritize Rescue' || cmd.command === 'Request EMS'
        ? 'RESCUING'
        : cmd.command === 'Enable Sprinklers' || cmd.command === 'Dispatch Team'
          ? 'SUPPRESSING'
          : 'CONTAINING';
    return { stage: activeStage, confirmIdx: 4 };
  }
  if (ratio < 1.0) return { stage: 'RETURNING', confirmIdx: 5 };
  return { stage: 'STANDBY', confirmIdx: 6 };
}

export function validateResourceAvailability(
  requirement: ResourceRequirementKind,
  operations: TabletOperationsModel,
  snapshot: DigitalTwinSnapshot
): { readonly ok: boolean; readonly reason: string } {
  if (snapshot.feedStatus === 'Disconnected') {
    return { ok: false, reason: 'QNX Feed Offline' };
  }
  if (requirement === 'SCBA') {
    const scba = operations.resources.find((r) => r.id === 'res-scba');
    if (scba && (scba.status === 'Unavailable' || scba.available <= 0)) {
      return { ok: false, reason: 'No SCBA Cylinders Available' };
    }
  }
  if (requirement === 'Medical') {
    const med = operations.resources.find((r) => r.id === 'res-med-kits');
    if (med && med.available <= 0) {
      return { ok: false, reason: 'Medical Kits Depleted' };
    }
  }
  if (requirement === 'Foam') {
    const foam = operations.resources.find((r) => r.id === 'res-foam');
    if (foam && foam.available <= 0) {
      return { ok: false, reason: 'Foam Tanks Empty' };
    }
  }
  if (requirement === 'Water') {
    const water = operations.resources.find((r) => r.id === 'res-water');
    if (water && water.available <= 5) {
      return { ok: false, reason: 'Water Pressure Insufficient' };
    }
  }
  return { ok: true, reason: 'Resources Verified' };
}

export function validateTeamAvailability(
  team: TeamUnitId,
  issuedCommands: readonly IssuedCommandRecord[],
  operations: TabletOperationsModel,
  missionElapsedS: number
): TeamAvailabilityInfo {
  const members = operations.responders.filter((r) => r.team === team);
  const offlineOrInjured = members.every((m) => m.status === 'OFFLINE' || m.healthPct < 55);
  const avgScba = members.reduce((acc, m) => acc + m.scbaAirPct, 0) / Math.max(1, members.length);

  // Find latest command assigned to this team
  const teamCmds = issuedCommands.filter((c) => c.team === team);
  const latestCmd = teamCmds.length > 0 ? teamCmds[teamCmds.length - 1]! : null;

  if (offlineOrInjured && members.length > 0) {
    return {
      team,
      available: false,
      reason: 'Injured / Offline',
      cooldownRemainingS: 0,
      executionStage: 'STANDBY',
      activeCommand: latestCmd,
      confirmationStage: null
    };
  }

  if (avgScba < 18 && (team === 'ALPHA TEAM' || team === 'BRAVO TEAM' || team === 'CHARLIE TEAM')) {
    return {
      team,
      available: false,
      reason: 'No Air (Low SCBA)',
      cooldownRemainingS: 0,
      executionStage: 'RETURNING',
      activeCommand: latestCmd,
      confirmationStage: null
    };
  }

  if (latestCmd) {
    const elapsedSince = missionElapsedS - latestCmd.issuedAtS;
    if (elapsedSince >= 0 && elapsedSince < latestCmd.executionDurationS) {
      const { stage, confirmIdx } = executionStageForCommand(latestCmd, missionElapsedS);
      return {
        team,
        available: false,
        reason: `Busy (${stage})`,
        cooldownRemainingS: Math.ceil(latestCmd.executionDurationS - elapsedSince),
        executionStage: stage,
        activeCommand: latestCmd,
        confirmationStage: CONFIRMATION_STAGES[confirmIdx] ?? 'Executing'
      };
    }
    if (missionElapsedS < latestCmd.cooldownUntilS) {
      return {
        team,
        available: false,
        reason: 'Cooldown Active',
        cooldownRemainingS: Math.ceil(latestCmd.cooldownUntilS - missionElapsedS),
        executionStage: 'STANDBY',
        activeCommand: latestCmd,
        confirmationStage: 'Reported'
      };
    }
  }

  return {
    team,
    available: true,
    reason: 'Available',
    cooldownRemainingS: 0,
    executionStage: latestCmd ? 'STANDBY' : 'READY',
    activeCommand: latestCmd,
    confirmationStage: latestCmd ? 'Reported' : null
  };
}

export function evaluateCommanderDecisionEngine(input: {
  readonly scenario: ScenarioDefinition;
  readonly missionElapsedS: number;
  readonly issuedCommands: readonly IssuedCommandRecord[];
  readonly decidedCheckpointIds: Readonly<Record<string, string>>;
  readonly operations: TabletOperationsModel;
  readonly snapshot: DigitalTwinSnapshot;
}): EvaluatedDecisionState {
  const checkpoints = buildScenarioDecisionCheckpoints(input.scenario);

  const expiredCheckpointIds: string[] = [];
  let activeCheckpoint: DecisionCheckpoint | null = null;
  let remainingWindowS = 0;
  let pendingCount = 0;

  for (const cp of checkpoints) {
    const isResolved = Boolean(input.decidedCheckpointIds[cp.id]);
    if (isResolved) continue;

    if (input.missionElapsedS >= cp.triggerElapsedS) {
      const expiresAt = cp.triggerElapsedS + cp.windowDurationS;
      if (input.missionElapsedS > expiresAt) {
        expiredCheckpointIds.push(cp.id);
      } else {
        pendingCount += 1;
        if (!activeCheckpoint) {
          activeCheckpoint = cp;
          remainingWindowS = Math.max(0, Math.ceil(expiresAt - input.missionElapsedS));
        }
      }
    }
  }

  const availabilityEntries = ALL_TEAMS.map((team) => [
    team,
    validateTeamAvailability(team, input.issuedCommands, input.operations, input.missionElapsedS)
  ]);
  const teamAvailability = Object.fromEntries(availabilityEntries) as Record<
    TeamUnitId,
    TeamAvailabilityInfo
  >;

  const lastCmd =
    input.issuedCommands.length > 0 ? input.issuedCommands[input.issuedCommands.length - 1]! : null;

  let latestConfirmationIndex = -1;
  if (lastCmd) {
    latestConfirmationIndex = executionStageForCommand(lastCmd, input.missionElapsedS).confirmIdx;
  }

  const latestFeedback = lastCmd
    ? lastCmd.qnxFeedback
    : expiredCheckpointIds.length > 0
      ? 'Warning: Previous decision window elapsed — "No commander response." logged.'
      : activeCheckpoint
        ? `QNX Recommendation Ready: ${activeCheckpoint.qnxRecommendation.suggestedAction}`
        : 'QNX Monitoring Nominal — Awaiting next tactical decision checkpoint.';

  return {
    checkpoints,
    activeCheckpoint,
    remainingWindowS,
    expiredCheckpointIds,
    pendingCount,
    teamAvailability,
    confirmationPipeline: CONFIRMATION_STAGES,
    latestConfirmationIndex,
    latestFeedback
  };
}

export function defaultCommandCooldownS(command: CommandActionType): {
  executionS: number;
  cooldownS: number;
} {
  if (command === 'Recall Team' || command === 'Hold Position') {
    return { executionS: 6, cooldownS: 8 };
  }
  if (
    command === 'Seal Fire Door' ||
    command === 'Shutdown HVAC' ||
    command === 'Isolate Power' ||
    command === 'Close Dampers' ||
    command === 'Enable Sprinklers'
  ) {
    return { executionS: 7, cooldownS: 9 };
  }
  return { executionS: 10, cooldownS: 12 };
}
