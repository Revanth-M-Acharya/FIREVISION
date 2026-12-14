import type { FacilitySystemStates, IssuedCommandRecord } from '../decisions/decisionTypes';
import type { MissionObjectiveDefinition } from './missionTypes';

export interface DependencyCheckResult {
  readonly isBlocked: boolean;
  readonly dependencyReasons: readonly string[];
  readonly prerequisitesMet: boolean;
}

export function evaluateObjectiveDependencies(
  objective: MissionObjectiveDefinition,
  completedIds: ReadonlySet<string>,
  facilitySystems: FacilitySystemStates,
  issuedCommands: readonly IssuedCommandRecord[],
  scenarioId: string,
  chapterNumber: number
): DependencyCheckResult {
  const reasons: string[] = [];

  for (const depId of objective.dependencies) {
    if (!completedIds.has(depId)) {
      reasons.push(`Requires completion of prerequisite [${depId}].`);
    }
  }

  // Explicit operational safety locks explained by QNX
  if (
    objective.id === 'obj-m7-suppress' &&
    !facilitySystems.powerIsolated &&
    !completedIds.has('obj-m3-electrical')
  ) {
    reasons.push('Cannot authorize full water suppression until electrical busbars are isolated.');
  }

  if (
    objective.id === 'obj-m6-rescue' &&
    !facilitySystems.fireDoorsSealed &&
    chapterNumber < 5 &&
    issuedCommands.every((c) => c.command !== 'Dispatch Team')
  ) {
    reasons.push(
      'Cannot commit extraction team until staging corridor and fire door perimeter are secured.'
    );
  }

  if (
    (scenarioId === 'chemical-leak' || scenarioId === 'gas-leak') &&
    objective.id === 'obj-m8-ventilate' &&
    !facilitySystems.dampersClosed &&
    !completedIds.has('obj-m5-protect-core')
  ) {
    reasons.push(
      'Cannot purge toxic compartment until HazMat containment dampers are confirmed closed.'
    );
  }

  if (
    objective.id === 'obj-m9-restore' &&
    !completedIds.has('obj-m7-suppress') &&
    !completedIds.has('obj-m8-ventilate')
  ) {
    reasons.push('Cannot restore facility utilities before hazard knockdown and smoke purge.');
  }

  return {
    isBlocked: reasons.length > 0,
    dependencyReasons: reasons,
    prerequisitesMet: reasons.length === 0
  };
}
