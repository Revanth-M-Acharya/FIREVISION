import { describe, expect, it } from 'vitest';
import { buildSimulatedSnapshotAtTick } from '../src/services/MockSnapshotProvider';
import {
  computeCameraDirectorShot,
  type DirectorBeat
} from '../src/simulation/CameraDirectorEngine';

describe('CameraDirectorEngine (Phase 9.6.11)', () => {
  it('progresses through all 8 story-driven camera beats across the scenario', () => {
    const building = buildSimulatedSnapshotAtTick(0).building;
    const beats = new Set<DirectorBeat>();
    for (let t = 0; t <= 39; t += 1) {
      const shot = computeCameraDirectorShot(t, building);
      beats.add(shot.beat);
      expect(shot.position).toHaveLength(3);
      expect(shot.target).toHaveLength(3);
    }
    expect(beats.size).toBe(8);
  });
});
