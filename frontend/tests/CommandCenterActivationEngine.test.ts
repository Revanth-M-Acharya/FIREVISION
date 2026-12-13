import { describe, expect, it } from 'vitest';
import { buildSimulatedSnapshotAtTick } from '../src/services/MockSnapshotProvider';
import { computeCommandCenterActivationState } from '../src/simulation/CommandCenterActivationEngine';

describe('CommandCenterActivationEngine (Phase 9.6.3)', () => {
  it('transitions command posture from Baseline to Alert, Emergency, and QnxAuthoritative', () => {
    const t0 = computeCommandCenterActivationState(buildSimulatedSnapshotAtTick(0));
    expect(t0.posture).toBe('Baseline');
    expect(t0.aiConfidencePct).toBe(8);

    const t4 = computeCommandCenterActivationState(buildSimulatedSnapshotAtTick(4));
    expect(t4.posture).toBe('Alert');

    const t12 = computeCommandCenterActivationState(buildSimulatedSnapshotAtTick(12));
    expect(t12.posture).toBe('Emergency');

    const t15 = computeCommandCenterActivationState(buildSimulatedSnapshotAtTick(15));
    expect(t15.posture).toBe('QnxAuthoritative');
    expect(t15.aiConfidencePct).toBe(99);
    expect(t15.totalHeatReleaseKw).toBeGreaterThan(t0.totalHeatReleaseKw);
    expect(t15.fireGrowthPct).toBeGreaterThan(0);
  });

  it('reflects sensor degradation in subsystem health and emits progressive comm logs', () => {
    const t5 = computeCommandCenterActivationState(buildSimulatedSnapshotAtTick(5));
    const t28 = computeCommandCenterActivationState(buildSimulatedSnapshotAtTick(28));

    expect(t28.liveComms.length).toBeGreaterThan(t5.liveComms.length);
    const fusionHealth = t28.subsystemHealth.find((s) => s.name === 'Sensor Fusion');
    expect(fusionHealth?.status).toBe('Degraded');
  });
});
