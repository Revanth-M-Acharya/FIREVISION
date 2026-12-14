import {
  getScenarioById,
  SCENARIO_CATALOG,
  type ScenarioDefinition
} from '../../../director/ScenarioCatalog';
import type { RadioTransmission } from '../../../director/radio/radioTypes';
import type { DigitalTwinSnapshot } from '../../../types/snapshot';
import { formatDurationSeconds } from '../../../utils/formatters';
import type { QnxAdvisorState } from '../advisor/advisorTypes';
import type { CommanderAnalyticsSnapshot } from '../analytics/ConsequenceEngine';
import type {
  EvaluatedDecisionState,
  FacilitySystemStates,
  IssuedCommandRecord
} from '../decisions/decisionTypes';
import type { MissionStateSnapshot } from '../mission/missionTypes';
import type { TabletOperationsModel } from '../tabletTeamModels';
import { evaluateMissionAwards, type MissionBadgeItem } from './AwardEngine';
import {
  evaluateCommanderCertification,
  type CommanderCertificationStatus
} from './CertificationEngine';
import {
  buildCommandReplayAndHeatmap,
  type CommandReplayStep,
  type DecisionAuditRow,
  type MissionZoneHeatmapMetric
} from './CommandReplayEngine';
import { evaluateLearningInsights, type LearningInsightsOutput } from './LearningInsightsEngine';
import { evaluateMissionScoring, type MissionScoreBreakdown } from './MissionScoringEngine';
import { evaluateCommanderGrade, type PerformanceGradeResult } from './PerformanceGradeEngine';

export interface PrintableMissionReport {
  readonly reportId: string;
  readonly scenarioTitle: string;
  readonly originZone: string;
  readonly durationLabel: string;
  readonly commanderName: string;
  readonly missionGrade: PerformanceGradeResult;
  readonly missionScore: number;
  readonly objectivesSummary: readonly { title: string; status: string; progressPct: number }[];
  readonly timelineSummary: readonly string[];
  readonly decisionsSummary: readonly string[];
  readonly lessonsLearned: readonly string[];
  readonly recommendations: readonly string[];
  readonly exportPlainText: string;
}

export interface AfterActionReviewSnapshot {
  readonly scoring: MissionScoreBreakdown;
  readonly grade: PerformanceGradeResult;
  readonly replayTimeline: readonly CommandReplayStep[];
  readonly decisionAudit: readonly DecisionAuditRow[];
  readonly zoneHeatmap: readonly MissionZoneHeatmapMetric[];
  readonly insights: LearningInsightsOutput;
  readonly badges: readonly MissionBadgeItem[];
  readonly certification: CommanderCertificationStatus;
  readonly report: PrintableMissionReport;
}

export interface EvaluateAfterActionInput {
  readonly scenario: ScenarioDefinition;
  readonly commanderName: string;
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
  readonly analytics: CommanderAnalyticsSnapshot;
}

export function evaluateAfterActionReview(
  input: EvaluateAfterActionInput
): AfterActionReviewSnapshot {
  const {
    scenario,
    commanderName,
    missionElapsedS,
    snapshot,
    operations,
    decisionState,
    issuedCommands,
    loggedExpiredCheckpoints,
    facilitySystems,
    radioDelivered,
    advisorState,
    missionState,
    analytics
  } = input;

  const scoring = evaluateMissionScoring(
    analytics,
    missionState,
    advisorState,
    facilitySystems,
    issuedCommands,
    missionElapsedS
  );

  const grade = evaluateCommanderGrade(scoring, analytics.outcome.failureCount);

  const { replayTimeline, decisionAudit, zoneHeatmap } = buildCommandReplayAndHeatmap(
    scenario,
    missionElapsedS,
    snapshot,
    issuedCommands,
    decisionState.checkpoints,
    loggedExpiredCheckpoints,
    analytics.impacts,
    radioDelivered,
    operations
  );

  const insights = evaluateLearningInsights(scoring, analytics);
  const badges = evaluateMissionAwards(scoring, grade, analytics, issuedCommands);

  const scenarioIdx = Math.max(
    0,
    SCENARIO_CATALOG.findIndex((s) => s.id === getScenarioById(scenario.id).id)
  );
  const certification = evaluateCommanderCertification(scoring, missionState, scenarioIdx);

  const durationLabel = formatDurationSeconds(missionElapsedS);
  const objectivesSummary = missionState.objectives.slice(0, 10).map((o) => ({
    title: o.title,
    status: o.status,
    progressPct: o.progressPct
  }));
  const timelineSummary = replayTimeline.map((s) => `[${s.timestampLabel}] ${s.label}`);
  const decisionsSummary = decisionAudit.map(
    (d) =>
      `${d.timeLabel} | ${d.decision} | Chosen: ${d.chosenOption} | QNX: ${d.recommendedOption} | ${d.result} (${d.scoreDelta >= 0 ? `+${d.scoreDelta}` : d.scoreDelta})`
  );

  const exportLines = [
    `ICS AFTER ACTION REPORT — PROJECT FIREVISION`,
    `Scenario: ${scenario.title} (${scenario.originZone})`,
    `Commander: ${commanderName} | Certification: ${certification.currentLevel}`,
    `Duration: ${durationLabel} | Score: ${scoring.missionScore}/1000 | Grade: ${grade.grade}`,
    ``,
    `STRENGTHS:`,
    ...insights.strengths.map((s) => `  + ${s}`),
    `RECOMMENDED IMPROVEMENTS:`,
    ...insights.improvements.map((i) => `  - ${i}`),
    ``,
    `OBJECTIVES (${missionState.completedObjectives.length}/${missionState.objectives.length} Done):`,
    ...objectivesSummary.map((o) => `  * ${o.title} [${o.status} - ${o.progressPct}%]`),
    ``,
    `COMMANDER DECISIONS:`,
    ...(decisionsSummary.length > 0
      ? decisionsSummary.map((d) => `  > ${d}`)
      : ['  > No manual interventions recorded.'])
  ];

  const report: PrintableMissionReport = {
    reportId: `ICS-${scenario.id.toUpperCase()}-T${snapshot.tick}`,
    scenarioTitle: scenario.title,
    originZone: scenario.originZone,
    durationLabel,
    commanderName,
    missionGrade: grade,
    missionScore: scoring.missionScore,
    objectivesSummary,
    timelineSummary,
    decisionsSummary,
    lessonsLearned: insights.strengths,
    recommendations: insights.improvements,
    exportPlainText: exportLines.join('\n')
  };

  return {
    scoring,
    grade,
    replayTimeline,
    decisionAudit,
    zoneHeatmap,
    insights,
    badges,
    certification,
    report
  };
}
