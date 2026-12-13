import type { DigitalTwinSnapshot } from '../types/snapshot';
import { DigitalTwinSyncClient, type SnapshotDeltaPacketWire } from './DigitalTwinSyncClient';
import { adaptExternalSnapshot, computeSnapshotIntegrityDigest } from './SnapshotAdapter';
import type { SnapshotCache } from './SnapshotCache';

export interface StreamEnvelopeWire {
  readonly kind: 'data' | 'heartbeat' | 'ack' | 'error';
  readonly seq: number;
  readonly topic: string;
  readonly tick: number;
  readonly timestampUtc: string;
  readonly compressed: boolean;
  readonly encoding: 'json' | 'gzip+base64';
  readonly payload: unknown;
}

export interface WebSocketClientCallbacks {
  readonly onSnapshot: (snapshot: DigitalTwinSnapshot, topic: string, seq: number) => void;
  readonly onStatus: (connected: boolean, warning?: string) => void;
}

export function buildWebSocketStreamUrl(baseUrl: string, lastSeq: number | null): string {
  const cleaned = baseUrl.trim().replace(/\/+$/, '');
  const wsBase = cleaned.replace(/^http:/i, 'ws:').replace(/^https:/i, 'wss:');
  const params = new URLSearchParams({ topics: '*', compress: 'true' });
  if (lastSeq !== null && lastSeq >= 0) {
    params.set('last_seq', String(lastSeq));
  }
  return `${wsBase}/api/v1/ws/stream?${params.toString()}`;
}

async function decodeWirePayload(frame: StreamEnvelopeWire): Promise<unknown> {
  if (!frame.compressed || frame.encoding !== 'gzip+base64') {
    return frame.payload;
  }
  if (typeof frame.payload !== 'string') {
    return frame.payload;
  }
  const binary = globalThis.atob(frame.payload);
  const bytes = new Uint8Array(binary.length);
  for (let i = 0; i < binary.length; i += 1) {
    bytes[i] = binary.charCodeAt(i);
  }
  if (typeof DecompressionStream === 'undefined') {
    return frame.payload;
  }
  const stream = new Blob([bytes]).stream().pipeThrough(new DecompressionStream('gzip'));
  const text = await new Response(stream).text();
  return JSON.parse(text) as unknown;
}

function mergePositionedEntities<
  T extends { readonly id: number; readonly position?: { readonly x: number } }
>(existing: readonly T[], incoming: readonly unknown[]): T[] {
  const fullItems = incoming.filter((item): item is T => {
    if (!item || typeof item !== 'object') return false;
    const candidate = item as { id?: unknown; position?: { x?: unknown } };
    return typeof candidate.id === 'number' && typeof candidate.position?.x === 'number';
  });
  if (fullItems.length === incoming.length && incoming.length > 0) {
    return fullItems;
  }
  const byId = new Map<number, T>(existing.map((item) => [item.id, item]));
  for (const raw of incoming) {
    if (!raw || typeof raw !== 'object') continue;
    const patch = raw as Partial<T> & { id?: unknown };
    if (typeof patch.id === 'number') {
      const prev = byId.get(patch.id);
      if (prev) {
        byId.set(patch.id, { ...prev, ...patch });
      }
    }
  }
  return Array.from(byId.values());
}

/**
 * Zero-polling FastAPI WebSocket streaming client (Phase 9.3).
 * Supports gzip+base64 decompression, heartbeat pong replies, topic updates,
 * and exponential backoff reconnection with sequence recovery (`last_seq`).
 */
export class WebSocketSnapshotClient {
  private readonly baseUrl: string;
  private readonly cache: SnapshotCache;
  private readonly callbacks: WebSocketClientCallbacks;
  private readonly syncClient = new DigitalTwinSyncClient();
  private socket: WebSocket | null = null;
  private reconnectTimer: ReturnType<typeof globalThis.setTimeout> | null = null;
  private closedByCaller = false;
  private attempt = 0;
  private lastSeq: number | null = null;

  constructor(baseUrl: string, cache: SnapshotCache, callbacks: WebSocketClientCallbacks) {
    this.baseUrl = baseUrl;
    this.cache = cache;
    this.callbacks = callbacks;
  }

  connect(): void {
    if (!this.baseUrl.trim() || typeof WebSocket === 'undefined') {
      return;
    }
    this.closedByCaller = false;
    this.openSocket();
  }

  disconnect(): void {
    this.closedByCaller = true;
    if (this.reconnectTimer !== null) {
      globalThis.clearTimeout(this.reconnectTimer);
      this.reconnectTimer = null;
    }
    if (this.socket) {
      this.socket.close();
      this.socket = null;
    }
  }

  sendControl(message: {
    readonly action: 'subscribe' | 'unsubscribe' | 'pong' | 'recover' | 'ping';
    readonly topics?: readonly string[];
    readonly last_seq?: number;
  }): void {
    if (this.socket && this.socket.readyState === WebSocket.OPEN) {
      this.socket.send(JSON.stringify(message));
    }
  }

  private openSocket(): void {
    const url = buildWebSocketStreamUrl(this.baseUrl, this.lastSeq);
    const ws = new WebSocket(url);
    this.socket = ws;

    ws.onopen = () => {
      this.attempt = 0;
      this.callbacks.onStatus(true);
    };

    ws.onmessage = (event: MessageEvent<string>) => {
      void this.handleMessage(event.data);
    };

    ws.onerror = () => {
      this.callbacks.onStatus(false, 'WebSocket stream interrupted; recovering connection');
    };

    ws.onclose = () => {
      this.socket = null;
      if (!this.closedByCaller) {
        this.scheduleReconnect();
      }
    };
  }

  private scheduleReconnect(): void {
    if (this.closedByCaller || this.reconnectTimer !== null) {
      return;
    }
    const delayMs = Math.min(4000, 400 * Math.pow(2, this.attempt));
    this.attempt += 1;
    this.callbacks.onStatus(false, `Reconnecting to WebSocket stream in ${delayMs}ms…`);
    this.reconnectTimer = globalThis.setTimeout(() => {
      this.reconnectTimer = null;
      if (!this.closedByCaller) {
        this.openSocket();
      }
    }, delayMs);
  }

  async handleMessage(rawText: string): Promise<void> {
    let frame: StreamEnvelopeWire;
    try {
      frame = JSON.parse(rawText) as StreamEnvelopeWire;
    } catch {
      return;
    }

    if (typeof frame.seq === 'number' && frame.seq > (this.lastSeq ?? -1)) {
      this.lastSeq = frame.seq;
    }

    if (frame.kind === 'heartbeat') {
      this.sendControl({ action: 'pong' });
      return;
    }
    if (frame.kind !== 'data') {
      return;
    }

    let decoded: unknown;
    try {
      decoded = await decodeWirePayload(frame);
    } catch {
      return;
    }

    if (frame.topic === 'snapshot') {
      const adapted = adaptExternalSnapshot(decoded);
      if (adapted.ok && adapted.snapshot) {
        const synced = this.syncClient.acceptSnapshot(adapted.snapshot);
        if (synced.ok && synced.snapshot) {
          this.cache.set(synced.snapshot);
          this.callbacks.onSnapshot(synced.snapshot, 'snapshot', frame.seq);
        }
      }
      return;
    }

    if (frame.topic === 'sync_delta' && decoded && typeof decoded === 'object') {
      const applied = this.syncClient.applyDelta(
        this.cache.latest(),
        decoded as SnapshotDeltaPacketWire
      );
      if (applied.ok && applied.snapshot) {
        this.cache.set(applied.snapshot);
        this.callbacks.onSnapshot(applied.snapshot, 'sync_delta', frame.seq);
      } else if (applied.conflict) {
        this.sendControl({ action: 'recover', last_seq: Math.max(0, (this.lastSeq ?? 1) - 1) });
      }
      return;
    }

    const base = this.cache.latest();
    if (!base) {
      return;
    }

    let patched: DigitalTwinSnapshot | null = null;
    if (frame.topic === 'sensor' && Array.isArray(decoded)) {
      patched = {
        ...base,
        tick: frame.tick,
        sensors: mergePositionedEntities(base.sensors, decoded)
      };
    } else if (frame.topic === 'fire' && Array.isArray(decoded)) {
      patched = {
        ...base,
        tick: frame.tick,
        fires: mergePositionedEntities(base.fires, decoded)
      };
    } else if (frame.topic === 'heat_map' && Array.isArray(decoded)) {
      patched = {
        ...base,
        tick: frame.tick,
        heatCells: decoded as DigitalTwinSnapshot['heatCells']
      };
    } else if (frame.topic === 'smoke' && Array.isArray(decoded)) {
      patched = {
        ...base,
        tick: frame.tick,
        smoke: mergePositionedEntities(base.smoke, decoded)
      };
    } else if (frame.topic === 'firefighter' && Array.isArray(decoded)) {
      patched = {
        ...base,
        tick: frame.tick,
        firefighters: mergePositionedEntities(base.firefighters, decoded)
      };
    } else if (frame.topic === 'victim' && Array.isArray(decoded)) {
      patched = {
        ...base,
        tick: frame.tick,
        occupants: mergePositionedEntities(base.occupants, decoded)
      };
    } else if (frame.topic === 'timeline' && Array.isArray(decoded)) {
      patched = {
        ...base,
        tick: frame.tick,
        timeline: decoded as DigitalTwinSnapshot['timeline']
      };
    }

    if (patched) {
      const { checksumFnv1a: _old, ...rest } = patched;
      const verified: DigitalTwinSnapshot = {
        ...rest,
        checksumFnv1a: computeSnapshotIntegrityDigest(rest)
      };
      this.cache.set(verified);
      this.callbacks.onSnapshot(verified, frame.topic, frame.seq);
    }
  }
}
