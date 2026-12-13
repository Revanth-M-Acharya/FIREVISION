import { describe, expect, it } from 'vitest';
import { buildSimulatedSnapshotAtTick } from '../src/services/MockSnapshotProvider';
import { computeDynamicBuildingFireState } from '../src/simulation/DynamicBuildingFireEngine';

describe('DynamicBuildingFireEngine (Phase 9.6.5)', () => {
  it('activates sprinklers, stairwell pressurization, smoke extraction, and fire doors in order', () => {
    const t5 = computeDynamicBuildingFireState(buildSimulatedSnapshotAtTick(5));
    expect(t5.sprinklersActive).toBe(false);
    expect(t5.pressurizedStairwells).toBe(false);
    expect(t5.smokeExtractionActive).toBe(false);
    expect(t5.fireDoorsClosed).toBe(false);

    const t15 = computeDynamicBuildingFireState(buildSimulatedSnapshotAtTick(15));
    expect(t15.sprinklersActive).toBe(true);
    expect(t15.pressurizedStairwells).toBe(true);
    expect(t15.smokeExtractionActive).toBe(true);
    expect(t15.stairwellPressurePa).toBe(35);
    expect(t15.extractionCfm).toBe(48500);
    expect(t15.fireDoorsClosed).toBe(false);

    const t24 = computeDynamicBuildingFireState(buildSimulatedSnapshotAtTick(24));
    expect(t24.fireDoorsClosed).toBe(true);
    expect(t24.visibilityM).toBeLessThan(t5.visibilityM);
    expect(t24.blockedCorridorCount).toBeGreaterThanOrEqual(1);
  });
});
