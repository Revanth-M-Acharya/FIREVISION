import { useEffect, useRef } from 'react';
import { useFrame } from '@react-three/fiber';
import { getScenarioById } from '../../director/ScenarioCatalog';
import { useScenarioDirectorStore } from '../../state/useScenarioDirectorStore';
import { useUiStore } from '../../state/useUiStore';

/**
 * Drives Scenario Director chapter progression inside R3F's 60 FPS animation loop
 * with zero per-frame React re-renders. Syncs integer tick to useUiStore on
 * whole-tick boundaries and aligns floor cutaway visibility to the active chapter's
 * focusFloorId so interior fire, smoke, routes, and responders are clearly visible.
 */
export function ScenarioDirectorDriver() {
  const lastIntTickRef = useRef(-1);
  const enabled = useScenarioDirectorStore((s) => s.enabled);
  const scenarioId = useScenarioDirectorStore((s) => s.scenarioId);
  const chapterIndex = useScenarioDirectorStore((s) => s.chapterIndex);
  const resetNonce = useScenarioDirectorStore((s) => s.resetNonce);

  useEffect(() => {
    lastIntTickRef.current = -1;
  }, [scenarioId, resetNonce]);

  useEffect(() => {
    if (!enabled) return;
    const scenario = getScenarioById(scenarioId);
    const chapter = scenario.chapters[chapterIndex];
    if (!chapter) return;
    const ui = useUiStore.getState();
    if (ui.cameraPreset !== 'FreeOrbit' && ui.cameraPreset !== 'FreeFly') {
      ui.setCameraPreset('GuidedTour');
    }
    if (chapter.focusFloorId !== null) {
      ui.selectFloor(chapter.focusFloorId);
      ui.setFloorIsolationOnly(true);
    } else {
      ui.setFloorIsolationOnly(false);
      ui.selectRoom(null);
    }
  }, [enabled, scenarioId, chapterIndex]);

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
