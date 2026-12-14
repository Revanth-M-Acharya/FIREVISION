import type { ScenarioDefinition } from '../../../director/ScenarioCatalog';
import { computeDynamicBuildingFireState } from '../../../simulation/DynamicBuildingFireEngine';
import type { DigitalTwinSnapshot } from '../../../types/snapshot';
import type { EvaluatedDecisionState, FacilitySystemStates } from '../decisions/decisionTypes';
import type { TabletOperationsModel, TeamUnitId } from '../tabletTeamModels';
import type {
  AdvisorAlertCard,
  AdvisorRiskTier,
  LiveBuildingAnalysis,
  TeamAdvisorEvaluation
} from './advisorTypes';

const TEAM_ORDER: readonly TeamUnitId[] = [
  'ALPHA TEAM',
  'BRAVO TEAM',
  'CHARLIE TEAM',
  'HAZMAT TEAM',
  'EMS TEAM',
  'POLICE',
  'SECURITY'
];

export function evaluateBuildingAnalysis(
  snapshot: DigitalTwinSnapshot,
  scenario: ScenarioDefinition,
  chapterIndex: number,
  chapterProgress: number,
  facilitySystems: FacilitySystemStates
): LiveBuildingAnalysis {
  const tick = snapshot.tick;
  const buildingFire = computeDynamicBuildingFireState(snapshot);

  const fireGrowthKw = Math.round(
    snapshot.fires.reduce((sum, f) => sum + f.heatReleaseKw, 0) *
      (facilitySystems.sprinklersEnabled ? 0.8 : 1)
  );
  const avgSmoke =
    snapshot.smoke.reduce((acc, s) => acc + s.opacity, 0) / Math.max(1, snapshot.smoke.length);
  const smokeSpreadPct = Math.min(100, Math.round(avgSmoke * 100));
  const gasSpreadPpm = Math.round(snapshot.gasClouds.reduce((max, g) => Math.max(max, g.coPpm), 0));
  const floodProgressPct =
    scenario.id === 'flood' ? Math.min(100, Math.round((tick / 28) * 85)) : 0;

  const peakTempC = Math.round(
    snapshot.heatCells.reduce((max, c) => Math.max(max, c.temperatureC), 22)
  );
  const trappedCount = snapshot.occupants.filter((o) => o.trapped).length;
  const avgHazard =
    snapshot.building.zones.reduce((acc, z) => acc + z.hazardScore, 0) /
    Math.max(1, snapshot.building.zones.length);

  const victimRiskPct = Math.min(
    100,
    Math.round(avgHazard * 68 + trappedCount * 14 + (gasSpreadPpm > 120 ? 12 : 0))
  );
  const responderRiskPct = Math.min(
    100,
    Math.round(
      avgHazard * 55 + (peakTempC > 180 ? 18 : 0) + (buildingFire.visibilityM < 10 ? 14 : 0)
    )
  );
  const buildingDamagePct = Math.min(85, Math.round(avgHazard * 45 + (tick > 20 ? 8 : 2)));
  const structuralStabilityPct = Math.max(40, 100 - Math.round(buildingDamagePct * 0.45));
  const healthySensors = snapshot.sensors.filter((s) => s.health === 'Healthy').length;
  const criticalInfraHealthPct = Math.max(
    45,
    Math.round((healthySensors / Math.max(1, snapshot.sensors.length)) * 100 - avgHazard * 15)
  );
  const escapeRoutesTotal = snapshot.building.exits.length;
  const escapeRoutesClear = snapshot.building.exits.filter((e) => !e.blocked).length;

  const electricalRiskLevel: LiveBuildingAnalysis['electricalRiskLevel'] =
    facilitySystems.powerIsolated
      ? 'LOW'
      : scenario.id === 'electrical-fire' || scenario.id === 'flood' || peakTempC > 140
        ? 'HIGH'
        : tick >= 8
          ? 'MODERATE'
          : 'LOW';

  const airQualityLabel =
    gasSpreadPpm > 160 || smokeSpreadPct > 55
      ? `Critical (${gasSpreadPpm} ppm)`
      : gasSpreadPpm > 40 || smokeSpreadPct > 20
        ? `Degraded (${gasSpreadPpm} ppm)`
        : 'Nominal';

  const missionProgressPct = Math.round(
    ((chapterIndex + chapterProgress) / scenario.chapters.length) * 100
  );

  return {
    fireGrowthKw,
    smokeSpreadPct,
    gasSpreadPpm,
    floodProgressPct,
    temperatureC: peakTempC,
    visibilityM: buildingFire.visibilityM,
    airQualityLabel,
    victimRiskPct,
    responderRiskPct,
    buildingDamagePct,
    criticalInfraHealthPct,
    escapeRoutesClear,
    escapeRoutesTotal,
    electricalRiskLevel,
    structuralStabilityPct,
    missionProgressPct
  };
}

export function evaluateTeamsForAdvisor(
  operations: TabletOperationsModel,
  decisionState: EvaluatedDecisionState,
  snapshot: DigitalTwinSnapshot
): readonly TeamAdvisorEvaluation[] {
  const fireAnchor = snapshot.fires[0]?.position ?? { x: 24, y: 7, z: 22 };

  return TEAM_ORDER.map((team) => {
    const members = operations.responders.filter((r) => r.team === team);
    const avail = decisionState.teamAvailability[team];

    const avgHealth = Math.round(
      members.reduce((acc, m) => acc + m.healthPct, 0) / Math.max(1, members.length)
    );
    const avgScba = Math.round(
      members.reduce((acc, m) => acc + m.scbaAirPct, 0) / Math.max(1, members.length)
    );
    const avgHr = Math.round(
      members.reduce((acc, m) => acc + m.heartRateBpm, 0) / Math.max(1, members.length)
    );
    const fatiguePct = Math.min(95, Math.max(5, Math.round(((avgHr - 72) / 105) * 100)));

    const lead = members[0];
    const dist = lead ? Math.round(Math.hypot(lead.x - fireAnchor.x, lead.z - fireAnchor.z)) : 35;
    const travelTimeS = Math.max(4, Math.round(dist / 1.4));
    const idleTimeS = avail?.available ? Math.max(0, Math.round(snapshot.tick * 1.1)) : 0;
    const missionEfficiencyPct = Math.max(
      55,
      Math.round(avgHealth * 0.45 + avgScba * 0.4 + (avail?.available ? 15 : 8))
    );

    const riskLevel: AdvisorRiskTier =
      avgScba < 28 || avgHealth < 70 || fatiguePct > 80
        ? 'CRITICAL'
        : avgScba < 55 || fatiguePct > 55 || !avail?.available
          ? 'WARNING'
          : 'GOOD';

    return {
      team,
      healthPct: avgHealth,
      fatiguePct,
      scbaRemainingPct: avgScba,
      distanceM: dist,
      travelTimeS,
      currentTask: lead?.assignment ?? 'Staging Standby',
      idleTimeS,
      radioSignal: lead?.radioStatus ?? 'Clear',
      medicalCondition: avgHealth >= 90 ? 'Fit for Duty' : 'Elevated Strain',
      missionEfficiencyPct,
      available: avail?.available ?? true,
      riskLevel
    };
  });
}

export function buildAdvisorAlerts(
  analysis: LiveBuildingAnalysis,
  decisionState: EvaluatedDecisionState,
  scenario: ScenarioDefinition
): readonly AdvisorAlertCard[] {
  const alerts: AdvisorAlertCard[] = [];

  if (analysis.smokeSpreadPct > 45 || analysis.temperatureC > 150) {
    alerts.push({
      id: 'adv-crit-env',
      severity: 'CRITICAL',
      headline: 'Threshold Exceeded Inside Origin Compartment',
      detail: `Temperature ${analysis.temperatureC}°C, visibility ${analysis.visibilityM.toFixed(1)}m. Maintain breathing protection.`
    });
  }

  if (analysis.victimRiskPct >= 50) {
    alerts.push({
      id: 'adv-high-victim',
      severity: 'HIGH',
      headline: 'Occupant Survival Window Narrowing',
      detail: `Victim risk at ${analysis.victimRiskPct}%. Prioritize pressurized Stair-B extraction route.`
    });
  }

  if (decisionState.activeCheckpoint) {
    alerts.push({
      id: 'adv-warn-cp',
      severity: 'WARNING',
      headline: `Pending Tactical Checkpoint #${decisionState.activeCheckpoint.order}`,
      detail: `${decisionState.activeCheckpoint.qnxRecommendation.suggestedAction} (${decisionState.remainingWindowS}s window).`
    });
  }

  alerts.push({
    id: 'adv-mission-sync',
    severity: 'MISSION',
    headline: `${scenario.title} Assessment Synchronized`,
    detail: `Escape portals ${analysis.escapeRoutesClear}/${analysis.escapeRoutesTotal} clear; Structural stability ${analysis.structuralStabilityPct}%.`
  });

  alerts.push({
    id: 'adv-info-qnx',
    severity: 'INFO',
    headline: 'Deterministic QNX Advisory Active',
    detail: 'All team vectors evaluated continuously without overriding Commander authority.'
  });

  return alerts;
}
