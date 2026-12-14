import type { TeamUnitId } from '../tabletTeamModels';

export type AdvisorRiskTier = 'GOOD' | 'WARNING' | 'CRITICAL';
export type AdvisorAlertSeverity = 'INFO' | 'WARNING' | 'HIGH' | 'CRITICAL' | 'MISSION';

export interface LiveBuildingAnalysis {
  readonly fireGrowthKw: number;
  readonly smokeSpreadPct: number;
  readonly gasSpreadPpm: number;
  readonly floodProgressPct: number;
  readonly temperatureC: number;
  readonly visibilityM: number;
  readonly airQualityLabel: string;
  readonly victimRiskPct: number;
  readonly responderRiskPct: number;
  readonly buildingDamagePct: number;
  readonly criticalInfraHealthPct: number;
  readonly escapeRoutesClear: number;
  readonly escapeRoutesTotal: number;
  readonly electricalRiskLevel: 'LOW' | 'MODERATE' | 'HIGH';
  readonly structuralStabilityPct: number;
  readonly missionProgressPct: number;
}

export interface TeamAdvisorEvaluation {
  readonly team: TeamUnitId;
  readonly healthPct: number;
  readonly fatiguePct: number;
  readonly scbaRemainingPct: number;
  readonly distanceM: number;
  readonly travelTimeS: number;
  readonly currentTask: string;
  readonly idleTimeS: number;
  readonly radioSignal: string;
  readonly medicalCondition: string;
  readonly missionEfficiencyPct: number;
  readonly available: boolean;
  readonly riskLevel: AdvisorRiskTier;
}

export interface AdvisorAlertCard {
  readonly id: string;
  readonly severity: AdvisorAlertSeverity;
  readonly headline: string;
  readonly detail: string;
}

export interface AlternativeStrategyItem {
  readonly optionLabel: 'Option A' | 'Option B' | 'Option C';
  readonly title: string;
  readonly advantages: string;
  readonly disadvantages: string;
  readonly etaLabel: string;
  readonly risk: 'LOW' | 'MEDIUM' | 'HIGH';
  readonly affectedTeams: readonly TeamUnitId[];
}

export interface AdvisorRecommendationOutput {
  readonly primaryAction: string;
  readonly primaryTeam: TeamUnitId;
  readonly reasonSummary: string;
  readonly confidencePct: number;
  readonly expectedCompletionLabel: string;
  readonly riskLevel: 'LOW' | 'MEDIUM' | 'HIGH';
  readonly reasoningPoints: readonly string[];
  readonly expectedOutcome: string;
  readonly potentialConsequences: string;
  readonly alternatives: readonly AlternativeStrategyItem[];
}

export interface PredictionStepPoint {
  readonly offsetLabel: '30 sec' | '60 sec' | '90 sec' | '120 sec';
  readonly noActionRiskPct: number;
  readonly recommendedRiskPct: number;
  readonly alternativeRiskPct: number;
  readonly noActionNote: string;
  readonly recommendedNote: string;
}

export interface PredictionForecastOutput {
  readonly timeline: readonly PredictionStepPoint[];
  readonly missionOutcomeForecast: string;
}

export interface DecisionReviewItem {
  readonly id: string;
  readonly commandLabel: string;
  readonly team: string;
  readonly analysis:
    | 'Optimal Decision'
    | 'Acceptable Command'
    | 'Suboptimal Delay'
    | 'No Commander Response';
  readonly reason: string;
  readonly expectedResult: string;
  readonly scoreLabel: 'Excellent' | 'Good' | 'Delayed' | 'Missed';
}

export interface MissionIntelligenceGrid {
  readonly incidentSeverity: string;
  readonly missionProgressPct: number;
  readonly civilianStatus: string;
  readonly responderStatus: string;
  readonly buildingIntegrityPct: number;
  readonly systemHealth: string;
  readonly hazardSpread: string;
  readonly evacuationPct: number;
  readonly powerGrid: string;
  readonly waterSupply: string;
  readonly hvacStatus: string;
  readonly fireDoors: string;
  readonly sensorHealth: string;
  readonly communicationHealth: string;
}

export interface QnxAdvisorState {
  readonly currentSituation: string;
  readonly missionAssessment: string;
  readonly threatAnalysis: string;
  readonly predictedRisk: string;
  readonly buildingAnalysis: LiveBuildingAnalysis;
  readonly teamEvaluations: readonly TeamAdvisorEvaluation[];
  readonly alerts: readonly AdvisorAlertCard[];
  readonly recommendation: AdvisorRecommendationOutput;
  readonly predictions: PredictionForecastOutput;
  readonly missionIntelligence: MissionIntelligenceGrid;
  readonly radioSummary: readonly string[];
  readonly decisionReviews: readonly DecisionReviewItem[];
}
