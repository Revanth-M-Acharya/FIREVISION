import { describe, expect, it } from 'vitest';
import { getScenarioById } from '../src/director/ScenarioCatalog';
import { evaluateStorySyncBundle } from '../src/director/StorySyncEngine';

describe('StorySyncEngine (Phase 11.12)', () => {
  const footprint = { x: 0, y: 0, widthM: 140, heightM: 84 };

  it('derives continuous tick, subtitles, camera, vehicles, suppression, and floor isolation atomically', () => {
    const scenario = getScenarioById('battery-lab-fire');

    // Ch 06: Exterior vehicle dispatch (no floor isolation)
    const ch6 = scenario.chapters[5]!;
    const sync6 = evaluateStorySyncBundle(ch6, 5, 0.55, footprint, scenario.originZone);
    expect(sync6.isolationActive).toBe(false);
    expect(sync6.focusFloorId).toBeNull();
    expect(sync6.clock.continuousTick).toBeCloseTo(24.145, 2);
    expect(sync6.vehicles.stageLabel).toBe('ReversingAndParking');
    expect(sync6.subtitleLines.length).toBeGreaterThanOrEqual(1);
    expect(sync6.subtitleLines.length).toBeLessThanOrEqual(2);

    // Ch 08: Active interior suppression (Floor 2 isolated, water + steam active)
    const ch8 = scenario.chapters[7]!;
    const sync8 = evaluateStorySyncBundle(ch8, 7, 0.65, footprint, scenario.originZone);
    expect(sync8.isolationActive).toBe(true);
    expect(sync8.focusFloorId).toBe(2);
    expect(sync8.suppression.waterSprayIntensity).toBeGreaterThan(0.5);
    expect(sync8.suppression.steamIntensity).toBeGreaterThan(0.2);
  });

  it('locks subtitle index to active live voice sentence without drift', () => {
    const scenario = getScenarioById('battery-lab-fire');
    const ch4 = scenario.chapters[3]!;
    const locked = evaluateStorySyncBundle(ch4, 3, 0.75, footprint, scenario.originZone, 0, true);
    expect(locked.effectiveSentenceIndex).toBe(0);
    expect(locked.subtitleLines.length).toBeLessThanOrEqual(2);
  });
});
