import { formatDurationSeconds } from '../../../utils/formatters';
import type { DecisionCheckpoint, IssuedCommandRecord } from '../decisions/decisionTypes';
import type { EvaluatedMissionObjective } from '../mission/missionTypes';

export interface DecisionImpactRecord {
  readonly id: string;
  readonly decisionTitle: string;
  readonly team: string;
  readonly timestampLabel: string;
  readonly elapsedS: number;
  readonly resultLabel: 'Optimal' | 'Acceptable' | 'Suboptimal' | 'Missed';
  readonly immediateConsequence: string;
  readonly delayedConsequence: string;
  readonly potentialConsequence: string;
  readonly strategicConsequence: string;
  readonly scoreDelta: number;
  readonly positive: boolean;
}

export interface PostObjectiveReviewRecord {
  readonly objectiveId: string;
  readonly title: string;
  readonly whatHappened: string;
  readonly why: string;
  readonly result: string;
  readonly recommendation: string;
  readonly betterAlternative: string;
}

export function evaluateDecisionImpacts(
  issuedCommands: readonly IssuedCommandRecord[],
  checkpoints: readonly DecisionCheckpoint[],
  expiredCheckpointIds: readonly string[],
  missionElapsedS: number
): readonly DecisionImpactRecord[] {
  const impacts: DecisionImpactRecord[] = [];

  for (const cmd of issuedCommands) {
    const cp = cmd.checkpointId ? checkpoints.find((c) => c.id === cmd.checkpointId) : undefined;
    const opt = cp?.options.find((o) => o.command === cmd.command && o.team === cmd.team);

    if (opt?.followsQnx) {
      impacts.push({
        id: `imp-${cmd.id}`,
        decisionTitle: `${cmd.command} — ${cmd.team}`,
        team: cmd.team,
        timestampLabel: cmd.issuedTimeLabel,
        elapsedS: cmd.issuedAtS,
        resultLabel: 'Optimal',
        immediateConsequence: cmd.resultSummary,
        delayedConsequence: 'Rescue corridor and compartment boundaries remain stable.',
        potentialConsequence: 'Prevents secondary flashover or smoke migration.',
        strategicConsequence: 'Accelerates downstream suppression and recovery windows.',
        scoreDelta: 45,
        positive: true
      });
    } else if (cmd.status === 'Warning') {
      impacts.push({
        id: `imp-${cmd.id}`,
        decisionTitle: `${cmd.command} — ${cmd.team}`,
        team: cmd.team,
        timestampLabel: cmd.issuedTimeLabel,
        elapsedS: cmd.issuedAtS,
        resultLabel: 'Suboptimal',
        immediateConsequence: 'Smoke/hazard exposure increased on active approach path.',
        delayedConsequence: 'Medical triage workload and objective ETA extended.',
        potentialConsequence: 'Escalates SCBA depletion across entry teams.',
        strategicConsequence: 'Requires QNX re-routing and additional containment action.',
        scoreDelta: -30,
        positive: false
      });
    } else {
      impacts.push({
        id: `imp-${cmd.id}`,
        decisionTitle: `${cmd.command} — ${cmd.team}`,
        team: cmd.team,
        timestampLabel: cmd.issuedTimeLabel,
        elapsedS: cmd.issuedAtS,
        resultLabel: 'Acceptable',
        immediateConsequence: cmd.resultSummary,
        delayedConsequence: 'Maintains baseline tactical posture inside perimeter.',
        potentialConsequence: 'Slightly higher resource draw than QNX primary route.',
        strategicConsequence: 'Preserves secondary reserve options.',
        scoreDelta: 20,
        positive: true
      });
    }
  }

  for (let i = 0; i < expiredCheckpointIds.length; i++) {
    const cpId = expiredCheckpointIds[i]!;
    const cp = checkpoints.find((c) => c.id === cpId);
    const expTimeS = cp ? cp.triggerElapsedS + cp.windowDurationS : missionElapsedS;
    impacts.push({
      id: `imp-exp-${cpId}`,
      decisionTitle: cp ? `Delayed Response: ${cp.title}` : `Expired Window (${cpId})`,
      team: cp?.qnxRecommendation.recommendedTeam ?? 'ALPHA TEAM',
      timestampLabel: formatDurationSeconds(expTimeS),
      elapsedS: expTimeS,
      resultLabel: 'Missed',
      immediateConsequence: 'Thermal/atmospheric hazard expanded unmitigated.',
      delayedConsequence: 'Downstream rescue objectives delayed by 20–30 seconds.',
      potentialConsequence: 'Advisor confidence and overall mission stability lowered.',
      strategicConsequence: 'Issue recovery directive immediately to regain margin.',
      scoreDelta: -35,
      positive: false
    });
  }

  return impacts.sort((a, b) => b.elapsedS - a.elapsedS);
}

export function buildPostObjectiveReviews(
  objectives: readonly EvaluatedMissionObjective[]
): readonly PostObjectiveReviewRecord[] {
  return objectives
    .filter((o) => o.status === 'COMPLETED' || o.status === 'FAILED' || o.status === 'EXPIRED')
    .slice(0, 6)
    .map((o) => {
      const failed = o.status === 'FAILED' || o.status === 'EXPIRED';
      return {
        objectiveId: o.id,
        title: o.title,
        whatHappened: o.outcomeNote,
        why: failed
          ? 'Required precondition or decision window elapsed under rising hazard.'
          : 'Prerequisite dependencies satisfied cleanly with synchronized team execution.',
        result: `${o.status} (${o.progressPct}%) • ${failed ? `-${o.penaltyPoints}` : `+${o.rewardPoints}`} pts`,
        recommendation: failed
          ? `Deploy ${o.requiredTeams[0]} immediately with QNX primary staging.`
          : 'Maintain coordinated telemetry monitoring through facility handover.',
        betterAlternative: failed
          ? `Trigger [${o.matchingCommands[0] ?? 'Dispatch Team'}] earlier in Phase ${o.unlockChapter}.`
          : 'Execution matched optimal QNX timing benchmark.'
      };
    });
}
