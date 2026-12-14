import { useRef } from 'react';
import { useFrame } from '@react-three/fiber';
import { useScenarioDirectorStore } from '../../state/useScenarioDirectorStore';
import { useUiStore } from '../../state/useUiStore';

/**
 * Drives Scenario Director chapter progression inside R3F's 60 FPS animation loop
 * with zero per-frame React re-renders. Syncs integer tick to useUiStore only on
 * whole-tick boundaries while CameraRig reads continuous chapterProgress at 60 FPS.
 */
export function ScenarioDirectorDriver() {
  const lastIntTickRef = useRef(-1);

  useFrame((_, delta) => {
    const dir = useScenarioDirectorStore.getState();
    if (!dir.playing) return;
    const continuousTick = dir.advanceFrame(Math.min(delta, 0.1));
    const floored = Math.min(39, Math.max(0, Math.floor(continuousTick)));
    if (floored !== lastIntTickRef.current) {
      lastIntTickRef.current = floored;
      useUiStore.getState().setCurrentTick(floored);
    }
  });

  return null;
}
