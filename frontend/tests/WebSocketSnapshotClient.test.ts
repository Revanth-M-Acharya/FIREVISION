import { describe, expect, it, vi } from 'vitest';
import { generateScenarioArchive } from '../src/services/MockSnapshotProvider';
import { SnapshotCache } from '../src/services/SnapshotCache';
import {
  buildWebSocketStreamUrl,
  WebSocketSnapshotClient
} from '../src/services/WebSocketSnapshotClient';

describe('WebSocketSnapshotClient (Zero-Polling Streaming)', () => {
  it('derives ws/wss stream URLs with topics, compression, and recovery last_seq', () => {
    expect(buildWebSocketStreamUrl('http://127.0.0.1:8000/', null)).toBe(
      'ws://127.0.0.1:8000/api/v1/ws/stream?topics=*&compress=true'
    );
    expect(buildWebSocketStreamUrl('https://twin.local:8443', 42)).toBe(
      'wss://twin.local:8443/api/v1/ws/stream?topics=*&compress=true&last_seq=42'
    );
  });

  it('ingests streamed snapshot frames and replies to heartbeats with zero HTTP fetch polling', async () => {
    const fetchSpy = vi.spyOn(globalThis, 'fetch');
    const frames = generateScenarioArchive(5);
    const cache = new SnapshotCache(16);
    const received: number[] = [];

    const client = new WebSocketSnapshotClient('http://127.0.0.1:8000', cache, {
      onSnapshot: (snap) => {
        received.push(snap.tick);
      },
      onStatus: () => undefined
    });

    await client.handleMessage(
      JSON.stringify({
        kind: 'heartbeat',
        seq: 1,
        topic: 'heartbeat',
        tick: 0,
        timestampUtc: new Date().toISOString(),
        compressed: false,
        encoding: 'json',
        payload: { ts: 1 }
      })
    );

    const frame3 = frames[3]!;
    await client.handleMessage(
      JSON.stringify({
        kind: 'data',
        seq: 2,
        topic: 'snapshot',
        tick: frame3.tick,
        timestampUtc: new Date().toISOString(),
        compressed: false,
        encoding: 'json',
        payload: frame3
      })
    );

    expect(received).toEqual([3]);
    expect(cache.latest()?.tick).toBe(3);

    // Partial sensor telemetry patch without geometry preserves position safely
    await client.handleMessage(
      JSON.stringify({
        kind: 'data',
        seq: 3,
        topic: 'sensor',
        tick: 3,
        timestampUtc: new Date().toISOString(),
        compressed: false,
        encoding: 'json',
        payload: [{ id: frame3.sensors[0]!.id, value: 412.5, unit: 'C' }]
      })
    );
    const updatedSensors = cache.latest()?.sensors ?? [];
    expect(updatedSensors.length).toBe(frame3.sensors.length);
    expect(updatedSensors[0]?.value).toBe(412.5);
    expect(updatedSensors[0]?.position.x).toBe(frame3.sensors[0]!.position.x);

    expect(fetchSpy).not.toHaveBeenCalled();
    fetchSpy.mockRestore();
  });
});
