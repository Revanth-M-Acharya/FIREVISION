import type { QnxAdvisorState } from '../advisor/advisorTypes';
import type { MissionStateSnapshot } from '../mission/missionTypes';
import type { CommandQualityMetrics } from './CommandQualityEngine';
import type { DecisionImpactRecord } from './DecisionImpactEngine';
import type { MissionHealthMetrics } from './MissionHealthEngine';
import type { ResourceImpactMetrics } from './ResourceAnalysisEngine';

export type CommandEvaluationRating =
  | 'PERFECT'
  | 'EXCELLENT'
  | 'GOOD'
  | 'SATISFACTORY'
  | 'POOR'
  | 'CRITICAL FAILURE';

export interface LiveConsequenceMetrics {
  readonly missionSuccessPct: number;
  readonly buildingStabilityPct: number;
  readonly responderSafetyPct: number;
  readonly civilianSafetyPct: number;
  readonly hazardContainmentPct: number;
  readonly commandConfidencePct: number;
}

export interface QnxAnalyticalExplanations {
  readonly whyScoreChanged: string;
  readonly whyRiskChanged: string;
  readonly whyRecommendationChanged: string;
  readonly whyMissionHealthChanged: string;
}

export interface MissionOutcomeEvaluation {
  readonly rating: CommandEvaluationRating;
  readonly compositeScore: number;
  readonly liveMetrics: LiveConsequenceMetrics;
  readonly completedObjectivesCount: number;
  readonly pendingObjectivesCount: number;
  readonly failureCount: number;
  readonly qnxExplanations: QnxAnalyticalExplanations;
}

export function evaluateMissionOutcome(
  health: MissionHealthMetrics,
  quality: CommandQualityMetrics,
  resources: ResourceImpactMetrics,
  impacts: readonly DecisionImpactRecord[],
  missionState: MissionStateSnapshot,
  advisorState: QnxAdvisorState
): MissionOutcomeEvaluation {
  const clamp = (v: number) => Math.max(5, Math.min(100, Math.round(v)));

  const completedCount = missionState.completedObjectives.length;
  const pendingCount =
    missionState.currentObjectives.length + missionState.upcomingObjectives.length;
  const failureCount =
    missionState.failedObjectives.length + missionState.activeFailureReasons.length;

  const impactScoreSum = impacts.reduce((s, i) => s + i.scoreDelta, 0);

  const compositeScore = Math.max(
    0,
    Math.min(
      100,
      Math.round(
        health.overallMissionStabilityPct * 0.45 +
          quality.overallTacticalQualityPct * 0.35 +
          resources.missionCapacityPct * 0.2 -
          failureCount * 11
      )
    )
  );

  const rating: CommandEvaluationRating =
    compositeScore >= 93 && failureCount === 0
      ? 'PERFECT'
      : compositeScore >= 82 && failureCount === 0
        ? 'EXCELLENT'
        : compositeScore >= 70
          ? 'GOOD'
          : compositeScore >= 55
            ? 'SATISFACTORY'
            : compositeScore >= 38
              ? 'POOR'
              : 'CRITICAL FAILURE';

  const liveMetrics: LiveConsequenceMetrics = {
    missionSuccessPct: clamp(
      missionState.overallProgressPct * 0.35 +
        health.overallMissionStabilityPct * 0.45 +
        quality.decisionAccuracyPct * 0.2
    ),
    buildingStabilityPct: health.buildingSafetyPct,
    responderSafetyPct: clamp(
      100 -
        advisorState.buildingAnalysis.responderRiskPct * 0.65 -
        resources.responderFatiguePct * 0.15
    ),
    civilianSafetyPct: health.lifeSafetyPct,
    hazardContainmentPct: health.containmentPct,
    commandConfidencePct: clamp(
      advisorState.recommendation.confidencePct * 0.5 +
        quality.overallTacticalQualityPct * 0.5 -
        failureCount * 6
    )
  };

  const whyScoreChanged =
    impacts.length === 0
      ? `Baseline tactical rating active; mission objective delta at ${missionState.totalScoreDelta >= 0 ? `+${missionState.totalScoreDelta}` : missionState.totalScoreDelta}.`
      : `Net impact delta (${impactScoreSum >= 0 ? `+${impactScoreSum}` : impactScoreSum}) reflects ${impacts.filter((i) => i.positive).length} timely command(s) and ${impacts.filter((i) => !i.positive).length} penalty/delay event(s).`;

  const whyRiskChanged =
    failureCount > 0 || quality.expiredDecisionsCount > 0
      ? `Risk elevated due to ${failureCount} tactical failure(s) / ${quality.expiredDecisionsCount} expired checkpoint window(s).`
      : `Smoke (${advisorState.buildingAnalysis.smokeSpreadPct}%) and temperature (${advisorState.buildingAnalysis.temperatureC}°C) remain within containment projection.`;

  const whyRecommendationChanged = `QNX adapted primary focus to [${advisorState.recommendation.primaryTeam}: ${advisorState.recommendation.primaryAction}] at ${advisorState.recommendation.confidencePct}% confidence.`;

  const whyMissionHealthChanged =
    health.overallMissionStabilityPct >= 75
      ? `Mission stability strong (${health.overallMissionStabilityPct}%) backed by ${health.containmentPct}% containment and ${health.evacuationPct}% evacuation.`
      : `Mission stability strained (${health.overallMissionStabilityPct}%); prioritize hazard isolation and EMS staging to lift safety margin.`;

  return {
    rating,
    compositeScore,
    liveMetrics,
    completedObjectivesCount: completedCount,
    pendingObjectivesCount: pendingCount,
    failureCount,
    qnxExplanations: {
      whyScoreChanged,
      whyRiskChanged,
      whyRecommendationChanged,
      whyMissionHealthChanged
    }
  };
}
