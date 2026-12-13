import { useEffect, useMemo } from 'react';
import { useQuery } from '@tanstack/react-query';
import { FastApiSnapshotAdapter } from '../services/FastApiSnapshotAdapter';
import { generateScenarioArchive } from '../services/MockSnapshotProvider';
import { ReplayAdapter } from '../services/ReplayAdapter';
import { SnapshotCache } from '../services/SnapshotCache';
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

  const replayAdapter = useMemo(() => new ReplayAdapter(SCENARIO_FRAMES), []);
  const gatewayAdapter = useMemo(
    () => new FastApiSnapshotAdapter(gatewayUrl, sharedCache),
    [gatewayUrl]
  );

  useEffect(() => {
    if (!playing) {
      return undefined;
    }
    const intervalMs = Math.max(150, Math.round(1000 / Math.max(0.25, playbackRate)));
    const timer = globalThis.setInterval(() => {
      const next = (useUiStore.getState().currentTick + 1) % SCENARIO_FRAMES.length;
      setCurrentTick(next);
    }, intervalMs);
    return () => globalThis.clearInterval(timer);
  }, [playing, playbackRate, setCurrentTick]);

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

  const query = useQuery({
    queryKey: ['firevision-snapshot', gatewayUrl, currentTick, replayMode],
    queryFn: async () => {
      if (replayMode || !gatewayUrl.trim()) {
        return { snapshot: localFrame, source: 'cache-fallback' as const };
      }
      return gatewayAdapter.fetchLatest(localFrame);
    },
    initialData: { snapshot: localFrame, source: 'cache-fallback' as const },
    staleTime: 400
  });

  return {
    snapshot: query.data.snapshot,
    source: query.data.source,
    warning: query.data.warning,
    replayAdapter,
    totalTicks: SCENARIO_FRAMES.length
  };
}
