import type { ScenarioDefinition } from '../../../director/ScenarioCatalog';
import type { RadioTransmission } from '../../../director/radio/radioTypes';
import type { QnxOrchestrationState } from '../../../simulation/QnxOrchestrationEngine';
import type { DigitalTwinSnapshot } from '../../../types/snapshot';
import type {
  EvaluatedDecisionState,
  FacilitySystemStates,
  IssuedCommandRecord
} from '../decisions/decisionTypes';
import type { TabletEmergencyLevel, TabletMissionStatus } from '../tabletSyncSelectors';
import type { TabletOperationsModel } from '../tabletTeamModels';
import type { QnxAdvisorState } from './advisorTypes';
import { evaluateDecisionReviews } from './DecisionReviewEngine';
import { buildMissionSummary } from './MissionSummaryEngine';
import { buildPredictionForecast } from './PredictionEngine';
import { buildAdvisorRecommendation } from './RecommendationEngine';
import {
  buildAdvisorAlerts,
  evaluateBuildingAnalysis,
  evaluateTeamsForAdvisor
} from './RiskAssessmentEngine';

export interface EvaluateQnxAdvisorInput {
  readonly snapshot: DigitalTwinSnapshot;
  readonly scenario: ScenarioDefinition;
  readonly chapterIndex: number;
  readonly chapterProgress: number;
  readonly missionElapsedS: number;
  readonly operations: TabletOperationsModel;
  readonly decisionState: EvaluatedDecisionState;
  readonly issuedCommands: readonly IssuedCommandRecord[];
  readonly loggedExpiredCheckpoints: readonly string[];
  readonly facilitySystems: FacilitySystemStates;
  readonly qnx: QnxOrchestrationState;
  readonly radioDelivered: readonly RadioTransmission[];
  readonly missionStatus: TabletMissionStatus;
  readonly emergencyLevel: TabletEmergencyLevel;
}

export function evaluateQnxAdvisorState(input: EvaluateQnxAdvisorInput): QnxAdvisorState {
  const {
    snapshot,
    scenario,
    chapterIndex,
    chapterProgress,
    missionElapsedS,
    operations,
    decisionState,
    issuedCommands,
    loggedExpiredCheckpoints,
    facilitySystems,
    qnx,
    radioDelivered,
    missionStatus,
    emergencyLevel
  } = input;

  const buildingAnalysis = evaluateBuildingAnalysis(
    snapshot,
    scenario,
    chapterIndex,
    chapterProgress,
    facilitySystems
  );
  const teamEvaluations = evaluateTeamsForAdvisor(operations, decisionState, snapshot);
  const alerts = buildAdvisorAlerts(buildingAnalysis, decisionState, scenario);
  const recommendation = buildAdvisorRecommendation(
    scenario,
    buildingAnalysis,
    teamEvaluations,
    decisionState
  );
  const predictions = buildPredictionForecast(buildingAnalysis, missionElapsedS);
  const decisionReviews = evaluateDecisionReviews(
    issuedCommands,
    decisionState.checkpoints,
    loggedExpiredCheckpoints
  );
  const { missionIntelligence, radioSummary } = buildMissionSummary(
    buildingAnalysis,
    operations,
    facilitySystems,
    decisionState,
    qnx,
    radioDelivered,
    snapshot,
    missionStatus,
    emergencyLevel
  );

  const chapter = scenario.chapters[chapterIndex] ?? scenario.chapters[0]!;
  const currentSituation = `${scenario.title} (${scenario.originZone}) — Phase ${String(chapter.index).padStart(2, '0')}: ${chapter.title}. Temperature ${buildingAnalysis.temperatureC}°C, smoke ${buildingAnalysis.smokeSpreadPct}%.`;
  const missionAssessment =
    buildingAnalysis.victimRiskPct >= 55
      ? `ELEVATED LIFE-SAFETY LOAD: ${missionIntelligence.civilianStatus}; ${decisionState.pendingCount} tactical checkpoint(s) pending Commander authority.`
      : `CONTROLLED OPERATIONS: ${missionStatus} active at ${buildingAnalysis.missionProgressPct}% progression with deterministic QNX telemetry nominal.`;
  const threatAnalysis = `Fire ${buildingAnalysis.fireGrowthKw} kW | Gas ${buildingAnalysis.gasSpreadPpm} ppm | Visibility ${buildingAnalysis.visibilityM.toFixed(1)} m | Electrical ${buildingAnalysis.electricalRiskLevel}.`;
  const predictedRisk = predictions.missionOutcomeForecast;

  return {
    currentSituation,
    missionAssessment,
    threatAnalysis,
    predictedRisk,
    buildingAnalysis,
    teamEvaluations,
    alerts,
    recommendation,
    predictions,
    missionIntelligence,
    radioSummary,
    decisionReviews
  };
}
