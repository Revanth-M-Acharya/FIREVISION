import { describe, expect, it } from 'vitest';
import { generateScenarioArchive } from '../src/services/MockSnapshotProvider';
import { ReplayAdapter } from '../src/services/ReplayAdapter';

describe('ReplayAdapter (Read-Only Black Box)', () => {
  it('verifies deterministic FNV-1a integrity across all archive frames', () => {
    const frames = generateScenarioArchive(12);
    const replay = new ReplayAdapter(frames);
    const summary = replay.verifyIntegrity();

    expect(summary.totalFrames).toBe(12);
    expect(summary.verifiedFrames).toBe(12);
    expect(summary.integrityOk).toBe(true);
    expect(replay.frameAtTick(7)?.tick).toBe(7);
  });

  it('filters timeline events and exports audited read-only JSON metadata', () => {
    const frames = generateScenarioArchive(5);
    const replay = new ReplayAdapter(frames);
    const snap = replay.frameAtTick(4)!;

    const sensorEvents = replay.filterTimeline(snap, 'SMK-201', 'Sensor');
    expect(sensorEvents.length).toBe(1);

    const exported = JSON.parse(replay.exportSnapshotJson(snap, 'Incident Commander')) as {
      readOnlyReplayExport: boolean;
      checksumFnv1a: string;
    };
    expect(exported.readOnlyReplayExport).toBe(true);
    expect(exported.checksumFnv1a).toBe(snap.checksumFnv1a);
  });
});
