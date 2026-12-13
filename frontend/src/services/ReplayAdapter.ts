import type { DigitalTwinSnapshot, MissionTimelineEvent } from '../types/snapshot';
import { computeSnapshotIntegrityDigest } from './SnapshotAdapter';

export interface ReplayIntegritySummary {
  readonly totalFrames: number;
  readonly verifiedFrames: number;
  readonly corruptedTicks: readonly number[];
  readonly integrityOk: boolean;
}

/**
 * Strictly Read-Only Black Box Replay Adapter (Phase 7.7 / 7.9).
 * Replay mode never mutates backend state or issues actuator/mission commands.
 */
export class ReplayAdapter {
  private readonly frames: readonly DigitalTwinSnapshot[];

  constructor(frames: readonly DigitalTwinSnapshot[]) {
    this.frames = [...frames].sort((a, b) => a.tick - b.tick);
  }

  get count(): number {
    return this.frames.length;
  }

  get allFrames(): readonly DigitalTwinSnapshot[] {
    return this.frames;
  }

  frameAtTick(tick: number): DigitalTwinSnapshot | undefined {
    if (this.frames.length === 0) {
      return undefined;
    }
    const clamped = Math.max(0, Math.min(this.frames.length - 1, Math.round(tick)));
    return this.frames.find((f) => f.tick === clamped) ?? this.frames[clamped];
  }

  verifyIntegrity(): ReplayIntegritySummary {
    const corrupted: number[] = [];
    for (const f of this.frames) {
      if (computeSnapshotIntegrityDigest(f) !== f.checksumFnv1a) {
        corrupted.push(f.tick);
      }
    }
    return {
      totalFrames: this.frames.length,
      verifiedFrames: this.frames.length - corrupted.length,
      corruptedTicks: corrupted,
      integrityOk: corrupted.length === 0
    };
  }

  filterTimeline(
    snapshot: DigitalTwinSnapshot,
    query: string,
    category: string
  ): readonly MissionTimelineEvent[] {
    const q = query.trim().toLowerCase();
    return snapshot.timeline.filter((ev) => {
      const catMatch = category === 'All' || ev.category === category;
      if (!catMatch) {
        return false;
      }
      if (!q) {
        return true;
      }
      return (
        ev.summary.toLowerCase().includes(q) ||
        ev.source.toLowerCase().includes(q) ||
        ev.category.toLowerCase().includes(q)
      );
    });
  }

  exportSnapshotJson(snapshot: DigitalTwinSnapshot, operatorRole: string): string {
    return JSON.stringify(
      {
        exportedAtIso: new Date().toISOString(),
        timezone: Intl.DateTimeFormat().resolvedOptions().timeZone,
        readOnlyReplayExport: true,
        authorizedRole: operatorRole,
        checksumFnv1a: snapshot.checksumFnv1a,
        versions: snapshot.versions,
        snapshot
      },
      null,
      2
    );
  }
}
