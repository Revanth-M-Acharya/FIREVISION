import type { ScenarioDefinition } from '../../../director/ScenarioCatalog';
import type { RadioTransmission } from '../../../director/radio/radioTypes';
import type { DigitalTwinSnapshot } from '../../../types/snapshot';
import { formatDurationSeconds } from '../../../utils/formatters';
import type { DecisionImpactRecord } from '../analytics/DecisionImpactEngine';
import type { DecisionCheckpoint, IssuedCommandRecord } from '../decisions/decisionTypes';
import type { TabletOperationsModel } from '../tabletTeamModels';

export interface CommandReplayStep {
  readonly id: string;
  readonly timestampLabel: string;
  readonly elapsedS: number;
  readonly label: string;
  readonly actor: string;
  readonly kind: 'SYSTEM' | 'COMMANDER' | 'TEAM' | 'HAZARD' | 'MILESTONE';
}

export interface DecisionAuditRow {
  readonly id: string;
  readonly decision: string;
  readonly timeLabel: string;
  readonly chosenOption: string;
  readonly recommendedOption: string;
  readonly difference: string;
  readonly result: string;
  readonly scoreDelta: number;
}

export interface MissionZoneHeatmapMetric {
  readonly id: string;
  readonly category: string;
  readonly zoneName: string;
  readonly floorLabel: string;
  readonly metricLabel: string;
  readonly severity: 'CRITICAL' | 'HIGH' | 'MEDIUM' | 'INFO';
}

export function buildCommandReplayAndHeatmap(
  scenario: ScenarioDefinition,
  missionElapsedS: number,
  snapshot: DigitalTwinSnapshot,
  issuedCommands: readonly IssuedCommandRecord[],
  checkpoints: readonly DecisionCheckpoint[],
  expiredCheckpointIds: readonly string[],
  impacts: readonly DecisionImpactRecord[],
  radioDelivered: readonly RadioTransmission[],
  operations: TabletOperationsModel
): {
  readonly replayTimeline: readonly CommandReplayStep[];
  readonly decisionAudit: readonly DecisionAuditRow[];
  readonly zoneHeatmap: readonly MissionZoneHeatmapMetric[];
} {
  const steps: CommandReplayStep[] = [
    {
      id: 'rep-start',
      timestampLabel: '00:00',
      elapsedS: 0,
      label: `Mission Started — ${scenario.title}`,
      actor: 'ICS COMMAND',
      kind: 'MILESTONE'
    }
  ];

  for (const tx of radioDelivered) {
    steps.push({
      id: `rep-tx-${tx.id}`,
      timestampLabel: tx.missionTimeLabel,
      elapsedS: tx.missionTimeS,
      label: `${tx.speaker}: ${tx.transcript}`,
      actor: tx.channel,
      kind: tx.channel === 'QNX SYSTEM' ? 'SYSTEM' : 'TEAM'
    });
  }

  for (const cmd of issuedCommands) {
    steps.push({
      id: `rep-cmd-${cmd.id}`,
      timestampLabel: cmd.issuedTimeLabel,
      elapsedS: cmd.issuedAtS,
      label: `Commander issued [${cmd.command}] -> ${cmd.team} (${cmd.targetLabel})`,
      actor: 'COMMANDER',
      kind: 'COMMANDER'
    });
  }

  for (const expId of expiredCheckpointIds) {
    const cp = checkpoints.find((c) => c.id === expId);
    const tS = cp ? cp.triggerElapsedS + cp.windowDurationS : missionElapsedS;
    steps.push({
      id: `rep-exp-${expId}`,
      timestampLabel: formatDurationSeconds(tS),
      elapsedS: tS,
      label: `Decision window expired (${cp?.title ?? expId})`,
      actor: 'QNX AUDIT',
      kind: 'HAZARD'
    });
  }

  if (missionElapsedS >= 100) {
    steps.push({
      id: 'rep-end',
      timestampLabel: formatDurationSeconds(missionElapsedS),
      elapsedS: missionElapsedS,
      label: 'All-Clear Transition Initiated',
      actor: 'ICS COMMAND',
      kind: 'MILESTONE'
    });
  }

  const replayTimeline = steps.sort((a, b) => a.elapsedS - b.elapsedS);

  // Build Decision Audit table
  const decisionAudit: DecisionAuditRow[] = [];
  for (const imp of impacts) {
    const cmd = issuedCommands.find((c) => `imp-${c.id}` === imp.id);
    const cp = cmd?.checkpointId ? checkpoints.find((c) => c.id === cmd.checkpointId) : undefined;
    const rec = cp?.qnxRecommendation.suggestedAction ?? 'QNX Optimal Protocol';
    decisionAudit.push({
      id: `aud-${imp.id}`,
      decision: imp.decisionTitle,
      timeLabel: imp.timestampLabel,
      chosenOption: cmd ? `${cmd.command} (${cmd.team})` : 'No Selection (Delayed)',
      recommendedOption: rec,
      difference:
        imp.resultLabel === 'Optimal'
          ? 'Exact Match'
          : imp.resultLabel === 'Acceptable'
            ? 'Alternate Team/Order'
            : 'Timing / Priority Deviation',
      result: imp.resultLabel,
      scoreDelta: imp.scoreDelta
    });
  }

  // Derive deterministic Floor Zone Heatmap Metrics from Snapshot (no new simulation)
  const zonesSorted = [...snapshot.building.zones].sort((a, b) => b.hazardScore - a.hazardScore);
  const peakZone = zonesSorted[0];
  const peakFloor = snapshot.building.floors.find((f) => f.id === peakZone?.floorId);

  const heatMaxCell = [...snapshot.heatCells].sort((a, b) => b.temperatureC - a.temperatureC)[0];
  const heatRoom = snapshot.building.rooms.find((r) => r.id === heatMaxCell?.roomId);
  const heatFloor = snapshot.building.floors.find((f) => f.id === heatMaxCell?.floorId);

  // Count responder visits per room
  const roomVisitMap: Record<number, number> = {};
  for (const resp of operations.responders) {
    roomVisitMap[resp.roomId] = (roomVisitMap[resp.roomId] ?? 0) + 1;
  }
  const topVisitedEntry = Object.entries(roomVisitMap).sort((a, b) => b[1] - a[1])[0];
  const topVisitedRoom = snapshot.building.rooms.find(
    (r) => r.id === Number(topVisitedEntry?.[0] ?? 0)
  );

  // Highest casualties/trapped occupants room
  const casualtyMap: Record<number, number> = {};
  for (const occ of snapshot.occupants) {
    if (occ.trapped || occ.bucket === 'Critical' || occ.bucket === 'Trapped') {
      casualtyMap[occ.roomId] = (casualtyMap[occ.roomId] ?? 0) + 1;
    }
  }
  const peakCasualtyEntry = Object.entries(casualtyMap).sort((a, b) => b[1] - a[1])[0];
  const peakCasualtyRoom = snapshot.building.rooms.find(
    (r) => r.id === Number(peakCasualtyEntry?.[0] ?? 0)
  );

  const longestEtaResp = [...operations.responders].sort((a, b) => b.etaS - a.etaS)[0];

  const zoneHeatmap: MissionZoneHeatmapMetric[] = [
    {
      id: 'hm-danger',
      category: 'Most Dangerous Zone',
      zoneName: peakZone?.name ?? scenario.originZone,
      floorLabel: peakFloor?.label ?? 'Floor 2',
      metricLabel: `Hazard Index ${Math.round((peakZone?.hazardScore ?? 0.5) * 100)}%`,
      severity: 'CRITICAL'
    },
    {
      id: 'hm-heat',
      category: 'Largest Thermal Hazard',
      zoneName: heatRoom?.label ?? scenario.originZone,
      floorLabel: heatFloor?.label ?? 'Floor 2',
      metricLabel: `Peak ${Math.round(heatMaxCell?.temperatureC ?? 140)}°C`,
      severity: 'HIGH'
    },
    {
      id: 'hm-visited',
      category: 'Most Visited Responder Zone',
      zoneName: topVisitedRoom?.label ?? 'Stair-B Staging',
      floorLabel: peakFloor?.label ?? 'Floor 2',
      metricLabel: `${topVisitedEntry?.[1] ?? 1} active units assigned`,
      severity: 'INFO'
    },
    {
      id: 'hm-casualty',
      category: 'Highest Occupant Exposure',
      zoneName: peakCasualtyRoom?.label ?? 'East Wing Corridor',
      floorLabel: peakFloor?.label ?? 'Floor 2',
      metricLabel: `${peakCasualtyEntry?.[1] ?? 0} high-priority occupants`,
      severity: (peakCasualtyEntry?.[1] ?? 0) > 0 ? 'CRITICAL' : 'INFO'
    },
    {
      id: 'hm-response',
      category: 'Longest Response Sector',
      zoneName: longestEtaResp?.roomLabel ?? 'Exterior Gate',
      floorLabel: `Floor ${longestEtaResp?.floorId ?? 1}`,
      metricLabel: `ETA ${longestEtaResp?.etaS ?? 12}s (${longestEtaResp?.callsign ?? 'UNIT-1'})`,
      severity: 'MEDIUM'
    }
  ];

  return {
    replayTimeline,
    decisionAudit,
    zoneHeatmap
  };
}
