import { useEffect, useMemo, useState } from 'react';
import { generateScenarioArchive } from '../services/MockSnapshotProvider';
import { ReplayAdapter } from '../services/ReplayAdapter';
import { SnapshotCache } from '../services/SnapshotCache';
import { WebSocketSnapshotClient } from '../services/WebSocketSnapshotClient';
import { useSettingsStore } from '../state/useSettingsStore';
import { useUiStore } from '../state/useUiStore';
import type { DigitalTwinSnapshot } from '../types/snapshot';

const SCENARIO_FRAMES = generateScenarioArchive(40);
const sharedCache = new SnapshotCache(128);
for (const frame of SCENARIO_FRAMES) {
  sharedCache.set(frame);
}

export const TOTAL_SCENARIO_TICKS = SCENARIO_FRAMES.length;

export function useSnapshotStream() {
  const currentTick = useUiStore((s) => s.currentTick);
  const playing = useUiStore((s) => s.playing);
  const replayMode = useUiStore((s) => s.replayMode);
  const playbackRate = useUiStore((s) => s.playbackRate);
  const setCurrentTick = useUiStore((s) => s.setCurrentTick);
  const gatewayUrl = useSettingsStore((s) => s.gatewayUrl);

  const [streamedSnapshot, setStreamedSnapshot] = useState<DigitalTwinSnapshot | null>(null);
  const [streamConnected, setStreamConnected] = useState(false);
  const [streamWarning, setStreamWarning] = useState<string | undefined>(undefined);

  const replayAdapter = useMemo(() => new ReplayAdapter(SCENARIO_FRAMES), []);

  // Local offline playback timer when not bound to live WebSocket gateway
  useEffect(() => {
    if (!playing || (gatewayUrl.trim() && !replayMode && streamConnected)) {
      return undefined;
    }
    const intervalMs = Math.max(150, Math.round(1000 / Math.max(0.25, playbackRate)));
    const timer = globalThis.setInterval(() => {
      const next = (useUiStore.getState().currentTick + 1) % SCENARIO_FRAMES.length;
      setCurrentTick(next);
    }, intervalMs);
    return () => globalThis.clearInterval(timer);
  }, [playing, playbackRate, setCurrentTick, gatewayUrl, replayMode, streamConnected]);

  // Zero-polling FastAPI WebSocket streaming connection when gatewayUrl is configured
  useEffect(() => {
    if (replayMode || !gatewayUrl.trim()) {
      setStreamedSnapshot(null);
      setStreamConnected(false);
      setStreamWarning(undefined);
      return undefined;
    }

    const client = new WebSocketSnapshotClient(gatewayUrl, sharedCache, {
      onSnapshot: (snap) => {
        setStreamedSnapshot(snap);
        setCurrentTick(snap.tick % SCENARIO_FRAMES.length);
      },
      onStatus: (connected, warning) => {
        setStreamConnected(connected);
        setStreamWarning(warning);
      }
    });
    client.connect();
    return () => {
      client.disconnect();
    };
  }, [gatewayUrl, replayMode, setCurrentTick]);

  const localFrame = useMemo<DigitalTwinSnapshot>(() => {
    const found = replayAdapter.frameAtTick(currentTick) ?? SCENARIO_FRAMES[0]!;
    if (replayMode) {
      return {
        ...found,
        sourceMode: 'ReplayArchive'
      };
    }
    return found;
  }, [currentTick, replayAdapter, replayMode]);

  const activeSnapshot =
    !replayMode && gatewayUrl.trim() && streamedSnapshot ? streamedSnapshot : localFrame;
  const source: 'gateway' | 'cache-fallback' =
    !replayMode && gatewayUrl.trim() && streamConnected && streamedSnapshot
      ? 'gateway'
      : 'cache-fallback';

  return {
    snapshot: activeSnapshot,
    source,
    warning: !replayMode && gatewayUrl.trim() ? streamWarning : undefined,
    replayAdapter,
    totalTicks: SCENARIO_FRAMES.length
  };
}
