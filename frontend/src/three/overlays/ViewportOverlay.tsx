import type { FactoryOperationalMetrics } from '../../simulation/BaselineFactoryLifeEngine';
import type { DynamicBuildingFireState } from '../../simulation/DynamicBuildingFireEngine';
import type { HumanBehaviorSummary } from '../../simulation/HumanBehaviorEngine';
import type { MultiStageDetectionState } from '../../simulation/MultiStageDetectionEngine';
import type { RecoveryState } from '../../simulation/RecoveryEngine';
import type { DigitalTwinSnapshot, HoverObjectMetadata } from '../../types/snapshot';

interface ViewportOverlayProps {
  readonly snapshot: DigitalTwinSnapshot;
  readonly factoryMetrics?: FactoryOperationalMetrics;
  readonly humanSummary?: HumanBehaviorSummary;
  readonly detectionState?: MultiStageDetectionState;
  readonly dynamicBuilding?: DynamicBuildingFireState;
  readonly recovery?: RecoveryState;
  readonly developerMode: boolean;
  readonly fps: number;
  readonly animationPaused: boolean;
  readonly hoveredObject: HoverObjectMetadata | null;
  readonly onToggleAnimation: () => void;
}

export function ViewportOverlay({
  snapshot,
  factoryMetrics,
  humanSummary,
  detectionState,
  dynamicBuilding,
  recovery,
  developerMode,
  fps,
  animationPaused,
  hoveredObject,
  onToggleAnimation
}: ViewportOverlayProps) {
  return (
    <>
      {/* Cursor-following metadata readout anchored smoothly without causing scene re-renders */}
      {hoveredObject && (
        <div
          role="status"
          aria-live="polite"
          className="pointer-events-none absolute left-3 top-3 z-20 max-w-xs rounded-md border border-white/15 bg-[#0a0c10]/90 px-3 py-2 text-xs shadow-fv-elevated backdrop-blur-md transition-opacity duration-150"
        >
          <div className="text-[10px] font-semibold uppercase tracking-wider text-amber-400">
            {hoveredObject.category}
          </div>
          <div className="mt-0.5 font-semibold text-fv-text">{hoveredObject.label}</div>
          <div className="mt-0.5 font-mono text-[11px] tabular-nums text-fv-muted">
            {hoveredObject.detail}
          </div>
        </div>
      )}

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
          {recovery?.recoveryActive ? (
            <>
              <span className="text-emerald-300">
                Recovery: {recovery.stageLabel} ({recovery.recoveryProgressPct}%)
              </span>
              <span className="text-white/20">•</span>
            </>
          ) : (
            detectionState && (
              <>
                <span
                  className={
                    detectionState.qnxTakeoverActive
                      ? 'text-red-400'
                      : detectionState.alarmActive
                        ? 'text-amber-300'
                        : 'text-emerald-300'
                  }
                >
                  {detectionState.stageLabel} ({detectionState.aiConfidencePct}% AI)
                </span>
                <span className="text-white/20">•</span>
              </>
            )
          )}
          {factoryMetrics && (
            <>
              <span className="hidden text-emerald-300 xl:inline">
                {factoryMetrics.productionUnitsCompleted} units • {factoryMetrics.powerDrawKw} kW
              </span>
              <span className="hidden text-white/20 xl:inline">•</span>
              <span className="hidden 2xl:inline">
                {humanSummary?.alarmTriggered
                  ? `Muster ${humanSummary.musterHeadcount}/${humanSummary.totalPersonnel}${humanSummary.eStopConfirmed ? ' • E-Stop' : ''}`
                  : `${factoryMetrics.activePersonnelCount} staff / ${factoryMetrics.activeVehicleCount} AGVs`}
              </span>
              <span className="hidden text-white/20 2xl:inline">•</span>
            </>
          )}
          {dynamicBuilding && (
            <>
              <span className="hidden text-sky-300 2xl:inline">
                Vis {dynamicBuilding.visibilityM}m
                {dynamicBuilding.sprinklersActive ? ' • Sprinklers' : ''}
              </span>
              <span className="hidden text-white/20 2xl:inline">•</span>
            </>
          )}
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
    </>
  );
}
