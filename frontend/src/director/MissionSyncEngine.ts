import type {
  FacilitySystemStates,
  IssuedCommandRecord
} from '../components/tablet/decisions/decisionTypes';
import type { EvaluatedDecisionState } from '../components/tablet/decisions/decisionTypes';
import type { MissionStateSnapshot } from '../components/tablet/mission/missionTypes';
import type { MissionLogEntry } from '../components/tablet/tabletSyncSelectors';
import type { DigitalTwinSnapshot } from '../types/snapshot';
import type { MissionRadioState } from './radio/radioTypes';
import type { ScenarioDefinition } from './ScenarioCatalog';

export interface SyncValidationReport {
  readonly synchronized: boolean;
  readonly warnings: readonly string[];
  readonly checkedAtElapsedS: number;
  readonly checksPassed: number;
  readonly checksTotal: number;
}

export interface ValidateMissionSyncInput {
  readonly scenario: ScenarioDefinition;
  readonly chapterIndex: number;
  readonly missionElapsedS: number;
  readonly snapshot: DigitalTwinSnapshot;
  readonly decisionState: EvaluatedDecisionState;
  readonly radioState: MissionRadioState;
  readonly missionState: MissionStateSnapshot;
  readonly missionLog: readonly MissionLogEntry[];
  readonly issuedCommands: readonly IssuedCommandRecord[];
}

/**
 * Projects interactive Commander facility decisions and team dispatches onto a
 * read-only DigitalTwinSnapshot view so 3D Digital Twin doors, zones, fires, and
 * responders immediately reflect Commander actions without mutating simulation state.
 */
export function deriveSynchronizedSnapshot(
  snapshot: DigitalTwinSnapshot,
  facilitySystems: FacilitySystemStates,
  issuedCommands: readonly IssuedCommandRecord[]
): DigitalTwinSnapshot {
  if (
    !facilitySystems.fireDoorsSealed &&
    facilitySystems.lockedZones.length === 0 &&
    !facilitySystems.sprinklersEnabled &&
    issuedCommands.length === 0
  ) {
    return snapshot;
  }

  const doors = facilitySystems.fireDoorsSealed
    ? snapshot.building.doors.map((d) => (d.fireRated ? { ...d, open: false } : d))
    : snapshot.building.doors;

  const zones =
    facilitySystems.fireDoorsSealed || facilitySystems.lockedZones.length > 0
      ? snapshot.building.zones.map((z) => ({
          ...z,
          isolated:
            z.isolated ||
            facilitySystems.fireDoorsSealed ||
            facilitySystems.lockedZones.includes(z.name)
        }))
      : snapshot.building.zones;

  const fires = facilitySystems.sprinklersEnabled
    ? snapshot.fires.map((f) => ({
        ...f,
        heatReleaseKw: Math.round(f.heatReleaseKw * 0.85)
      }))
    : snapshot.fires;

  const hasRescueCmd = issuedCommands.some((c) => c.command === 'Prioritize Rescue');
  const hasDispatchCmd = issuedCommands.some((c) => c.command === 'Dispatch Team');
  const firefighters =
    hasRescueCmd || hasDispatchCmd
      ? snapshot.firefighters.map((ff, idx) => {
          if (hasRescueCmd && idx === 1) {
            return { ...ff, state: 'SearchAndRescue' as const };
          }
          if (hasDispatchCmd && idx === 0 && ff.state === 'Standby') {
            return { ...ff, state: 'InteriorAttack' as const };
          }
          return ff;
        })
      : snapshot.firefighters;

  return {
    ...snapshot,
    building: {
      ...snapshot.building,
      doors,
      zones
    },
    fires,
    firefighters
  };
}

/**
 * Deterministic synchronization audit verifying StoryClock, Radio, Decision Engine,
 * Mission Objectives, and Mission Log stay 1:1 aligned without drift or duplicates.
 */
export function validateMissionSynchronization(
  input: ValidateMissionSyncInput
): SyncValidationReport {
  const {
    scenario,
    chapterIndex,
    missionElapsedS,
    snapshot,
    decisionState,
    radioState,
    missionState,
    missionLog,
    issuedCommands
  } = input;

  const warnings: string[] = [];
  const checksTotal = 6;
  let checksPassed = 0;

  // 1. StoryClock chapter bounds
  if (chapterIndex >= 0 && chapterIndex < scenario.chapters.length) {
    checksPassed += 1;
  } else {
    warnings.push(`Chapter index ${chapterIndex} out of scenario bounds.`);
  }

  // 2. Snapshot tick validity
  if (Number.isFinite(snapshot.tick) && snapshot.tick >= 0) {
    checksPassed += 1;
  } else {
    warnings.push('DigitalTwinSnapshot tick is invalid.');
  }

  // 3. No early radio transmissions ahead of StoryClock
  const earlyRadio = radioState.delivered.find((tx) => tx.missionTimeS > missionElapsedS + 0.5);
  if (!earlyRadio) {
    checksPassed += 1;
  } else {
    warnings.push(`Radio transmission [${earlyRadio.id}] delivered ahead of StoryClock.`);
  }

  // 4. Active checkpoint window matches StoryClock
  if (
    !decisionState.activeCheckpoint ||
    decisionState.activeCheckpoint.triggerElapsedS <= missionElapsedS + 0.5
  ) {
    checksPassed += 1;
  } else {
    warnings.push('Active decision checkpoint triggered ahead of StoryClock.');
  }

  // 5. Objective completion never violates dependency prerequisites
  const completedSet = new Set(missionState.completedObjectives.map((o) => o.id));
  const brokenDep = missionState.completedObjectives.find((o) =>
    o.dependencies.some((dep) => !completedSet.has(dep))
  );
  if (!brokenDep) {
    checksPassed += 1;
  } else {
    warnings.push(`Objective [${brokenDep.id}] completed before prerequisite dependency.`);
  }

  // 6. Zero duplicate Mission Log IDs and zero duplicate Command IDs
  const logIds = new Set(missionLog.map((l) => l.id));
  const cmdIds = new Set(issuedCommands.map((c) => c.id));
  if (logIds.size === missionLog.length && cmdIds.size === issuedCommands.length) {
    checksPassed += 1;
  } else {
    warnings.push('Duplicate Mission Log or Command entry detected.');
  }

  return {
    synchronized: warnings.length === 0,
    warnings,
    checkedAtElapsedS: missionElapsedS,
    checksPassed,
    checksTotal
  };
}
