import type { DigitalTwinSnapshot } from '../types/snapshot';
import { adaptExternalSnapshot } from './SnapshotAdapter';
import type { SnapshotCache } from './SnapshotCache';

export interface GatewayFetchResult {
  readonly snapshot: DigitalTwinSnapshot;
  readonly source: 'gateway' | 'cache-fallback';
  readonly warning?: string;
}

/**
 * Optional FastAPI Gateway transport adapter (Phase 7.9).
 * Gracefully degrades to the local SnapshotCache / MockSimulation when the gateway is absent.
 */
export class FastApiSnapshotAdapter {
  private readonly baseUrl: string;
  private readonly cache: SnapshotCache;

  constructor(baseUrl: string, cache: SnapshotCache) {
    this.baseUrl = baseUrl.replace(/\/+$/, '');
    this.cache = cache;
  }

  async fetchLatest(fallbackSnapshot: DigitalTwinSnapshot): Promise<GatewayFetchResult> {
    if (!this.baseUrl) {
      return { snapshot: fallbackSnapshot, source: 'cache-fallback' };
    }

    const controller = new AbortController();
    const timer = globalThis.setTimeout(() => controller.abort(), 1500);
    try {
      const response = await fetch(`${this.baseUrl}/api/v1/snapshot/latest`, {
        signal: controller.signal,
        headers: { Accept: 'application/json' }
      });
      if (!response.ok) {
        return {
          snapshot: this.cache.latest() ?? fallbackSnapshot,
          source: 'cache-fallback',
          warning: `Gateway returned HTTP ${response.status}; using local simulated cache`
        };
      }
      const json: unknown = await response.json();
      const adapted = adaptExternalSnapshot(json);
      if (!adapted.ok || !adapted.snapshot) {
        return {
          snapshot: this.cache.latest() ?? fallbackSnapshot,
          source: 'cache-fallback',
          warning: adapted.error ?? 'Gateway payload rejected'
        };
      }
      this.cache.set(adapted.snapshot);
      return { snapshot: adapted.snapshot, source: 'gateway' };
    } catch {
      return {
        snapshot: {
          ...(this.cache.latest() ?? fallbackSnapshot),
          feedStatus: 'Disconnected'
        },
        source: 'cache-fallback',
        warning: 'FastAPI gateway unreachable; displaying local simulation snapshot'
      };
    } finally {
      globalThis.clearTimeout(timer);
    }
  }
}
