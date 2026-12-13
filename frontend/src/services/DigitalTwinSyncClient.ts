import type { DigitalTwinSnapshot } from '../types/snapshot';
import { computeSnapshotIntegrityDigest } from './SnapshotAdapter';

export interface SnapshotDeltaPacketWire {
  readonly fromSnapshotId: string;
  readonly toSnapshotId: string;
  readonly fromTick: number;
  readonly toTick: number;
  readonly fromVersion: number;
  readonly toVersion: number;
  readonly timestampMs: number;
  readonly replayMode: boolean;
  readonly changedDomains: readonly string[];
  readonly unchangedDomains: readonly string[];
  readonly patch: Readonly<Record<string, unknown>>;
  readonly targetChecksumFnv1a: string;
  readonly sizeSavingsRatio: number;
}

export interface SyncApplyResult {
  readonly ok: boolean;
  readonly snapshot?: DigitalTwinSnapshot;
  readonly conflict?: boolean;
  readonly reason?: string;
}

export function makeSnapshotId(snapshot: DigitalTwinSnapshot): string {
  const shortDigest = snapshot.checksumFnv1a.slice(0, 8);
  return `snap-${snapshot.incidentId}-v${snapshot.versions.snapshotVersion}-t${snapshot.tick}-${shortDigest}`;
}

/**
 * Frontend Single-Source-of-Truth synchronization verifier & delta applier (Phase 9.4).
 * Prevents out-of-order version/timestamp regressions and verifies checksum integrity.
 */
export class DigitalTwinSyncClient {
  private lastVersion = 0;
  private lastTimestampMs = 0;
  private lastSnapshotId: string | null = null;
  private estimatedClockOffsetMs = 0;

  get snapshotId(): string | null {
    return this.lastSnapshotId;
  }

  get clockOffsetMs(): number {
    return this.estimatedClockOffsetMs;
  }

  recordClockOffset(offsetMs: number): void {
    this.estimatedClockOffsetMs = offsetMs;
  }

  acceptSnapshot(candidate: DigitalTwinSnapshot): SyncApplyResult {
    const isReplay = candidate.sourceMode === 'ReplayArchive';
    if (!isReplay && this.lastVersion > 0) {
      if (candidate.versions.snapshotVersion < this.lastVersion) {
        return {
          ok: false,
          conflict: true,
          reason: `Stale version ${candidate.versions.snapshotVersion} < ${this.lastVersion}`
        };
      }
      if (candidate.timestampMs < this.lastTimestampMs) {
        return {
          ok: false,
          conflict: true,
          reason: `Timestamp regression ${candidate.timestampMs} < ${this.lastTimestampMs}`
        };
      }
    }

    const digestCheck = computeSnapshotIntegrityDigest(candidate);
    if (digestCheck !== candidate.checksumFnv1a) {
      return {
        ok: false,
        conflict: true,
        reason: `Checksum mismatch on candidate snapshot`
      };
    }

    this.lastVersion = candidate.versions.snapshotVersion;
    this.lastTimestampMs = candidate.timestampMs;
    this.lastSnapshotId = makeSnapshotId(candidate);
    return { ok: true, snapshot: candidate };
  }

  applyDelta(
    baseSnapshot: DigitalTwinSnapshot | undefined,
    delta: SnapshotDeltaPacketWire
  ): SyncApplyResult {
    if (!baseSnapshot) {
      return { ok: false, conflict: true, reason: 'Missing baseline snapshot for delta' };
    }
    const baseId = makeSnapshotId(baseSnapshot);
    if (baseId !== delta.fromSnapshotId) {
      return {
        ok: false,
        conflict: true,
        reason: `Delta baseline mismatch (${baseId} != ${delta.fromSnapshotId})`
      };
    }

    const mergedRaw: Record<string, unknown> = {
      ...baseSnapshot,
      ...delta.patch,
      tick: delta.toTick,
      timestampMs: delta.timestampMs,
      sourceMode: delta.replayMode ? 'ReplayArchive' : 'FastApiGateway',
      checksumFnv1a: delta.targetChecksumFnv1a
    };
    const merged = mergedRaw as unknown as DigitalTwinSnapshot;
    const expected = computeSnapshotIntegrityDigest(merged);
    if (expected !== delta.targetChecksumFnv1a) {
      return {
        ok: false,
        conflict: true,
        reason: `Delta integrity check failed (${expected} != ${delta.targetChecksumFnv1a})`
      };
    }

    this.lastVersion = delta.toVersion;
    this.lastTimestampMs = delta.timestampMs;
    this.lastSnapshotId = delta.toSnapshotId;
    return { ok: true, snapshot: merged };
  }
}
