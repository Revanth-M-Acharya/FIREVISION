import type { DigitalTwinSnapshot } from '../types/snapshot';

export class SnapshotCache {
  private readonly capacity: number;
  private readonly entries = new Map<number, DigitalTwinSnapshot>();

  constructor(capacity = 128) {
    this.capacity = Math.max(1, capacity);
  }

  set(snapshot: DigitalTwinSnapshot): void {
    if (this.entries.has(snapshot.tick)) {
      this.entries.delete(snapshot.tick);
    } else if (this.entries.size >= this.capacity) {
      const oldestKey = this.entries.keys().next().value;
      if (oldestKey !== undefined) {
        this.entries.delete(oldestKey);
      }
    }
    this.entries.set(snapshot.tick, snapshot);
  }

  get(tick: number): DigitalTwinSnapshot | undefined {
    return this.entries.get(tick);
  }

  latest(): DigitalTwinSnapshot | undefined {
    let last: DigitalTwinSnapshot | undefined;
    for (const snap of this.entries.values()) {
      last = snap;
    }
    return last;
  }

  getAll(): readonly DigitalTwinSnapshot[] {
    return Array.from(this.entries.values()).sort((a, b) => a.tick - b.tick);
  }

  size(): number {
    return this.entries.size;
  }

  clear(): void {
    this.entries.clear();
  }
}
