import { describe, expect, it } from 'vitest';
import { buildSimulatedSnapshotAtTick } from '../src/services/MockSnapshotProvider';
import { computeAiDecisionTraces } from '../src/simulation/AiDecisionExplainEngine';

describe('AiDecisionExplainEngine (Phase 9.6.7)', () => {
  it('progressively emits explainable AI decision traces with alternatives, ETA, savings, and risk', () => {
    const t5 = computeAiDecisionTraces(buildSimulatedSnapshotAtTick(5));
    expect(t5).toHaveLength(0);

    const t12 = computeAiDecisionTraces(buildSimulatedSnapshotAtTick(12));
    expect(t12).toHaveLength(1);
    expect(t12[0]?.confidencePct).toBe(96);
    expect(t12[0]?.timeSavingsS).toBeGreaterThan(0);
    expect(t12[0]?.alternatives.some((a) => a.selected)).toBe(true);

    const t32 = computeAiDecisionTraces(buildSimulatedSnapshotAtTick(32));
    expect(t32).toHaveLength(4);
    for (const trace of t32) {
      expect(trace.unitsRedirected.length).toBeGreaterThan(0);
      expect(trace.impact.length).toBeGreaterThan(5);
      expect(trace.riskReductionPct).toBeGreaterThan(0);
    }
  });
});
