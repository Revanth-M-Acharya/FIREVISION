import { useEffect } from 'react';
import { TOTAL_SCENARIO_TICKS } from './useSnapshotStream';
import { useUiStore } from '../state/useUiStore';

export function useKeyboardShortcuts(floorIds: readonly number[]) {
  useEffect(() => {
    const onKeyDown = (event: KeyboardEvent) => {
      const target = event.target as HTMLElement | null;
      if (
        target &&
        (target.tagName === 'INPUT' ||
          target.tagName === 'TEXTAREA' ||
          target.tagName === 'SELECT' ||
          target.isContentEditable)
      ) {
        return;
      }

      const ui = useUiStore.getState();
      if (event.key === 'Escape' && ui.modelViewMode) {
        ui.setModelViewMode(false);
        return;
      }
      if (event.key === ' ' && !event.shiftKey) {
        if (target?.closest('button, a, summary, [role="button"]')) {
          return;
        }
        event.preventDefault();
        ui.setPlaying(!ui.playing);
      } else if (event.key === '[') {
        ui.stepTick(-1, TOTAL_SCENARIO_TICKS - 1);
      } else if (event.key === ']') {
        ui.stepTick(1, TOTAL_SCENARIO_TICKS - 1);
      } else if (event.key.toLowerCase() === 'r' && !event.metaKey && !event.ctrlKey) {
        ui.triggerCameraReset();
      } else if (event.key.toLowerCase() === 'm' && !event.metaKey && !event.ctrlKey) {
        ui.setModelViewMode(!ui.modelViewMode);
      } else if (event.key.toLowerCase() === 'f' && !event.metaKey && !event.ctrlKey) {
        ui.setFloorPlanOpen(!ui.floorPlanOpen);
      } else if (event.key === 'ArrowUp' && event.altKey && floorIds.length > 0) {
        event.preventDefault();
        const idx = floorIds.indexOf(ui.selectedFloorId);
        const nextId = floorIds[Math.min(floorIds.length - 1, idx + 1)];
        if (nextId !== undefined) {
          ui.selectFloor(nextId);
        }
      } else if (event.key === 'ArrowDown' && event.altKey && floorIds.length > 0) {
        event.preventDefault();
        const idx = floorIds.indexOf(ui.selectedFloorId);
        const nextId = floorIds[Math.max(0, idx - 1)];
        if (nextId !== undefined) {
          ui.selectFloor(nextId);
        }
      }
    };

    window.addEventListener('keydown', onKeyDown);
    return () => window.removeEventListener('keydown', onKeyDown);
  }, [floorIds]);
}
