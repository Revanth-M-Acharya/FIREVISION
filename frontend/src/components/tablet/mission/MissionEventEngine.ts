import type { ScenarioDefinition } from '../../../director/ScenarioCatalog';
import type { DigitalTwinSnapshot } from '../../../types/snapshot';
import { formatDurationSeconds } from '../../../utils/formatters';
import type { QnxAdvisorState } from '../advisor/advisorTypes';
import type { FacilitySystemStates, IssuedCommandRecord } from '../decisions/decisionTypes';
import type { DynamicIncidentEvent, EvaluatedMissionObjective } from './missionTypes';

export function buildDynamicIncidentEvents(
  scenario: ScenarioDefinition,
  chapterIndex: number,
  missionElapsedS: number,
  snapshot: DigitalTwinSnapshot,
  facilitySystems: FacilitySystemStates,
  issuedCommands: readonly IssuedCommandRecord[],
  advisorState: QnxAdvisorState,
  objectives: readonly EvaluatedMissionObjective[],
  failureReasons: readonly string[]
): readonly DynamicIncidentEvent[] {
  const ch = chapterIndex + 1;
  const origin = scenario.originZone;
  const events: DynamicIncidentEvent[] = [];

  const pushEvent = (ev: Omit<DynamicIncidentEvent, 'timestampLabel'>) => {
    events.push({
      ...ev,
      timestampLabel: formatDurationSeconds(ev.elapsedS)
    });
  };

  pushEvent({
    id: 'evt-ch1-baseline',
    elapsedS: 1,
    type: 'INFORMATION',
    severity: 'INFO',
    location: origin,
    description: `Baseline sensor network online across ${scenario.title}.`,
    affectedTeams: ['SECURITY'],
    lifecycle: ch >= 2 ? 'Resolves' : 'Appears'
  });

  if (ch >= 2) {
    pushEvent({
      id: 'evt-ch2-anomaly',
      elapsedS: Math.min(missionElapsedS, 14),
      type: 'QNX',
      severity: 'WARNING',
      location: origin,
      description: `QNX cross-validated thermal & atmospheric anomaly inside ${origin}.`,
      affectedTeams: ['ALPHA TEAM', 'SECURITY'],
      lifecycle: ch >= 4 ? 'Escalates' : 'Appears'
    });
  }

  if (ch >= 3) {
    pushEvent({
      id: 'evt-ch3-smoke-gas',
      elapsedS: Math.min(missionElapsedS, 28),
      type: 'HAZARD',
      severity: advisorState.buildingAnalysis.smokeSpreadPct > 40 ? 'CRITICAL' : 'HIGH',
      location: `${origin} Corridor`,
      description: `Smoke spread at ${advisorState.buildingAnalysis.smokeSpreadPct}% and gas at ${advisorState.buildingAnalysis.gasSpreadPpm} ppm.`,
      affectedTeams: ['ALPHA TEAM', 'HAZMAT TEAM'],
      lifecycle: facilitySystems.dampersClosed ? 'Resolves' : 'Escalates'
    });
  }

  if (ch >= 4) {
    pushEvent({
      id: 'evt-ch4-door-power',
      elapsedS: Math.min(missionElapsedS, 42),
      type: 'SYSTEM',
      severity: facilitySystems.powerIsolated ? 'INFO' : 'HIGH',
      location: 'Main Electrical & Fire Doors',
      description: facilitySystems.powerIsolated
        ? 'Electrical busbars isolated cleanly; fire dampers locked.'
        : 'High voltage risk & door obstruction check pending electrical isolation.',
      affectedTeams: ['SECURITY', 'ALPHA TEAM'],
      lifecycle: facilitySystems.powerIsolated ? 'Resolves' : 'Escalates'
    });
  }

  if (ch >= 5) {
    const trapped = snapshot.occupants.filter((o) => o.trapped).length;
    pushEvent({
      id: 'evt-ch5-victim-corridor',
      elapsedS: Math.min(missionElapsedS, 56),
      type: 'CRITICAL',
      severity: trapped > 0 ? 'CRITICAL' : 'HIGH',
      location: 'Floor 2 East Corridor',
      description:
        trapped > 0
          ? `Victim discovered in obstructed corridor (${trapped} trapped). Evacuation & ALS rescue active.`
          : 'East Wing egress routes flowing cleanly under Police perimeter control.',
      affectedTeams: ['BRAVO TEAM', 'EMS TEAM', 'POLICE'],
      lifecycle: ch >= 8 ? 'Resolves' : 'Appears'
    });
  }

  if (ch >= 6) {
    pushEvent({
      id: 'evt-ch6-escalation',
      elapsedS: Math.min(missionElapsedS, 72),
      type: 'WARNING',
      severity: 'HIGH',
      location: origin,
      description:
        scenario.id === 'flood'
          ? 'Water pressure drop detected on auxiliary coolant header — bypass valve active.'
          : 'Flashover temperature gradient & radio attenuation reported near core compartment.',
      affectedTeams: ['ALPHA TEAM', 'CHARLIE TEAM', 'HAZMAT TEAM'],
      lifecycle: ch >= 8 ? 'Resolves' : 'Escalates'
    });
  }

  if (ch >= 7) {
    const degradedSensors = snapshot.sensors.filter((s) => s.health !== 'Healthy').length;
    pushEvent({
      id: 'evt-ch7-sensor-resilience',
      elapsedS: Math.min(missionElapsedS, 86),
      type: 'QNX',
      severity: degradedSensors > 0 ? 'WARNING' : 'INFO',
      location: origin,
      description:
        degradedSensors > 0
          ? `${degradedSensors} primary sensor(s) faulted; QNX redundant telemetry failover maintained.`
          : 'Multi-team suppression water pressure stabilized; comms relayed through repeater.',
      affectedTeams: ['ALPHA TEAM', 'CHARLIE TEAM'],
      lifecycle: ch >= 9 ? 'Resolves' : 'Appears'
    });
  }

  if (ch >= 9) {
    pushEvent({
      id: 'evt-ch9-containment',
      elapsedS: Math.min(missionElapsedS, 108),
      type: 'MISSION',
      severity: 'INFO',
      location: 'Facility Envelope',
      description:
        'Hazard contained; positive-pressure ventilation and utility clearance underway.',
      affectedTeams: ['HAZMAT TEAM', 'SECURITY'],
      lifecycle: ch >= 10 ? 'Resolves' : 'Appears'
    });
  }

  // Live Commander command events
  for (const cmd of issuedCommands) {
    pushEvent({
      id: `evt-cmd-${cmd.id}`,
      elapsedS: cmd.issuedAtS,
      type: 'TEAM',
      severity: cmd.status === 'Warning' ? 'WARNING' : 'INFO',
      location: `${cmd.targetLabel} (Floor ${cmd.floorId})`,
      description: `${cmd.team} executed [${cmd.command}]: ${cmd.resultSummary}`,
      affectedTeams: [cmd.team],
      lifecycle: 'Appears'
    });
  }

  // Mission failures / blocked objective notifications
  for (let i = 0; i < failureReasons.length; i++) {
    pushEvent({
      id: `evt-fail-${i}`,
      elapsedS: missionElapsedS,
      type: 'CRITICAL',
      severity: 'CRITICAL',
      location: origin,
      description: failureReasons[i]!,
      affectedTeams: ['ALPHA TEAM', 'SECURITY'],
      lifecycle: 'Escalates'
    });
  }

  const failedObjCount = objectives.filter(
    (o) => o.status === 'FAILED' || o.status === 'EXPIRED'
  ).length;
  if (failedObjCount > 0) {
    pushEvent({
      id: 'evt-obj-failed-notice',
      elapsedS: missionElapsedS,
      type: 'MISSION',
      severity: 'CRITICAL',
      location: 'Command Authority',
      description: `${failedObjCount} tactical objective(s) flagged FAILED or EXPIRED in current audit.`,
      affectedTeams: ['ALPHA TEAM'],
      lifecycle: 'Expires'
    });
  }

  // Newest on top, deterministically sorted
  return events.sort((a, b) => b.elapsedS - a.elapsedS);
}
