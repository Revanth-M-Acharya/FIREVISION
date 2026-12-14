import type { QnxAdvisorState } from '../advisor/advisorTypes';
import type { DecisionCheckpoint, IssuedCommandRecord } from '../decisions/decisionTypes';

export interface CommandQualityMetrics {
  readonly decisionTimingPct: number;
  readonly correctTeamPct: number;
  readonly correctPriorityPct: number;
  readonly correctOrderPct: number;
  readonly correctResourcePct: number;
  readonly avgResponseTimeS: number;
  readonly missedOpportunitiesCount: number;
  readonly expiredDecisionsCount: number;
  readonly overallTacticalQualityPct: number;
  readonly decisionAccuracyPct: number;
}

export function evaluateCommandQuality(
  issuedCommands: readonly IssuedCommandRecord[],
  checkpoints: readonly DecisionCheckpoint[],
  expiredCheckpointIds: readonly string[],
  advisorState: QnxAdvisorState
): CommandQualityMetrics {
  const clamp = (val: number) => Math.max(0, Math.min(100, Math.round(val)));
  const reviews = advisorState.decisionReviews;
  const totalCmds = issuedCommands.length;
  const expiredCount = expiredCheckpointIds.length;

  const optimalCount = reviews.filter((r) => r.analysis === 'Optimal Decision').length;
  const acceptableCount = reviews.filter((r) => r.analysis === 'Acceptable Command').length;
  const warningCount = issuedCommands.filter((c) => c.status === 'Warning').length;

  const totalActionsAndMisses = totalCmds + expiredCount;
  if (totalActionsAndMisses === 0) {
    return {
      decisionTimingPct: 88,
      correctTeamPct: 90,
      correctPriorityPct: 90,
      correctOrderPct: 90,
      correctResourcePct: 92,
      avgResponseTimeS: 0,
      missedOpportunitiesCount: 0,
      expiredDecisionsCount: 0,
      overallTacticalQualityPct: 89,
      decisionAccuracyPct: 90
    };
  }

  let timingSum = 0;
  let responseTimeSumS = 0;
  let checkpointCmdCount = 0;
  for (const cmd of issuedCommands) {
    const cp = cmd.checkpointId ? checkpoints.find((c) => c.id === cmd.checkpointId) : undefined;
    if (cp) {
      const delayS = Math.max(1, Math.round(cmd.issuedAtS - cp.triggerElapsedS));
      responseTimeSumS += delayS;
      checkpointCmdCount += 1;
      timingSum += delayS <= 12 ? 98 : delayS <= 22 ? 84 : 65;
    } else {
      timingSum += cmd.status === 'Warning' ? 55 : 85;
    }
  }

  const decisionTimingPct = clamp(timingSum / Math.max(1, totalCmds) - expiredCount * 14);
  const correctTeamPct = clamp(
    (optimalCount * 100 + acceptableCount * 82) / Math.max(1, totalCmds) - warningCount * 12
  );
  const correctPriorityPct = clamp(94 - expiredCount * 15 - warningCount * 10);
  const correctOrderPct = clamp(95 - warningCount * 15 - expiredCount * 10);
  const correctResourcePct = clamp(96 - warningCount * 12 - expiredCount * 8);

  const avgResponseTimeS =
    checkpointCmdCount > 0 ? Math.round(responseTimeSumS / checkpointCmdCount) : 0;

  const decisionAccuracyPct = clamp(
    (optimalCount * 100 + acceptableCount * 78) / Math.max(1, totalActionsAndMisses)
  );

  const overallTacticalQualityPct = clamp(
    decisionTimingPct * 0.25 +
      correctTeamPct * 0.25 +
      correctPriorityPct * 0.2 +
      correctOrderPct * 0.15 +
      correctResourcePct * 0.15
  );

  return {
    decisionTimingPct,
    correctTeamPct,
    correctPriorityPct,
    correctOrderPct,
    correctResourcePct,
    avgResponseTimeS,
    missedOpportunitiesCount: expiredCount,
    expiredDecisionsCount: expiredCount,
    overallTacticalQualityPct,
    decisionAccuracyPct
  };
}
