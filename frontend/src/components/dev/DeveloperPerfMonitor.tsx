import { memo, useEffect, useRef, useState } from 'react';
import { useFrame, useThree } from '@react-three/fiber';

export interface DeveloperPerfMetrics {
  readonly fps: number;
  readonly frameTimeMs: number;
  readonly renderTimeMs: number;
  readonly reactRenderCount: number;
  readonly memoryMb: number | null;
  readonly threeObjectCount: number;
}

interface ThreeStatsProbeProps {
  readonly enabled: boolean;
  readonly onSample: (objectCount: number, renderTimeMs: number) => void;
}

export const ThreeSceneStatsProbe = memo(function ThreeSceneStatsProbe({
  enabled,
  onSample
}: ThreeStatsProbeProps) {
  const { scene } = useThree();
  const lastReportRef = useRef(0);

  useFrame((_, delta) => {
    if (!enabled) return;
    const now = performance.now();
    if (now - lastReportRef.current < 500) return;
    lastReportRef.current = now;

    let count = 0;
    scene.traverse(() => {
      count += 1;
    });
    onSample(count, Number((delta * 1000).toFixed(2)));
  });

  return null;
});

interface DeveloperPerfMonitorProps {
  readonly fps: number;
  readonly threeObjectCount: number;
  readonly renderTimeMs: number;
  readonly reactRenderCount: number;
}

export const DeveloperPerfMonitor = memo(function DeveloperPerfMonitor({
  fps,
  threeObjectCount,
  renderTimeMs,
  reactRenderCount
}: DeveloperPerfMonitorProps) {
  const [memoryMb, setMemoryMb] = useState<number | null>(null);

  useEffect(() => {
    const sampleMemory = () => {
      const perfWithMem = performance as Performance & {
        memory?: { readonly usedJSHeapSize: number };
      };
      if (perfWithMem.memory?.usedJSHeapSize) {
        setMemoryMb(Number((perfWithMem.memory.usedJSHeapSize / (1024 * 1024)).toFixed(1)));
      }
    };
    sampleMemory();
    const id = window.setInterval(sampleMemory, 1000);
    return () => window.clearInterval(id);
  }, []);

  const isDev = Boolean((import.meta as unknown as { env?: { DEV?: boolean } }).env?.DEV);
  if (!isDev) {
    return null;
  }

  const frameTimeMs = fps > 0 ? Number((1000 / fps).toFixed(1)) : 0;

  return (
    <aside
      aria-label="Developer Performance Monitor"
      className="pointer-events-none absolute bottom-3 right-3 z-40 rounded border border-emerald-400/30 bg-[#090d14]/90 px-2.5 py-1.5 font-mono text-[10px] leading-tight text-emerald-300 shadow-lg"
    >
      <div className="font-semibold uppercase tracking-wider text-emerald-400">
        DEV PERF MONITOR
      </div>
      <div>
        FPS: {fps} | Frame: {frameTimeMs}ms | Render: {renderTimeMs}ms
      </div>
      <div>
        React Renders: {reactRenderCount} | 3D Objects: {threeObjectCount}
      </div>
      <div>Heap Est: {memoryMb !== null ? `${memoryMb} MB` : 'N/A'}</div>
    </aside>
  );
});
