import { Layers, RotateCcw, Video } from 'lucide-react';
import type { CameraPreset, FloorModel, LayerVisibility } from '../../types/snapshot';

interface SceneControlsBarProps {
  readonly floors: readonly FloorModel[];
  readonly selectedFloorId: number;
  readonly cameraPreset: CameraPreset;
  readonly floorIsolationOnly: boolean;
  readonly layers: LayerVisibility;
  readonly onSelectFloor: (floorId: number) => void;
  readonly onSetPreset: (preset: CameraPreset) => void;
  readonly onToggleIsolation: () => void;
  readonly onResetCamera: () => void;
  readonly onToggleLayer: (layer: keyof LayerVisibility) => void;
}

const CAMERA_PRESETS: readonly CameraPreset[] = [
  'Isometric',
  'Top',
  'Perspective',
  'Orthographic',
  'FreeOrbit',
  'AutoFollow',
  'FloorIsolation',
  'RoomFocus'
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
  layers,
  onSelectFloor,
  onSetPreset,
  onToggleIsolation,
  onResetCamera,
  onToggleLayer
}: SceneControlsBarProps) {
  return (
    <div className="flex flex-wrap items-center justify-between gap-2 border-b border-fv-border bg-fv-panel px-3 py-2 text-xs">
      <div
        className="flex flex-wrap items-center gap-1.5"
        role="group"
        aria-label="Floor selection"
      >
        <span className="font-semibold uppercase tracking-wider text-fv-muted">Floor:</span>
        {floors.map((f) => {
          const active = f.id === selectedFloorId;
          return (
            <button
              key={f.id}
              type="button"
              onClick={() => onSelectFloor(f.id)}
              aria-pressed={active}
              className={`min-h-[28px] rounded px-2 py-1 font-mono text-xs transition-colors ${
                active
                  ? 'bg-fv-primary text-white'
                  : 'border border-fv-border bg-fv-secondary text-fv-text hover:border-fv-primary'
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
          className={`min-h-[28px] rounded px-2 py-1 text-xs ${
            floorIsolationOnly
              ? 'bg-fv-warning font-semibold text-black'
              : 'border border-fv-border bg-fv-secondary text-fv-muted hover:text-fv-text'
          }`}
        >
          {floorIsolationOnly ? 'Isolated' : 'All Floors'}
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
          className="min-h-[28px] rounded border border-fv-border bg-fv-secondary px-2 py-1 text-xs text-fv-text"
        >
          {CAMERA_PRESETS.map((p) => (
            <option key={p} value={p}>
              {p}
            </option>
          ))}
        </select>
        <button
          type="button"
          onClick={onResetCamera}
          className="inline-flex min-h-[28px] items-center gap-1 rounded border border-fv-border bg-fv-secondary px-2 py-1 text-xs text-fv-text hover:border-fv-primary"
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
              className={`min-h-[26px] rounded px-1.5 py-0.5 text-[11px] ${
                active
                  ? 'border border-fv-primary/60 bg-fv-primary/20 text-fv-text'
                  : 'border border-fv-border bg-fv-bg text-fv-muted'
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
