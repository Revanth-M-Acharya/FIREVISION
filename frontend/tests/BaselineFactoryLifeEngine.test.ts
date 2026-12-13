import { describe, expect, it } from 'vitest';
import { buildSimulatedSnapshotAtTick } from '../src/services/MockSnapshotProvider';
import { computeBaselineFactoryState } from '../src/simulation/BaselineFactoryLifeEngine';

describe('BaselineFactoryLifeEngine (Phase 9.6.1)', () => {
  it('produces deterministic actors with job, destination, and schedule for every actor', () => {
    const snap = buildSimulatedSnapshotAtTick(0);
    const s1 = computeBaselineFactoryState(12, snap.building);
    const s2 = computeBaselineFactoryState(12, snap.building);

    expect(s1).toEqual(s2);
    expect(s1.personnel.length).toBeGreaterThanOrEqual(8);
    expect(s1.vehicles.length).toBeGreaterThanOrEqual(4);

    for (const p of s1.personnel) {
      expect(p.job.trim().length).toBeGreaterThan(4);
      expect(p.destination.trim().length).toBeGreaterThan(2);
      expect(p.scheduleSlot.trim().length).toBeGreaterThan(4);
    }

    for (const v of s1.vehicles) {
      expect(v.job.trim().length).toBeGreaterThan(4);
      expect(v.destination.trim().length).toBeGreaterThan(2);
      expect(v.scheduleSlot.trim().length).toBeGreaterThan(4);
    }
  });

  it('advances production metrics and purposeful vehicle/personnel trajectories across ticks', () => {
    const snap = buildSimulatedSnapshotAtTick(0);
    const t0 = computeBaselineFactoryState(0, snap.building);
    const t6 = computeBaselineFactoryState(6, snap.building);

    expect(t6.metrics.productionUnitsCompleted).toBeGreaterThan(
      t0.metrics.productionUnitsCompleted
    );
    expect(t6.metrics.powerDrawKw).toBeGreaterThan(1000);
    expect(t6.vehicles[0]?.position.x).not.toBe(t0.vehicles[0]?.position.x);
    expect(t6.personnel[1]?.position).not.toEqual(t0.personnel[1]?.position);
  });
});
