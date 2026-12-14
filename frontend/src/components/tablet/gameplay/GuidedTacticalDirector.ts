import type { ScenarioChapter, ScenarioDefinition } from '../../../director/ScenarioCatalog';
import type { MissionRadioState } from '../../../director/radio/radioTypes';
import type { DigitalTwinSnapshot } from '../../../types/snapshot';
import { formatDurationSeconds } from '../../../utils/formatters';
import type { QnxAdvisorState } from '../advisor/advisorTypes';
import type { DecisionCheckpoint, EvaluatedDecisionState } from '../decisions/decisionTypes';
import type { MissionStateSnapshot } from '../mission/missionTypes';
import type { TabletOperationsModel } from '../tabletTeamModels';
import type {
  EvidenceRevealItem,
  GuidedCheckpointPackage,
  MissionBriefingModel,
  TacticalChoiceCardModel
} from './guidedGameplayTypes';

const CHOICE_LETTERS: readonly TacticalChoiceCardModel['letter'][] = ['A', 'B', 'C', 'D', 'E'];

export function buildMissionBriefingModel(
  scenario: ScenarioDefinition,
  commanderName: string,
  operations: TabletOperationsModel,
  missionState: MissionStateSnapshot
): MissionBriefingModel {
  return {
    missionName: scenario.title,
    commanderName,
    buildingName: 'ASTRAFORGE AMC-01',
    weatherLabel: '18°C • Clear • Wind 8 km/h NW',
    objectivesPreview: missionState.objectives.slice(0, 4).map((o) => o.title),
    knownHazards: [scenario.category, `Primary Risk Zone: ${scenario.originZone}`],
    initialDeployment: [
      { team: 'ALPHA TEAM', role: 'Primary Interior Entry', sector: 'South Staging' },
      { team: 'BRAVO TEAM', role: 'Search & Rescue', sector: 'Stairwell B' },
      { team: 'CHARLIE TEAM', role: 'Suppression & Ventilation', sector: 'Hydrant Apron' },
      { team: 'HAZMAT TEAM', role: 'Atmospheric & Chemical Control', sector: 'Perimeter East' },
      { team: 'EMS TEAM', role: 'ALS Medical Triage', sector: 'Triage Bay 1' },
      { team: 'POLICE', role: 'Traffic & Access Perimeter', sector: 'Gate A' },
      { team: 'SECURITY', role: 'Building Systems & Doors', sector: 'Command Post' }
    ],
    availableResources: [
      `Active Responders: ${operations.responders.length}`,
      ...operations.resources
        .slice(0, 3)
        .map((r) => `${r.name}: ${r.available}/${r.total} ${r.unit}`)
    ],
    scenario
  };
}

export function buildGuidedCheckpointPackage(
  checkpoint: DecisionCheckpoint,
  scenario: ScenarioDefinition,
  chapter: ScenarioChapter,
  missionElapsedS: number,
  snapshot: DigitalTwinSnapshot,
  advisorState: QnxAdvisorState,
  radioState: MissionRadioState,
  decisionState: EvaluatedDecisionState,
  missionState: MissionStateSnapshot
): GuidedCheckpointPackage {
  const b = advisorState.buildingAnalysis;
  const floorId = checkpoint.affectedFloors[0] ?? 2;
  const floorLabel =
    snapshot.building.floors.find((f) => f.id === floorId)?.label ?? `Floor ${floorId}`;

  const evidenceChain: EvidenceRevealItem[] = [
    {
      id: 'ev-thermal',
      sensorType: 'THERMAL SENSOR',
      label: 'Peak Compartment Temp',
      value: `${b.temperatureC}°C`,
      status: b.temperatureC > 180 ? 'CRITICAL' : b.temperatureC > 90 ? 'HIGH' : 'WARNING'
    },
    {
      id: 'ev-smoke',
      sensorType: 'SMOKE SENSOR',
      label: 'Optical Opacity',
      value: `${b.smokeSpreadPct}%`,
      status: b.smokeSpreadPct > 60 ? 'CRITICAL' : b.smokeSpreadPct > 30 ? 'HIGH' : 'INFO'
    },
    {
      id: 'ev-gas',
      sensorType: 'GAS SENSOR',
      label: 'Toxic CO / VOC Level',
      value: `${b.gasSpreadPpm} ppm`,
      status: b.gasSpreadPpm > 200 ? 'CRITICAL' : b.gasSpreadPpm > 80 ? 'HIGH' : 'WARNING'
    },
    {
      id: 'ev-pressure',
      sensorType: 'PRESSURE SENSOR',
      label: 'Differential Trend',
      value: b.fireGrowthKw > 250 ? 'Rapid Positive Spike' : 'Elevated Gradient',
      status: b.fireGrowthKw > 250 ? 'HIGH' : 'INFO'
    },
    {
      id: 'ev-power',
      sensorType: 'POWER SENSOR',
      label: 'Electrical Bus Status',
      value: b.electricalRiskLevel === 'HIGH' ? 'Electrical Fault Risk' : b.electricalRiskLevel,
      status: b.electricalRiskLevel === 'HIGH' ? 'CRITICAL' : 'INFO'
    },
    {
      id: 'ev-camera',
      sensorType: 'CAMERA AI',
      label: 'Visual Assessment',
      value: `Visibility ${b.visibilityM.toFixed(1)}m • ${snapshot.occupants.filter((o) => o.trapped).length} Trapped`,
      status: b.visibilityM < 8 ? 'CRITICAL' : 'WARNING'
    }
  ];

  // Scenario-specific radio report (prefer delivered transmission matching active chapter/team)
  const latestRadio = radioState.activeTransmission;
  const radioTranscript =
    latestRadio?.transcript ??
    `Command, ${checkpoint.qnxRecommendation.recommendedTeam} reporting from ${scenario.originZone}. ${checkpoint.situationSummary} Awaiting orders.`;

  const affectedObjTitles =
    missionState.currentObjectives
      .slice(0, 2)
      .map((o) => o.title)
      .join(', ') || 'Primary Incident Containment';

  const choices: TacticalChoiceCardModel[] = checkpoint.options.slice(0, 4).map((opt, idx) => ({
    option: opt,
    letter: CHOICE_LETTERS[idx] ?? 'D',
    stars: opt.followsQnx ? 5 : idx === 1 ? 4 : idx === 2 ? 3 : 2,
    isRecommended: opt.followsQnx,
    advantages: opt.followsQnx
      ? 'Optimal QNX safety path; minimizes exposure and arrival time.'
      : 'Preserves primary reserve units while staging perimeter.',
    risks: opt.followsQnx
      ? 'Commits assigned unit immediately to active sector.'
      : 'Allows hazard pressure inside origin room to rise further.',
    expectedOutcome: opt.resultText,
    resourceUsage: `${opt.team} • ${opt.requiredResource}`,
    estimatedTimeS: opt.followsQnx ? 16 : 24 + idx * 4,
    affectedObjectives: affectedObjTitles
  }));

  return {
    checkpoint,
    headline: `${scenario.originZone.toUpperCase()} — ${checkpoint.title.toUpperCase()}`,
    incidentType: scenario.category,
    severityLabel: checkpoint.priority,
    timeLabel: formatDurationSeconds(missionElapsedS),
    floorId,
    floorLabel,
    affectedZone: scenario.originZone,
    missionPhaseLabel: `Phase ${String(chapter.index).padStart(2, '0')} • ${chapter.title}`,
    escalationEtaS: Math.max(15, decisionState.remainingWindowS),
    evidenceChain,
    radioSpeaker: latestRadio?.speaker ?? checkpoint.qnxRecommendation.recommendedTeam,
    radioChannel: latestRadio?.channel ?? 'COMMAND',
    radioTranscript,
    qnxAssessment: {
      situation: checkpoint.situationSummary,
      evidenceSummary: [
        `Temperature ${b.temperatureC}°C | Smoke ${b.smokeSpreadPct}% | Gas ${b.gasSpreadPpm} ppm`,
        `Escape Portals: ${b.escapeRoutesClear}/${b.escapeRoutesTotal} Clear | Visibility ${b.visibilityM.toFixed(1)}m`
      ],
      prediction: advisorState.predictions.missionOutcomeForecast,
      confidencePct: checkpoint.qnxRecommendation.confidencePct,
      reasoning: advisorState.recommendation.reasoningPoints,
      ifIgnored: advisorState.recommendation.potentialConsequences
    },
    choices
  };
}
