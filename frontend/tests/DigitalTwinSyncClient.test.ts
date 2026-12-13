import { describe, expect, it } from 'vitest';
import {
  DigitalTwinSyncClient,
  makeSnapshotId,
  type SnapshotDeltaPacketWire
} from '../src/services/DigitalTwinSyncClient';
import { generateScenarioArchive } from '../src/services/MockSnapshotProvider';

describe('DigitalTwinSyncClient (Phase 9.4 Single-Source Synchronization)', () => {
  it('generates canonical snapshotIds and rejects stale out-of-order versions', () => {
    const frames = generateScenarioArchive(10);
    const sync = new DigitalTwinSyncClient();

    const frame5 = frames[5]!;
    const frame3 = frames[3]!;
    const id5 = makeSnapshotId(frame5);
    expect(id5).toContain(`-v${frame5.versions.snapshotVersion}-t5-`);

    expect(sync.acceptSnapshot(frame5).ok).toBe(true);
    const staleRes = sync.acceptSnapshot(frame3);
    expect(staleRes.ok).toBe(false);
    expect(staleRes.conflict).toBe(true);
  });

  it('applies minimal delta updates and detects baseline ID conflicts', () => {
    const frames = generateScenarioArchive(6);
    const sync = new DigitalTwinSyncClient();
    const base = { ...frames[1]!, sourceMode: 'FastApiGateway' as const };
    const target = { ...frames[2]!, sourceMode: 'FastApiGateway' as const };

    expect(sync.acceptSnapshot(base).ok).toBe(true);

    const delta: SnapshotDeltaPacketWire = {
      fromSnapshotId: makeSnapshotId(base),
      toSnapshotId: makeSnapshotId(target),
      fromTick: base.tick,
      toTick: target.tick,
      fromVersion: base.versions.snapshotVersion,
      toVersion: target.versions.snapshotVersion,
      timestampMs: target.timestampMs,
      replayMode: false,
      changedDomains: ['fires', 'sensors', 'versions'],
      unchangedDomains: ['building'],
      patch: {
        fires: target.fires,
        sensors: target.sensors,
        versions: target.versions
      },
      targetChecksumFnv1a: target.checksumFnv1a,
      sizeSavingsRatio: 0.72
    };

    const applied = sync.applyDelta(base, delta);
    expect(applied.ok).toBe(true);
    expect(applied.snapshot?.tick).toBe(2);
    expect(applied.snapshot?.building.name).toBe(base.building.name);

    // Mismatched baseline triggers conflict safely without corrupting state
    const badApplied = sync.applyDelta(frames[0], delta);
    expect(badApplied.ok).toBe(false);
    expect(badApplied.conflict).toBe(true);
  });
});
