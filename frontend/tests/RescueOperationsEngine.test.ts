import { describe, expect, it } from 'vitest';
import { buildSimulatedSnapshotAtTick } from '../src/services/MockSnapshotProvider';
import {
  computeRescueOperationsState,
  type VictimLifecycleStage
} from '../src/simulation/RescueOperationsEngine';

describe('RescueOperationsEngine (Phase 9.6.9)', () => {
  it('progresses Occupant-01 through all 8 victim lifecycle stages and relocates out of Room 201', () => {
    const observed = new Set<VictimLifecycleStage>();
    for (let t = 0; t <= 39; t += 1) {
      const state = computeRescueOperationsState(buildSimulatedSnapshotAtTick(t));
      const rec = state.victimRecords.find((r) => r.occupantId === 1);
      if (rec) observed.add(rec.stage);
    }

    const expected: VictimLifecycleStage[] = [
      'Unknown',
      'Detected',
      'Located',
      'Assigned',
      'Reached',
      'Treated',
      'Evacuated',
      'HospitalTransfer'
    ];
    for (const s of expected) {
      expect(observed.has(s)).toBe(true);
    }

    const t37 = computeRescueOperationsState(buildSimulatedSnapshotAtTick(37));
    const occ1 = t37.effectiveOccupants.find((o) => o.id === 1);
    expect(occ1?.floorId).toBe(1);
    expect(occ1?.trapped).toBe(false);
    expect(t37.hospitalTransferCount).toBe(1);
  });

  it('updates mission progress continuously across Rescue, Evacuation, Search, and Medical', () => {
    const t5 = computeRescueOperationsState(buildSimulatedSnapshotAtTick(5));
    const t35 = computeRescueOperationsState(buildSimulatedSnapshotAtTick(35));
    const m3Early = t5.effectiveMissions.find((m) => m.id === 3)?.progressRatio ?? 0;
    const m3Late = t35.effectiveMissions.find((m) => m.id === 3)?.progressRatio ?? 0;
    expect(m3Late).toBeGreaterThan(m3Early);
  });
});
