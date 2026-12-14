import type { CommanderAnalyticsSnapshot } from '../analytics/ConsequenceEngine';
import type { MissionScoreBreakdown } from './MissionScoringEngine';

export interface LearningInsightsOutput {
  readonly strengths: readonly string[]; // Top 5
  readonly improvements: readonly string[]; // Top 5
}

export function evaluateLearningInsights(
  scoring: MissionScoreBreakdown,
  analytics: CommanderAnalyticsSnapshot
): LearningInsightsOutput {
  const c = scoring.categoryScores;

  const strengthCandidates: { score: number; text: string }[] = [
    { score: c.decisionTiming, text: `Strong decision response timing (${c.decisionTiming}/100).` },
    { score: c.evacuation, text: `Fast organized civilian evacuation (${c.evacuation}/100).` },
    { score: c.command, text: `Proper multi-team allocation and tasking (${c.command}/100).` },
    {
      score: c.hazardContainment,
      text: `Effective compartment & hazard containment (${c.hazardContainment}/100).`
    },
    {
      score: c.communication,
      text: `Disciplined tactical radio clarity (${c.communication}/100).`
    },
    { score: c.lifeSafety, text: `High occupant life-safety preservation (${c.lifeSafety}/100).` },
    {
      score: c.resourceManagement,
      text: `Efficient SCBA & extinguishing resource stewardship (${c.resourceManagement}/100).`
    }
  ];

  const strengths = [...strengthCandidates]
    .sort((a, b) => b.score - a.score)
    .slice(0, 5)
    .map((s) => s.text);

  const improvementCandidates: { deficit: number; text: string }[] = [
    {
      deficit: 100 - c.fireSuppression + analytics.outcome.failureCount * 15,
      text: 'Accelerate electrical isolation and knockdown timing before thermal growth.'
    },
    {
      deficit: 100 - c.medical + (analytics.resources.medicalKitsUsed === 0 ? 12 : 0),
      text: 'Stage EMS triage teams closer to extraction stairwells prior to rescue exit.'
    },
    {
      deficit: 100 - c.hazardContainment,
      text: 'Seal perimeter dampers and fire-rated doors earlier to limit smoke migration.'
    },
    {
      deficit: 100 - c.decisionTiming + analytics.commandQuality.expiredDecisionsCount * 18,
      text: 'Respond inside QNX checkpoint countdown windows to avoid escalated consequences.'
    },
    {
      deficit: 100 - c.resourceManagement + analytics.resources.responderFatiguePct * 0.4,
      text: 'Rotate interior crews earlier to conserve SCBA air and limit responder fatigue.'
    },
    {
      deficit: 100 - c.situationAwareness,
      text: 'Cross-verify secondary compartment sensors before restoring power or ventilation.'
    }
  ];

  const improvements = [...improvementCandidates]
    .sort((a, b) => b.deficit - a.deficit)
    .slice(0, 5)
    .map((i) => i.text);

  return {
    strengths,
    improvements
  };
}
