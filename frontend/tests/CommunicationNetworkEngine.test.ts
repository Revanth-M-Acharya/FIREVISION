import { describe, expect, it } from 'vitest';
import { buildSimulatedSnapshotAtTick } from '../src/services/MockSnapshotProvider';
import { computeCommunicationNetworkState } from '../src/simulation/CommunicationNetworkEngine';

describe('CommunicationNetworkEngine (Phase 9.6.8)', () => {
  it('tracks all 8 operational communication channels and logs every message to timeline', () => {
    const t5 = computeCommunicationNetworkState(buildSimulatedSnapshotAtTick(5));
    expect(t5.channels).toHaveLength(8);
    expect(t5.messages).toHaveLength(1);
    expect(t5.timelineEvents).toHaveLength(1);

    const t35 = computeCommunicationNetworkState(buildSimulatedSnapshotAtTick(35));
    expect(t35.channels).toHaveLength(8);
    expect(t35.messages.length).toBe(10);
    expect(t35.timelineEvents.length).toBe(t35.messages.length);

    const channelsCovered = new Set(t35.messages.map((m) => m.channel));
    expect(channelsCovered.size).toBe(8);
  });
});
