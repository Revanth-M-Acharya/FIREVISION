import type { FacilitySystemStates, IssuedCommandRecord } from '../decisions/decisionTypes';
import type { TabletOperationsModel } from '../tabletTeamModels';

export interface ResourceImpactMetrics {
  readonly scbaUsagePct: number;
  readonly medicalKitsUsed: number;
  readonly waterUsageL: number;
  readonly foamUsageL: number;
  readonly personnelAvailabilityPct: number;
  readonly responderFatiguePct: number;
  readonly missionCapacityPct: number;
}

export function evaluateResourceAnalysis(
  operations: TabletOperationsModel,
  facilitySystems: FacilitySystemStates,
  issuedCommands: readonly IssuedCommandRecord[],
  missionElapsedS: number
): ResourceImpactMetrics {
  const totalResp = Math.max(1, operations.responders.length);
  const avgScbaRemaining = operations.responders.reduce((s, r) => s + r.scbaAirPct, 0) / totalResp;
  const scbaUsagePct = Math.max(0, Math.min(100, Math.round(100 - avgScbaRemaining)));

  const emsCmds = issuedCommands.filter(
    (c) => c.team === 'EMS TEAM' || c.command === 'Request EMS' || c.command === 'Prioritize Rescue'
  ).length;
  const medicalKitsUsed = Math.min(24, emsCmds * 3 + Math.floor(missionElapsedS / 35));

  const sprinklerActiveBonus = facilitySystems.sprinklersEnabled ? 1400 : 0;
  const suppressionCmds = issuedCommands.filter(
    (c) => c.command === 'Enable Sprinklers' || c.command === 'Prioritize Containment'
  ).length;
  const waterUsageL = Math.round(
    missionElapsedS * 28 + sprinklerActiveBonus + suppressionCmds * 420
  );
  const foamUsageL = Math.round(
    (facilitySystems.sprinklersEnabled ? 180 : 40) + suppressionCmds * 95
  );

  const availableUnits = operations.responders.filter(
    (r) => r.status === 'READY' || r.status === 'STANDBY' || r.scbaAirPct > 45
  ).length;
  const personnelAvailabilityPct = Math.round((availableUnits / totalResp) * 100);

  const avgHeartRate = operations.responders.reduce((s, r) => s + r.heartRateBpm, 0) / totalResp;
  const responderFatiguePct = Math.max(
    4,
    Math.min(95, Math.round(((avgHeartRate - 70) / 85) * 65 + scbaUsagePct * 0.35))
  );

  const missionCapacityPct = Math.max(
    15,
    Math.min(100, Math.round(personnelAvailabilityPct * 0.55 + avgScbaRemaining * 0.45))
  );

  return {
    scbaUsagePct,
    medicalKitsUsed,
    waterUsageL,
    foamUsageL,
    personnelAvailabilityPct,
    responderFatiguePct,
    missionCapacityPct
  };
}
