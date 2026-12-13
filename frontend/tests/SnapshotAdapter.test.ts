import { describe, expect, it } from 'vitest';
import { buildSimulatedSnapshotAtTick } from '../src/services/MockSnapshotProvider';
import { adaptExternalSnapshot, isContractCompatible } from '../src/services/SnapshotAdapter';
import { SnapshotCache } from '../src/services/SnapshotCache';

describe('SnapshotAdapter & SnapshotCache', () => {
  it('validates authentic simulated snapshots and rejects tampered checksums', () => {
    const valid = buildSimulatedSnapshotAtTick(5);
    const okRes = adaptExternalSnapshot(valid);
    expect(okRes.ok).toBe(true);
    expect(okRes.snapshot?.tick).toBe(5);

    const tampered = { ...valid, checksumFnv1a: '0000000000000000' };
    const badRes = adaptExternalSnapshot(tampered);
    expect(badRes.ok).toBe(false);
    expect(badRes.error).toContain('checksum mismatch');
  });

  it('rejects incompatible major contract versions and non-advisory payloads', () => {
    expect(isContractCompatible('1.0.0')).toBe(true);
    expect(isContractCompatible('2.0.0')).toBe(false);

    const valid = buildSimulatedSnapshotAtTick(2);
    const badVer = {
      ...valid,
      versions: { ...valid.versions, contractVersion: '2.0.0' }
    };
    expect(adaptExternalSnapshot(badVer).ok).toBe(false);

    const badAdvisory = {
      ...valid,
      recommendations: [{ ...valid.recommendations[0]!, advisoryOnly: false }]
    };
    expect(adaptExternalSnapshot(badAdvisory).ok).toBe(false);
  });

  it('evicts oldest snapshots cleanly when SnapshotCache exceeds capacity', () => {
    const cache = new SnapshotCache(3);
    cache.set(buildSimulatedSnapshotAtTick(0));
    cache.set(buildSimulatedSnapshotAtTick(1));
    cache.set(buildSimulatedSnapshotAtTick(2));
    cache.set(buildSimulatedSnapshotAtTick(3));

    expect(cache.size()).toBe(3);
    expect(cache.get(0)).toBeUndefined();
    expect(cache.latest()?.tick).toBe(3);
  });
});
