import type { DigitalTwinSnapshot } from '../../types/snapshot';

interface ViewportOverlayProps {
  readonly snapshot: DigitalTwinSnapshot;
  readonly developerMode: boolean;
  readonly fps: number;
  readonly animationPaused: boolean;
  readonly onToggleAnimation: () => void;
}

export function ViewportOverlay({
  snapshot,
  developerMode,
  fps,
  animationPaused,
  onToggleAnimation
}: ViewportOverlayProps) {
  return (
    <div className="pointer-events-none absolute inset-x-3 bottom-3 flex flex-wrap items-end justify-between gap-2 text-[11px]">
      <div className="pointer-events-auto flex flex-wrap items-center gap-2 rounded border border-fv-border bg-fv-bg/90 px-2.5 py-1.5 text-fv-muted">
        <span className="font-semibold text-fv-text">Legend:</span>
        <span className="inline-flex items-center gap-1">
          <span className="h-2 w-2 rounded-full bg-[#43A047]" aria-hidden="true" /> Safe Route
        </span>
        <span className="inline-flex items-center gap-1">
          <span className="h-2 w-2 rounded-full bg-[#FFB300]" aria-hidden="true" /> Caution / RIT
        </span>
        <span className="inline-flex items-center gap-1">
          <span className="h-2 w-2 rounded-full bg-[#E53935]" aria-hidden="true" /> Blocked / Attack
          / Trapped
        </span>
        <span className="inline-flex items-center gap-1">
          <span className="h-2 w-2 rounded-full bg-[#1976D2]" aria-hidden="true" /> Mission / SAR
        </span>
        <button
          type="button"
          onClick={onToggleAnimation}
          className="ml-2 rounded border border-fv-border bg-fv-secondary px-2 py-0.5 text-[11px] text-fv-text hover:border-fv-primary"
        >
          {animationPaused ? 'Resume Effects' : 'Pause Effects'}
        </button>
      </div>

      <div className="flex items-center gap-2 rounded border border-fv-border bg-fv-bg/90 px-2.5 py-1.5 font-mono text-fv-muted">
        <span>BSM v{snapshot.versions.bsmVersion}</span>
        <span>•</span>
        <span>Tick {snapshot.tick}</span>
        {developerMode && (
          <>
            <span>•</span>
            <span className="text-fv-success">{fps} FPS</span>
            <span>•</span>
            <span>Plan {snapshot.metrics.missionGenerationMs.toFixed(2)}ms</span>
          </>
        )}
      </div>
    </div>
  );
}
