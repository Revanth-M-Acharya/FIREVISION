import type { QnxAdvisorState } from '../advisor/advisorTypes';
import type { CommanderAnalyticsSnapshot } from '../analytics/ConsequenceEngine';
import type { FacilitySystemStates, IssuedCommandRecord } from '../decisions/decisionTypes';
import type { MissionStateSnapshot } from '../mission/missionTypes';

export interface CategoryScoreSet {
  readonly lifeSafety: number;
  readonly hazardContainment: number;
  readonly evacuation: number;
  readonly fireSuppression: number;
  readonly medical: number;
  readonly command: number;
  readonly communication: number;
  readonly resourceManagement: number;
  readonly decisionTiming: number;
  readonly situationAwareness: number;
}

export interface MissionScoreBreakdown {
  readonly missionScore: number; // 0-1000
  readonly categoryScores: CategoryScoreSet;
  readonly scoreFactors: {
    readonly lifeSafetyComponent: number;
    readonly buildingProtectionComponent: number;
    readonly missionTimeComponent: number;
    readonly objectivesComponent: number;
    readonly decisionAccuracyComponent: number;
    readonly responseTimeComponent: number;
    readonly resourceUsageComponent: number;
    readonly communicationComponent: number;
    readonly riskReductionComponent: number;
    readonly missionCompletionComponent: number;
  };
}

export function evaluateMissionScoring(
  analytics: CommanderAnalyticsSnapshot,
  missionState: MissionStateSnapshot,
  advisorState: QnxAdvisorState,
  facilitySystems: FacilitySystemStates,
  issuedCommands: readonly IssuedCommandRecord[],
  missionElapsedS: number
): MissionScoreBreakdown {
  const clamp100 = (n: number) => Math.max(0, Math.min(100, Math.round(n)));

  const h = analytics.health;
  const q = analytics.commandQuality;
  const r = analytics.resources;

  const suppressionBonus =
    (facilitySystems.sprinklersEnabled ? 12 : 0) +
    (facilitySystems.powerIsolated ? 10 : 0) -
    analytics.outcome.failureCount * 10;

  const awarenessBonus =
    (advisorState.buildingAnalysis.escapeRoutesClear /
      Math.max(1, advisorState.buildingAnalysis.escapeRoutesTotal)) *
      20 +
    (issuedCommands.length > 0 ? 12 : 0);

  const categoryScores: CategoryScoreSet = {
    lifeSafety: h.lifeSafetyPct,
    hazardContainment: h.containmentPct,
    evacuation: h.evacuationPct,
    fireSuppression: clamp100(
      h.hazardControlPct * 0.72 + missionState.overallProgressPct * 0.2 + suppressionBonus
    ),
    medical: h.medicalPct,
    command: q.overallTacticalQualityPct,
    communication: h.communicationPct,
    resourceManagement: clamp100(100 - r.responderFatiguePct * 0.35 - r.scbaUsagePct * 0.25),
    decisionTiming: q.decisionTimingPct,
    situationAwareness: clamp100(h.infrastructurePct * 0.65 + awarenessBonus)
  };

  // Weighted 10-factor sum totaling 0-1000
  const lifeSafetyComponent = Math.round(categoryScores.lifeSafety * 1.4); // max 140
  const buildingProtectionComponent = Math.round(h.buildingSafetyPct * 1.0); // max 100
  const missionTimeComponent = Math.round(
    clamp100(100 - Math.max(0, missionElapsedS - 120) * 0.4) * 0.8
  ); // max 80
  const objectivesComponent = Math.round(missionState.overallProgressPct * 1.2); // max 120
  const decisionAccuracyComponent = Math.round(q.decisionAccuracyPct * 1.1); // max 110
  const responseTimeComponent = Math.round(categoryScores.decisionTiming * 0.9); // max 90
  const resourceUsageComponent = Math.round(categoryScores.resourceManagement * 0.8); // max 80
  const communicationComponent = Math.round(categoryScores.communication * 0.8); // max 80
  const riskReductionComponent = Math.round(categoryScores.hazardContainment * 1.0); // max 100
  const missionCompletionComponent = Math.round(
    clamp100(analytics.outcome.liveMetrics.missionSuccessPct) * 1.0
  ); // max 100

  const rawTotal =
    lifeSafetyComponent +
    buildingProtectionComponent +
    missionTimeComponent +
    objectivesComponent +
    decisionAccuracyComponent +
    responseTimeComponent +
    resourceUsageComponent +
    communicationComponent +
    riskReductionComponent +
    missionCompletionComponent;

  const penalty = analytics.outcome.failureCount * 45 + q.expiredDecisionsCount * 25;
  const missionScore = Math.max(0, Math.min(1000, rawTotal - penalty));

  return {
    missionScore,
    categoryScores,
    scoreFactors: {
      lifeSafetyComponent,
      buildingProtectionComponent,
      missionTimeComponent,
      objectivesComponent,
      decisionAccuracyComponent,
      responseTimeComponent,
      resourceUsageComponent,
      communicationComponent,
      riskReductionComponent,
      missionCompletionComponent
    }
  };
}
