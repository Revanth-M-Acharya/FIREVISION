import type { DecisionCheckpoint, IssuedCommandRecord } from '../decisions/decisionTypes';
import type { DecisionReviewItem } from './advisorTypes';

export function evaluateDecisionReviews(
  issuedCommands: readonly IssuedCommandRecord[],
  checkpoints: readonly DecisionCheckpoint[],
  expiredCheckpointIds: readonly string[]
): readonly DecisionReviewItem[] {
  const reviews: DecisionReviewItem[] = [];

  for (const cmd of [...issuedCommands].reverse().slice(0, 6)) {
    const cp = cmd.checkpointId ? checkpoints.find((c) => c.id === cmd.checkpointId) : undefined;
    const matchedOpt = cp?.options.find((o) => o.command === cmd.command && o.team === cmd.team);

    if (matchedOpt?.followsQnx) {
      reviews.push({
        id: `rev-${cmd.id}`,
        commandLabel: `${cmd.command} @ ${cmd.targetLabel}`,
        team: cmd.team,
        analysis: 'Optimal Decision',
        reason: 'Aligned with QNX multi-sensor route model; minimized exposure and arrival delay.',
        expectedResult: matchedOpt.resultText,
        scoreLabel: 'Excellent'
      });
    } else if (cmd.status === 'Warning') {
      reviews.push({
        id: `rev-${cmd.id}`,
        commandLabel: `${cmd.command} @ ${cmd.targetLabel}`,
        team: cmd.team,
        analysis: 'Suboptimal Delay',
        reason: cmd.qnxFeedback,
        expectedResult: cmd.resultSummary,
        scoreLabel: 'Delayed'
      });
    } else {
      reviews.push({
        id: `rev-${cmd.id}`,
        commandLabel: `${cmd.command} @ ${cmd.targetLabel}`,
        team: cmd.team,
        analysis: 'Acceptable Command',
        reason:
          matchedOpt?.feedbackText ??
          'Manual tactical directive executed safely within responder tolerance.',
        expectedResult: cmd.resultSummary,
        scoreLabel: 'Good'
      });
    }
  }

  for (const expId of expiredCheckpointIds) {
    const cp = checkpoints.find((c) => c.id === expId);
    if (!cp) continue;
    reviews.push({
      id: `rev-exp-${cp.id}`,
      commandLabel: `Checkpoint #${cp.order}: ${cp.title}`,
      team: cp.qnxRecommendation.recommendedTeam,
      analysis: 'No Commander Response',
      reason:
        'Decision window elapsed without manual Commander selection; hazard containment delayed.',
      expectedResult: 'Issue follow-up containment or dispatch directive immediately.',
      scoreLabel: 'Missed'
    });
  }

  return reviews;
}
