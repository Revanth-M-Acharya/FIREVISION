import type { DigitalTwinSnapshot } from '../../../types/snapshot';
import type { QnxAdvisorState } from '../advisor/advisorTypes';
import type { FacilitySystemStates, IssuedCommandRecord } from '../decisions/decisionTypes';
import type { MissionStateSnapshot } from '../mission/missionTypes';
import type { TabletOperationsModel } from '../tabletTeamModels';

export interface MissionHealthMetrics {
  readonly lifeSafetyPct: number;
  readonly buildingSafetyPct: number;
  readonly hazardControlPct: number;
  readonly infrastructurePct: number;
  readonly communicationPct: number;
  readonly medicalPct: number;
  readonly containmentPct: number;
  readonly evacuationPct: number;
  readonly resourceAvailabilityPct: number;
  readonly overallMissionStabilityPct: number;
}

export function evaluateMissionHealth(
  snapshot: DigitalTwinSnapshot,
  advisorState: QnxAdvisorState,
  missionState: MissionStateSnapshot,
  operations: TabletOperationsModel,
  facilitySystems: FacilitySystemStates,
  issuedCommands: readonly IssuedCommandRecord[],
  expiredCheckpointsCount: number
): MissionHealthMetrics {
  const b = advisorState.buildingAnalysis;

  const warningPenalty =
    issuedCommands.filter((c) => c.status === 'Warning').length * 6 +
    expiredCheckpointsCount * 8 +
    missionState.activeFailureReasons.length * 9;

  const goodBonus = Math.min(
    18,
    issuedCommands.filter((c) => c.status !== 'Warning').length * 4 +
      (facilitySystems.powerIsolated ? 4 : 0) +
      (facilitySystems.fireDoorsSealed ? 4 : 0)
  );

  const clamp = (val: number) => Math.max(5, Math.min(100, Math.round(val)));

  const lifeSafetyPct = clamp(100 - b.victimRiskPct * 0.72 + goodBonus * 0.6 - warningPenalty);
  const buildingSafetyPct = clamp(
    b.structuralStabilityPct - missionState.activeFailureReasons.length * 5
  );
  const hazardControlPct = clamp(
    100 -
      (b.smokeSpreadPct * 0.55 + (b.gasSpreadPpm > 120 ? 18 : b.gasSpreadPpm * 0.1)) +
      goodBonus * 0.5 -
      warningPenalty * 0.7
  );
  const infrastructurePct = clamp(
    b.criticalInfraHealthPct + (facilitySystems.powerIsolated ? 5 : -3)
  );

  const clearRadio = operations.responders.filter(
    (r) => r.radioStatus !== 'Offline' && r.radioStatus !== 'Weak'
  ).length;
  const communicationPct = clamp((clearRadio / Math.max(1, operations.responders.length)) * 100);

  const trapped = snapshot.occupants.filter((o) => o.trapped).length;
  const emsReady = operations.responders.filter(
    (r) => r.team === 'EMS TEAM' && r.healthPct >= 85
  ).length;
  const medicalPct = clamp(92 - trapped * 8 + emsReady * 2 - warningPenalty * 0.4);

  const containmentPct = clamp(
    (facilitySystems.fireDoorsSealed ? 32 : 12) +
      (facilitySystems.dampersClosed ? 22 : 8) +
      (facilitySystems.hvacShutdown ? 18 : 6) +
      missionState.overallProgressPct * 0.32 -
      warningPenalty * 0.5
  );

  const totalOcc = snapshot.occupants.length;
  const safeOcc = snapshot.occupants.filter(
    (o) => o.bucket === 'AlreadySafe' || o.bucket === 'AlreadyRescued'
  ).length;
  const evacuationPct = clamp(totalOcc > 0 ? (safeOcc / totalOcc) * 100 : 100);

  const avgScba =
    operations.responders.reduce((s, r) => s + r.scbaAirPct, 0) /
    Math.max(1, operations.responders.length);
  const resourceAvailabilityPct = clamp(avgScba);

  const overallMissionStabilityPct = clamp(
    lifeSafetyPct * 0.2 +
      buildingSafetyPct * 0.12 +
      hazardControlPct * 0.16 +
      infrastructurePct * 0.1 +
      communicationPct * 0.08 +
      medicalPct * 0.1 +
      containmentPct * 0.12 +
      evacuationPct * 0.12
  );

  return {
    lifeSafetyPct,
    buildingSafetyPct,
    hazardControlPct,
    infrastructurePct,
    communicationPct,
    medicalPct,
    containmentPct,
    evacuationPct,
    resourceAvailabilityPct,
    overallMissionStabilityPct
  };
}
