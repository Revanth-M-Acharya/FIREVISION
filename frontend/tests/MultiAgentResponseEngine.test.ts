import { describe, expect, it } from 'vitest';
import { buildSimulatedSnapshotAtTick } from '../src/services/MockSnapshotProvider';
import { computeMultiAgentResponseState } from '../src/simulation/MultiAgentResponseEngine';

describe('MultiAgentResponseEngine (Phase 9.6.6)', () => {
  it('enforces zero duplicated tasks and safe spatial separation across all ticks', () => {
    for (const tick of [0, 14, 20, 26, 31, 35]) {
      const state = computeMultiAgentResponseState(buildSimulatedSnapshotAtTick(tick));
      expect(state.duplicatedTaskCount).toBe(0);
      expect(state.minPairwiseSeparationM).toBeGreaterThanOrEqual(2.0);
      expect(state.allAgents.length).toBe(7);
    }
  });

  it('triggers continuous replanning and retreats E1-LEAD cleanly on Exiting', () => {
    const t28 = computeMultiAgentResponseState(buildSimulatedSnapshotAtTick(28));
    const t32 = computeMultiAgentResponseState(buildSimulatedSnapshotAtTick(32));

    expect(t32.replanCount).toBeGreaterThan(t28.replanCount);
    const lead28 = t28.coordinatedFirefighters.find((f) => f.callsign === 'E1-LEAD');
    const lead32 = t32.coordinatedFirefighters.find((f) => f.callsign === 'E1-LEAD');
    expect(lead32?.position.x).toBeGreaterThan(lead28?.position.x ?? 0);
  });
});
