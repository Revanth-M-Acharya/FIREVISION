import type { ScenarioDefinition } from '../../../director/ScenarioCatalog';
import type { EvaluatedDecisionState } from '../decisions/decisionTypes';
import type {
  AdvisorRecommendationOutput,
  AlternativeStrategyItem,
  LiveBuildingAnalysis,
  TeamAdvisorEvaluation
} from './advisorTypes';

export function buildAdvisorRecommendation(
  scenario: ScenarioDefinition,
  analysis: LiveBuildingAnalysis,
  teamEvals: readonly TeamAdvisorEvaluation[],
  decisionState: EvaluatedDecisionState
): AdvisorRecommendationOutput {
  const cp = decisionState.activeCheckpoint;
  if (cp) {
    const sortedAvail = [...teamEvals]
      .filter((t) => t.available)
      .sort((a, b) => a.travelTimeS - b.travelTimeS);
    const fastestTeam = sortedAvail[0]?.team ?? cp.qnxRecommendation.recommendedTeam;

    const alternatives: AlternativeStrategyItem[] = cp.options.slice(0, 3).map((opt, idx) => {
      const label: AlternativeStrategyItem['optionLabel'] =
        idx === 0 ? 'Option A' : idx === 1 ? 'Option B' : 'Option C';
      const evalInfo = teamEvals.find((t) => t.team === opt.team);
      return {
        optionLabel: label,
        title: `${opt.label} (${opt.team})`,
        advantages: opt.followsQnx
          ? 'Optimal route alignment; minimal exposure delay.'
          : 'Preserves primary attack teams while staging perimeter.',
        disadvantages: opt.followsQnx
          ? 'Commits assigned unit immediately to active zone.'
          : 'Extends peak hazard window inside origin room by 25–35s.',
        etaLabel: `00:${String(evalInfo?.travelTimeS ?? 22).padStart(2, '0')}`,
        risk: opt.followsQnx ? 'LOW' : idx === 1 ? 'MEDIUM' : 'HIGH',
        affectedTeams: [opt.team]
      };
    });

    return {
      primaryAction: cp.qnxRecommendation.suggestedAction,
      primaryTeam: cp.qnxRecommendation.recommendedTeam,
      reasonSummary: cp.qnxRecommendation.reason,
      confidencePct: cp.qnxRecommendation.confidencePct,
      expectedCompletionLabel: '2m 10s',
      riskLevel:
        analysis.victimRiskPct > 65 ? 'HIGH' : analysis.smokeSpreadPct > 35 ? 'MEDIUM' : 'LOW',
      reasoningPoints: [
        `Current smoke density at ${analysis.smokeSpreadPct}% restricts northern corridor access.`,
        `${fastestTeam} offers shortest transit time (${sortedAvail[0]?.travelTimeS ?? 18}s).`,
        `Average SCBA air reserve among active responders is sufficient (${sortedAvail[0]?.scbaRemainingPct ?? 88}%).`,
        `Temperature at ${analysis.temperatureC}°C inside ${scenario.originZone}; immediate isolation limits flashover risk.`,
        `South Stair-B remains pressurized and unobstructed (${analysis.escapeRoutesClear}/${analysis.escapeRoutesTotal} exits clear).`
      ],
      expectedOutcome: `Containment of ${scenario.originZone} before cross-corridor migration; survivor probability maintained above 90%.`,
      potentialConsequences: `Delaying command risks temperature surge past ${analysis.temperatureC + 65}°C and reduced corridor visibility.`,
      alternatives
    };
  }

  // General continuous recommendation when between decision checkpoints
  const bestAvailable = [...teamEvals]
    .filter((t) => t.available)
    .sort((a, b) => b.missionEfficiencyPct - a.missionEfficiencyPct)[0];
  const team = bestAvailable?.team ?? 'BRAVO TEAM';

  return {
    primaryAction:
      analysis.missionProgressPct >= 85
        ? `Complete post-incident inspection sweep across ${scenario.originZone}`
        : `Maintain containment line with ${team} and verify corridor tenability`,
    primaryTeam: team,
    reasonSummary: 'Optimal unit readiness, sufficient SCBA margin, and shortest egress path.',
    confidencePct: 95,
    expectedCompletionLabel: '1m 45s',
    riskLevel: analysis.smokeSpreadPct > 55 ? 'MEDIUM' : 'LOW',
    reasoningPoints: [
      `Building structural stability holding at ${analysis.structuralStabilityPct}%.`,
      `${team} available with ${bestAvailable?.scbaRemainingPct ?? 90}% SCBA reserve and fit health (${bestAvailable?.healthPct ?? 98}%).`,
      `Electrical risk tier assessed as ${analysis.electricalRiskLevel}.`,
      `Emergency escape portals open: ${analysis.escapeRoutesClear} of ${analysis.escapeRoutesTotal}.`
    ],
    expectedOutcome: `Steady thermal dissipation and uninterrupted rescue coordination across ${scenario.originZone}.`,
    potentialConsequences:
      'Premature power or ventilation restoration could destabilize containment.',
    alternatives: [
      {
        optionLabel: 'Option A',
        title: `Maintain ${team} Forward Containment`,
        advantages: 'Stabilizes perimeter without exhausting additional SCBA reserves.',
        disadvantages: 'Slows deep room overhaul rate.',
        etaLabel: '00:20',
        risk: 'LOW',
        affectedTeams: [team]
      },
      {
        optionLabel: 'Option B',
        title: 'Commit CHARLIE TEAM Relief Crew',
        advantages: 'Doubles manpower in Floor 2 airlock.',
        disadvantages: 'Reduces RIT immediate reserve staffing.',
        etaLabel: '00:34',
        risk: 'MEDIUM',
        affectedTeams: ['CHARLIE TEAM']
      },
      {
        optionLabel: 'Option C',
        title: 'Prioritize Rooftop Exhaust Purge Only',
        advantages: 'Improves corridor visibility rapidly.',
        disadvantages: 'Requires verified containment before increasing airflow.',
        etaLabel: '00:48',
        risk: 'HIGH',
        affectedTeams: ['SECURITY']
      }
    ]
  };
}
