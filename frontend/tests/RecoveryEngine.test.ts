import { describe, expect, it } from 'vitest';
import { buildSimulatedSnapshotAtTick } from '../src/services/MockSnapshotProvider';
import { computeRecoveryState } from '../src/simulation/RecoveryEngine';

describe('RecoveryEngine (Phase 9.6.10)', () => {
  it('stays inactive during active incident and cools fire & restores production across ticks 34-39', () => {
    const t20 = computeRecoveryState(buildSimulatedSnapshotAtTick(20));
    expect(t20.recoveryActive).toBe(false);
    expect(t20.stage).toBe('NotStarted');

    const t34 = computeRecoveryState(buildSimulatedSnapshotAtTick(34));
    expect(t34.recoveryActive).toBe(true);
    expect(t34.stage).toBe('ThermalCooling');

    const t39 = computeRecoveryState(buildSimulatedSnapshotAtTick(39));
    expect(t39.stage).toBe('ProductionRestart');
    expect(t39.recoveryProgressPct).toBe(100);
    expect(t39.metrics.powerRestoredPct).toBe(100);
    expect(t39.metrics.machinesRestarted).toBe(4);
    expect(t39.metrics.workersReturned).toBe(10);
    expect(t39.effectiveFires[0]?.heatReleaseKw).toBeLessThan(
      t20.effectiveFires[0]?.heatReleaseKw ?? 9999
    );
  });
});
