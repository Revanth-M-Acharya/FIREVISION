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
      <div className="pointer-events-auto flex flex-wrap items-center gap-2.5 rounded-md border border-white/[0.08] bg-[#0a0c10]/85 px-2.5 py-1.5 text-fv-muted backdrop-blur-md">
        <span className="font-semibold text-fv-text">Legend</span>
        <span className="inline-flex items-center gap-1">
          <span className="h-2 w-2 rounded-full bg-[#2E8B57]" aria-hidden="true" /> Safe
        </span>
        <span className="inline-flex items-center gap-1">
          <span className="h-2 w-2 rounded-full bg-[#F59E0B]" aria-hidden="true" /> Caution / RIT
        </span>
        <span className="inline-flex items-center gap-1">
          <span className="h-2 w-2 rounded-full bg-[#DC2626]" aria-hidden="true" /> Critical /
          Blocked
        </span>
        <span className="inline-flex items-center gap-1">
          <span className="h-2 w-2 rounded-full bg-[#2563EB]" aria-hidden="true" /> Mission Nav
        </span>
        <button
          type="button"
          onClick={onToggleAnimation}
          className="ml-1 rounded border border-fv-border bg-fv-secondary px-2 py-0.5 text-[11px] text-fv-text hover:bg-white/10"
        >
          {animationPaused ? 'Resume FX' : 'Pause FX'}
        </button>
      </div>

      <div className="flex items-center gap-2 rounded-md border border-white/[0.08] bg-[#0a0c10]/85 px-2.5 py-1.5 font-mono tabular-nums text-fv-muted backdrop-blur-md">
        <span>BSM v{snapshot.versions.bsmVersion}</span>
        <span className="text-white/20">•</span>
        <span>Tick {snapshot.tick}</span>
        {developerMode && (
          <>
            <span className="text-white/20">•</span>
            <span className="text-emerald-400">{fps} FPS</span>
            <span className="text-white/20">•</span>
            <span>Plan {snapshot.metrics.missionGenerationMs.toFixed(2)}ms</span>
          </>
        )}
      </div>
    </div>
  );
}
