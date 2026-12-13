import { Eye, Layers, Map, RotateCcw, Video } from 'lucide-react';
import type { CameraPreset, FloorModel, LayerVisibility } from '../../types/snapshot';

interface SceneControlsBarProps {
  readonly floors: readonly FloorModel[];
  readonly selectedFloorId: number;
  readonly cameraPreset: CameraPreset;
  readonly floorIsolationOnly: boolean;
  readonly floorPlanOpen: boolean;
  readonly layers: LayerVisibility;
  readonly onSelectFloor: (floorId: number) => void;
  readonly onSetPreset: (preset: CameraPreset) => void;
  readonly onToggleIsolation: () => void;
  readonly onToggleFloorPlan: () => void;
  readonly onToggleModelView: () => void;
  readonly onResetCamera: () => void;
  readonly onToggleLayer: (layer: keyof LayerVisibility) => void;
}

const CAMERA_PRESETS: ReadonlyArray<{ value: CameraPreset; label: string }> = [
  { value: 'Isometric', label: 'Orbit Camera (Isometric)' },
  { value: 'FreeOrbit', label: 'Orbit Camera' },
  { value: 'FreeFly', label: 'Free Fly' },
  { value: 'DroneView', label: 'Drone Camera' },
  { value: 'InteriorWalkthrough', label: 'Walkthrough Camera' },
  { value: 'RoomFocus', label: 'Inspection Camera' },
  { value: 'VehicleFollow', label: 'Vehicle Follow' },
  { value: 'AutoFollow', label: 'Responder Follow' },
  { value: 'FloorIsolation', label: 'Floor Focus' },
  { value: 'MissionFocus', label: 'Mission Follow' },
  { value: 'IncidentFocus', label: 'Incident Focus' },
  { value: 'Top', label: 'Top View' },
  { value: 'GuidedTour', label: 'Auto-Director (Story)' },
  { value: 'Perspective', label: 'Perspective' },
  { value: 'Orthographic', label: 'Orthographic' }
];

const LAYER_LABELS: ReadonlyArray<{ key: keyof LayerVisibility; label: string }> = [
  { key: 'building', label: 'Building' },
  { key: 'zones', label: 'Zones' },
  { key: 'fire', label: 'Fire' },
  { key: 'smoke', label: 'Smoke' },
  { key: 'heatMap', label: 'Heat' },
  { key: 'gas', label: 'Gas' },
  { key: 'occupants', label: 'Victims' },
  { key: 'firefighters', label: 'Crew' },
  { key: 'sensors', label: 'Sensors' },
  { key: 'routes', label: 'Routes' }
];

export function SceneControlsBar({
  floors,
  selectedFloorId,
  cameraPreset,
  floorIsolationOnly,
  floorPlanOpen,
  layers,
  onSelectFloor,
  onSetPreset,
  onToggleIsolation,
  onToggleFloorPlan,
  onToggleModelView,
  onResetCamera,
  onToggleLayer
}: SceneControlsBarProps) {
  return (
    <div className="flex flex-wrap items-center justify-between gap-2 border-b border-fv-border bg-[#0c0e12] px-3 py-1.5 text-xs">
      <div className="flex flex-wrap items-center gap-1" role="group" aria-label="Floor selection">
        <span className="mr-1 text-[11px] font-medium uppercase tracking-wider text-fv-muted">
          Floor
        </span>
        {floors.map((f) => {
          const active = f.id === selectedFloorId;
          return (
            <button
              key={f.id}
              type="button"
              onClick={() => onSelectFloor(f.id)}
              aria-pressed={active}
              className={`min-h-[26px] rounded px-2 py-0.5 font-mono text-xs tabular-nums transition-colors ${
                active
                  ? 'bg-fv-primary font-medium text-white shadow-sm'
                  : 'bg-fv-secondary/80 text-fv-muted hover:bg-fv-secondary hover:text-fv-text'
              }`}
            >
              {f.label}
            </button>
          );
        })}
        <button
          type="button"
          onClick={onToggleIsolation}
          aria-pressed={floorIsolationOnly}
          className={`min-h-[26px] rounded px-2 py-0.5 text-[11px] font-medium transition-colors ${
            floorIsolationOnly
              ? 'bg-amber-600 text-black'
              : 'bg-fv-secondary/80 text-fv-muted hover:bg-fv-secondary hover:text-fv-text'
          }`}
        >
          {floorIsolationOnly ? 'Isolated' : 'All Floors'}
        </button>
        <button
          type="button"
          onClick={onToggleFloorPlan}
          aria-pressed={floorPlanOpen}
          className={`inline-flex min-h-[26px] items-center gap-1.5 rounded px-2.5 py-0.5 text-[11px] font-medium transition-colors ${
            floorPlanOpen
              ? 'bg-fv-primary text-white'
              : 'border border-fv-border bg-fv-secondary text-fv-text hover:bg-white/10'
          }`}
        >
          <Map className="h-3 w-3 text-amber-400" aria-hidden="true" />
          2D Floor Plan
        </button>
        <button
          type="button"
          onClick={onToggleModelView}
          className="inline-flex min-h-[26px] items-center gap-1.5 rounded border border-fv-border bg-fv-secondary px-2.5 py-0.5 text-[11px] font-medium text-fv-text transition-colors hover:bg-white/10"
        >
          <Eye className="h-3 w-3 text-red-400" aria-hidden="true" />
          Model View
        </button>
      </div>

      <div className="flex flex-wrap items-center gap-1.5">
        <Video className="h-3.5 w-3.5 text-fv-muted" aria-hidden="true" />
        <label htmlFor="camera-preset-select" className="visually-hidden">
          Camera preset
        </label>
        <select
          id="camera-preset-select"
          value={cameraPreset}
          onChange={(e) => onSetPreset(e.target.value as CameraPreset)}
          className="min-h-[26px] rounded border border-fv-border bg-fv-secondary px-2 py-0.5 text-[11px] text-fv-text"
        >
          {CAMERA_PRESETS.map((p) => (
            <option key={p.value} value={p.value}>
              {p.label}
            </option>
          ))}
        </select>
        <button
          type="button"
          onClick={onResetCamera}
          className="inline-flex min-h-[26px] items-center gap-1 rounded border border-fv-border bg-fv-secondary px-2 py-0.5 text-[11px] text-fv-muted hover:text-fv-text"
        >
          <RotateCcw className="h-3 w-3" aria-hidden="true" />
          Reset
        </button>
      </div>

      <div
        className="flex flex-wrap items-center gap-1"
        role="group"
        aria-label="3D overlay layers"
      >
        <Layers className="mr-0.5 h-3.5 w-3.5 text-fv-muted" aria-hidden="true" />
        {LAYER_LABELS.map((item) => {
          const active = layers[item.key];
          return (
            <button
              key={item.key}
              type="button"
              onClick={() => onToggleLayer(item.key)}
              aria-pressed={active}
              className={`min-h-[24px] rounded px-1.5 py-0.5 text-[11px] transition-colors ${
                active
                  ? 'bg-red-950/75 text-red-100 ring-1 ring-inset ring-red-700/50'
                  : 'bg-fv-bg/70 text-fv-muted hover:text-fv-text'
              }`}
            >
              {item.label}
            </button>
          );
        })}
      </div>
    </div>
  );
}
