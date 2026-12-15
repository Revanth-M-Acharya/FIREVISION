import { useEffect, useState } from 'react';

export function useFpsMonitor(active = true): number {
  const [fps, setFps] = useState(60);

  useEffect(() => {
    if (!active) {
      return undefined;
    }
    let frames = 0;
    let last = performance.now();
    let rafId = 0;

    const tick = (now: number) => {
      frames += 1;
      const elapsed = now - last;
      if (elapsed >= 500) {
        const nextFps = Math.min(120, Math.round((frames * 1000) / elapsed));
        setFps((prev) => (Math.abs(prev - nextFps) >= 2 ? nextFps : prev));
        frames = 0;
        last = now;
      }
      rafId = window.requestAnimationFrame(tick);
    };

    rafId = window.requestAnimationFrame(tick);
    return () => window.cancelAnimationFrame(rafId);
  }, [active]);

  return fps;
}
