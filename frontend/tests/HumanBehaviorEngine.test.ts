import { describe, expect, it } from 'vitest';
import { buildSimulatedSnapshotAtTick } from '../src/services/MockSnapshotProvider';
import { computeBaselineFactoryState } from '../src/simulation/BaselineFactoryLifeEngine';
import { computeHumanBehaviorState } from '../src/simulation/HumanBehaviorEngine';

describe('HumanBehaviorEngine (Phase 9.6.4)', () => {
  it('keeps NormalDuty before alarm and triggers role-specific intents on alarm', () => {
    const building = buildSimulatedSnapshotAtTick(0).building;
    const t5 = computeHumanBehaviorState(5, building, computeBaselineFactoryState(5, building));
    expect(t5.summary.alarmTriggered).toBe(false);
    expect(t5.summary.musterHeadcount).toBe(0);
    expect(t5.intents['staff-rec-01']).toBe('NormalDuty');

    const t12 = computeHumanBehaviorState(12, building, computeBaselineFactoryState(12, building));
    expect(t12.summary.alarmTriggered).toBe(true);
    expect(t12.intents['staff-rec-01']).toBe('RallyingCoworkers');
    expect(t12.intents['staff-eng-01']).toBe('EmergencyStop');
    expect(t12.intents['staff-vis-01']).toBe('FollowingSecurity');
    expect(t12.intents['staff-sec-01']).toBe('LockingRestrictedAreas');
    expect(t12.intents['staff-qa-01']).toBe('CheckingAssignedZone');
  });

  it('evacuates personnel to Muster Zone A with E-Stop and fire doors confirmed', () => {
    const building = buildSimulatedSnapshotAtTick(0).building;
    const t28 = computeHumanBehaviorState(28, building, computeBaselineFactoryState(28, building));

    expect(t28.summary.eStopConfirmed).toBe(true);
    expect(t28.summary.fireDoorsClosed).toBe(true);
    expect(t28.summary.musterHeadcount).toBe(t28.summary.totalPersonnel);
    expect(t28.summary.evacuatingCount).toBe(0);
    expect(t28.factoryState.metrics.powerDrawKw).toBe(420);
  });
});
