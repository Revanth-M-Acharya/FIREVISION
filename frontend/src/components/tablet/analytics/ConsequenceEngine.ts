import type { ScenarioDefinition } from '../../../director/ScenarioCatalog';
import type { RadioTransmission } from '../../../director/radio/radioTypes';
import type { DigitalTwinSnapshot } from '../../../types/snapshot';
import type { QnxAdvisorState } from '../advisor/advisorTypes';
import type {
  EvaluatedDecisionState,
  FacilitySystemStates,
  IssuedCommandRecord
} from '../decisions/decisionTypes';
import type { MissionStateSnapshot } from '../mission/missionTypes';
import type { TabletOperationsModel } from '../tabletTeamModels';
import { type CommandQualityMetrics, evaluateCommandQuality } from './CommandQualityEngine';
import {
  buildPostObjectiveReviews,
  type DecisionImpactRecord,
  evaluateDecisionImpacts,
  type PostObjectiveReviewRecord
} from './DecisionImpactEngine';
import { evaluateMissionHealth, type MissionHealthMetrics } from './MissionHealthEngine';
import { evaluateMissionOutcome, type MissionOutcomeEvaluation } from './OutcomeEngine';
import { evaluateResourceAnalysis, type ResourceImpactMetrics } from './ResourceAnalysisEngine';

export interface ConsequenceChainNode {
  readonly id: string;
  readonly timestampLabel: string;
  readonly decision: string;
  readonly consequence: string;
  readonly outcome: string;
  readonly missionEffect: string;
  readonly scoreDelta: number;
  readonly positive: boolean;
}

export interface CommanderAnalyticsSnapshot {
  readonly scenarioTitle: string;
  readonly health: MissionHealthMetrics;
  readonly commandQuality: CommandQualityMetrics;
  readonly resources: ResourceImpactMetrics;
  readonly impacts: readonly DecisionImpactRecord[];
  readonly postObjectiveReviews: readonly PostObjectiveReviewRecord[];
  readonly outcome: MissionOutcomeEvaluation;
  readonly commandTimeline: readonly ConsequenceChainNode[];
}

export interface EvaluateConsequencesInput {
  readonly scenario: ScenarioDefinition;
  readonly missionElapsedS: number;
  readonly snapshot: DigitalTwinSnapshot;
  readonly operations: TabletOperationsModel;
  readonly decisionState: EvaluatedDecisionState;
  readonly issuedCommands: readonly IssuedCommandRecord[];
  readonly loggedExpiredCheckpoints: readonly string[];
  readonly facilitySystems: FacilitySystemStates;
  readonly radioDelivered: readonly RadioTransmission[];
  readonly advisorState: QnxAdvisorState;
  readonly missionState: MissionStateSnapshot;
}

export function evaluateCommanderConsequences(
  input: EvaluateConsequencesInput
): CommanderAnalyticsSnapshot {
  const {
    scenario,
    missionElapsedS,
    snapshot,
    operations,
    decisionState,
    issuedCommands,
    loggedExpiredCheckpoints,
    facilitySystems,
    radioDelivered,
    advisorState,
    missionState
  } = input;

  const health = evaluateMissionHealth(
    snapshot,
    advisorState,
    missionState,
    operations,
    facilitySystems,
    issuedCommands,
    loggedExpiredCheckpoints.length
  );

  const commandQuality = evaluateCommandQuality(
    issuedCommands,
    decisionState.checkpoints,
    loggedExpiredCheckpoints,
    advisorState
  );

  const resources = evaluateResourceAnalysis(
    operations,
    facilitySystems,
    issuedCommands,
    missionElapsedS
  );

  const impacts = evaluateDecisionImpacts(
    issuedCommands,
    decisionState.checkpoints,
    loggedExpiredCheckpoints,
    missionElapsedS
  );

  const postObjectiveReviews = buildPostObjectiveReviews(missionState.objectives);

  // Also factor radio priority alerts gently into outcome awareness
  const outcome = evaluateMissionOutcome(
    health,
    commandQuality,
    resources,
    impacts,
    missionState,
    advisorState
  );

  const commandTimeline: ConsequenceChainNode[] = impacts.map((imp) => ({
    id: `chain-${imp.id}`,
    timestampLabel: imp.timestampLabel,
    decision: imp.decisionTitle,
    consequence: imp.immediateConsequence,
    outcome: `${imp.resultLabel} (${imp.scoreDelta >= 0 ? `+${imp.scoreDelta}` : imp.scoreDelta} pts)`,
    missionEffect: imp.strategicConsequence,
    scoreDelta: imp.scoreDelta,
    positive: imp.positive
  }));

  if (commandTimeline.length === 0 && radioDelivered.length > 0) {
    const firstTx = radioDelivered[radioDelivered.length - 1]!;
    commandTimeline.push({
      id: 'chain-radio-baseline',
      timestampLabel: firstTx.missionTimeLabel,
      decision: 'Initial Telemetry & Radio Synchronization',
      consequence: `${firstTx.channel}: ${firstTx.transcript}`,
      outcome: 'Baseline Monitoring Active',
      missionEffect: 'Awaiting Commander tactical checkpoint choices.',
      scoreDelta: 0,
      positive: true
    });
  }

  return {
    scenarioTitle: scenario.title,
    health,
    commandQuality,
    resources,
    impacts,
    postObjectiveReviews,
    outcome,
    commandTimeline
  };
}
