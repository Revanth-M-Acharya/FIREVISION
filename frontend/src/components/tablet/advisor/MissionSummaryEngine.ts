import type { RadioTransmission } from '../../../director/radio/radioTypes';
import type { QnxOrchestrationState } from '../../../simulation/QnxOrchestrationEngine';
import type { DigitalTwinSnapshot } from '../../../types/snapshot';
import type { EvaluatedDecisionState, FacilitySystemStates } from '../decisions/decisionTypes';
import type { TabletEmergencyLevel, TabletMissionStatus } from '../tabletSyncSelectors';
import type { TabletOperationsModel } from '../tabletTeamModels';
import type { LiveBuildingAnalysis, MissionIntelligenceGrid } from './advisorTypes';

export interface MissionSummaryOutput {
  readonly missionIntelligence: MissionIntelligenceGrid;
  readonly radioSummary: readonly string[];
}

export function buildMissionSummary(
  analysis: LiveBuildingAnalysis,
  operations: TabletOperationsModel,
  facilitySystems: FacilitySystemStates,
  decisionState: EvaluatedDecisionState,
  qnx: QnxOrchestrationState,
  radioDelivered: readonly RadioTransmission[],
  snapshot: DigitalTwinSnapshot,
  missionStatus: TabletMissionStatus,
  emergencyLevel: TabletEmergencyLevel
): MissionSummaryOutput {
  const totalOcc = snapshot.occupants.length;
  const evacuatedOcc = snapshot.occupants.filter(
    (o) => o.bucket === 'AlreadySafe' || o.bucket === 'AlreadyRescued'
  ).length;
  const evacuationPct = totalOcc > 0 ? Math.round((evacuatedOcc / totalOcc) * 100) : 100;
  const trappedCount = snapshot.occupants.filter((o) => o.trapped).length;

  const activeTeamsCount = operations.telemetry.activeTeams;
  const healthySensors = snapshot.sensors.filter((s) => s.health === 'Healthy').length;
  const clearRadioCount = operations.responders.filter(
    (r) => r.radioStatus !== 'Offline' && r.radioStatus !== 'Weak'
  ).length;

  const missionIntelligence: MissionIntelligenceGrid = {
    incidentSeverity: `${emergencyLevel} (${missionStatus})`,
    missionProgressPct: analysis.missionProgressPct,
    civilianStatus:
      trappedCount > 0
        ? `${trappedCount} Trapped / ${evacuatedOcc} Evacuated`
        : `${evacuatedOcc}/${totalOcc} Evacuated`,
    responderStatus: `${activeTeamsCount} Active Units`,
    buildingIntegrityPct: analysis.structuralStabilityPct,
    systemHealth: qnx.missionState.determinismStatus,
    hazardSpread: `${analysis.smokeSpreadPct}% Smoke / ${analysis.gasSpreadPpm} ppm`,
    evacuationPct,
    powerGrid: facilitySystems.powerIsolated ? 'ISOLATED' : 'ENERGIZED',
    waterSupply: facilitySystems.sprinklersEnabled ? 'SUPPRESSION ACTIVE' : 'PRESSURIZED',
    hvacStatus: facilitySystems.hvacShutdown ? 'SHUTDOWN' : 'ISO-DAMPER AUTO',
    fireDoors: facilitySystems.fireDoorsSealed ? 'SEALED' : 'AUTO-LOCKREADY',
    sensorHealth: `${healthySensors}/${snapshot.sensors.length} NOMINAL`,
    communicationHealth: `${clearRadioCount}/${operations.responders.length} CLEAR`
  };

  const radioLines: string[] = [];
  const recentTx = [...radioDelivered].slice(-3).reverse();
  for (const tx of recentTx) {
    radioLines.push(`[${tx.channel}] ${tx.speaker}: ${tx.transcript}`);
  }
  if (decisionState.latestFeedback) {
    radioLines.push(`[ADVISOR] ${decisionState.latestFeedback}`);
  }
  if (radioLines.length === 0) {
    radioLines.push('Radio network standing by on tactical dispatch channels.');
  }

  return {
    missionIntelligence,
    radioSummary: radioLines
  };
}
