import { useEffect, useRef, useState } from 'react';
import {
  GripHorizontal,
  Map,
  Maximize2,
  Minimize2,
  PanelLeft,
  PanelRight,
  Pin,
  PinOff,
  Printer,
  X
} from 'lucide-react';
import type { DigitalTwinSnapshot } from '../types/snapshot';
import { TacticalFloor2DView, type Floor2DLayers } from './TacticalFloor2DView';

interface FloatingFloorPlanWindowProps {
  readonly open: boolean;
  readonly pinned: boolean;
  readonly snapshot: DigitalTwinSnapshot;
  readonly selectedFloorId: number;
  readonly selectedRoomId: number | null;
  readonly selectedMissionId: number | null;
  readonly onSelectFloor: (floorId: number) => void;
  readonly onSelectRoom: (roomId: number, floorId: number) => void;
  readonly onTogglePin: () => void;
  readonly onClose: () => void;
}

export function FloatingFloorPlanWindow({
  open,
  pinned,
  snapshot,
  selectedFloorId,
  selectedRoomId,
  selectedMissionId,
  onSelectFloor,
  onSelectRoom,
  onTogglePin,
  onClose
}: FloatingFloorPlanWindowProps) {
  const [pos, setPos] = useState({ x: 196, y: 112 });
  const [size, setSize] = useState({ width: 540, height: 410 });
  const [minimized, setMinimized] = useState(false);
  const [fullscreen, setFullscreen] = useState(false);
  const [opacity, setOpacity] = useState(0.96);
  const [dockSide, setDockSide] = useState<'free' | 'left' | 'right'>('free');
  const [layers2d, setLayers2d] = useState<Floor2DLayers>({
    heat: true,
    routes: true,
    sensors: true,
    responders: true
  });

  const moveRef = useRef<{ startX: number; startY: number; origX: number; origY: number } | null>(
    null
  );
  const resizeRef = useRef<{
    startX: number;
    startY: number;
    origW: number;
    origH: number;
  } | null>(null);

  useEffect(() => {
    if (!open || pinned) return;
    const onKeyDown = (e: KeyboardEvent) => {
      if (e.key === 'Escape') {
        onClose();
      }
    };
    window.addEventListener('keydown', onKeyDown);
    return () => window.removeEventListener('keydown', onKeyDown);
  }, [open, pinned, onClose]);

  useEffect(() => {
    const onPointerMove = (e: PointerEvent) => {
      if (moveRef.current) {
        setDockSide('free');
        const dx = e.clientX - moveRef.current.startX;
        const dy = e.clientY - moveRef.current.startY;
        const maxX = Math.max(16, window.innerWidth - 180);
        const snapX = e.clientX < 28 ? 12 : e.clientX > window.innerWidth - 28 ? maxX - 280 : null;
        setPos({
          x: snapX ?? Math.max(8, Math.min(maxX, moveRef.current.origX + dx)),
          y: Math.max(48, Math.min(window.innerHeight - 60, moveRef.current.origY + dy))
        });
      } else if (resizeRef.current) {
        const dw = e.clientX - resizeRef.current.startX;
        const dh = e.clientY - resizeRef.current.startY;
        setSize({
          width: Math.max(360, Math.min(960, resizeRef.current.origW + dw)),
          height: Math.max(270, Math.min(760, resizeRef.current.origH + dh))
        });
      }
    };
    const onPointerUp = () => {
      moveRef.current = null;
      resizeRef.current = null;
    };
    window.addEventListener('pointermove', onPointerMove);
    window.addEventListener('pointerup', onPointerUp);
    return () => {
      window.removeEventListener('pointermove', onPointerMove);
      window.removeEventListener('pointerup', onPointerUp);
    };
  }, []);

  if (!open) return null;

  const computedStyle = fullscreen
    ? { left: '16px', top: '56px', width: 'calc(100vw - 32px)', height: 'calc(100vh - 96px)' }
    : dockSide === 'left'
      ? { left: '12px', top: '64px', width: '440px', height: minimized ? '40px' : '74vh' }
      : dockSide === 'right'
        ? { right: '12px', top: '64px', width: '440px', height: minimized ? '40px' : '74vh' }
        : {
            left: `${pos.x}px`,
            top: `${pos.y}px`,
            width: `${size.width}px`,
            height: minimized ? '40px' : `${size.height}px`
          };

  return (
    <div
      role="region"
      aria-label="Floating 2D Tactical Floor Plan Window"
      style={{ ...computedStyle, opacity }}
      className="fixed z-40 flex max-w-[calc(100vw-16px)] flex-col overflow-hidden rounded-lg border border-fv-border bg-fv-panel shadow-fv-elevated transition-[height] duration-150"
    >
      {/* Draggable Titlebar */}
      <div
        onPointerDown={(e) => {
          if (fullscreen || (e.target as HTMLElement).closest('button, input')) return;
          moveRef.current = { startX: e.clientX, startY: e.clientY, origX: pos.x, origY: pos.y };
        }}
        className="flex cursor-move select-none items-center justify-between gap-2 border-b border-fv-border bg-[#0b0d11] px-3 py-1.5 text-xs"
      >
        <div className="flex items-center gap-2">
          <Map className="h-3.5 w-3.5 text-amber-500" aria-hidden="true" />
          <span className="font-semibold tracking-tight text-fv-text">2D Tactical Floor Plan</span>
          <GripHorizontal className="h-3.5 w-3.5 text-fv-muted/60" aria-hidden="true" />
        </div>
        <div className="flex items-center gap-1">
          <button
            type="button"
            onClick={() => setDockSide((s) => (s === 'left' ? 'free' : 'left'))}
            title="Dock Left"
            aria-label="Dock 2D floor plan left"
            className={`hidden min-h-[24px] items-center rounded border px-1.5 text-[11px] sm:inline-flex ${
              dockSide === 'left'
                ? 'border-amber-500/60 bg-amber-950/50 text-amber-200'
                : 'border-fv-border bg-fv-secondary text-fv-muted hover:text-fv-text'
            }`}
          >
            <PanelLeft className="h-3 w-3" aria-hidden="true" />
          </button>
          <button
            type="button"
            onClick={() => setDockSide((s) => (s === 'right' ? 'free' : 'right'))}
            title="Dock Right"
            aria-label="Dock 2D floor plan right"
            className={`hidden min-h-[24px] items-center rounded border px-1.5 text-[11px] sm:inline-flex ${
              dockSide === 'right'
                ? 'border-amber-500/60 bg-amber-950/50 text-amber-200'
                : 'border-fv-border bg-fv-secondary text-fv-muted hover:text-fv-text'
            }`}
          >
            <PanelRight className="h-3 w-3" aria-hidden="true" />
          </button>
          <button
            type="button"
            onClick={() => window.print()}
            title="Print Floor Plan"
            aria-label="Print 2D floor plan"
            className="inline-flex min-h-[24px] items-center rounded border border-fv-border bg-fv-secondary p-1 text-fv-muted hover:text-fv-text"
          >
            <Printer className="h-3 w-3" aria-hidden="true" />
          </button>
          <button
            type="button"
            onClick={onTogglePin}
            aria-pressed={pinned}
            aria-label={pinned ? 'Unpin 2D floor plan window' : 'Pin 2D floor plan window'}
            className={`inline-flex min-h-[24px] items-center gap-1 rounded px-2 text-[11px] font-medium transition-colors ${
              pinned
                ? 'bg-fv-primary text-white'
                : 'border border-fv-border bg-fv-secondary text-fv-muted hover:text-fv-text'
            }`}
          >
            {pinned ? (
              <Pin className="h-3 w-3" aria-hidden="true" />
            ) : (
              <PinOff className="h-3 w-3" aria-hidden="true" />
            )}
            <span>{pinned ? 'Pinned' : 'Pin'}</span>
          </button>
          <button
            type="button"
            onClick={() => setMinimized((m) => !m)}
            aria-label={minimized ? 'Expand 2D floor plan' : 'Minimize 2D floor plan'}
            className="inline-flex min-h-[24px] items-center rounded border border-fv-border bg-fv-secondary px-1.5 text-[11px] text-fv-muted hover:text-fv-text"
          >
            {minimized ? 'Expand' : 'Min'}
          </button>
          <button
            type="button"
            onClick={() => {
              setFullscreen((f) => !f);
              setMinimized(false);
            }}
            aria-label={fullscreen ? 'Exit fullscreen floor plan' : 'Fullscreen floor plan'}
            className="inline-flex min-h-[24px] items-center rounded border border-fv-border bg-fv-secondary p-1 text-fv-muted hover:text-fv-text"
          >
            {fullscreen ? (
              <Minimize2 className="h-3 w-3" aria-hidden="true" />
            ) : (
              <Maximize2 className="h-3 w-3" aria-hidden="true" />
            )}
          </button>
          <button
            type="button"
            onClick={onClose}
            aria-label="Close 2D floor plan window"
            className="inline-flex min-h-[24px] items-center rounded border border-fv-border bg-fv-secondary p-1 text-fv-muted hover:text-fv-text"
          >
            <X className="h-3.5 w-3.5" aria-hidden="true" />
          </button>
        </div>
      </div>

      {!minimized && (
        <>
          {/* Layer Toggles & Window Transparency Slider */}
          <div className="flex flex-wrap items-center justify-between gap-2 border-b border-fv-border bg-[#0e1015] px-3 py-1 text-[11px]">
            <div className="flex flex-wrap items-center gap-1" role="group" aria-label="2D layers">
              {(
                [
                  ['heat', 'Heat'],
                  ['routes', 'Routes'],
                  ['sensors', 'Sensors'],
                  ['responders', 'Crew']
                ] as const
              ).map(([k, label]) => {
                const active = layers2d[k];
                return (
                  <button
                    key={k}
                    type="button"
                    onClick={() => setLayers2d((prev) => ({ ...prev, [k]: !prev[k] }))}
                    aria-pressed={active}
                    className={`rounded px-1.5 py-0.5 text-[10px] font-medium transition-colors ${
                      active
                        ? 'bg-red-950/80 text-red-100 ring-1 ring-inset ring-red-700/50'
                        : 'bg-fv-secondary text-fv-muted hover:text-fv-text'
                    }`}
                  >
                    {label}
                  </button>
                );
              })}
            </div>
            <label className="flex items-center gap-1.5 text-[10px] text-fv-muted">
              Opacity
              <input
                type="range"
                min={0.55}
                max={1}
                step={0.05}
                value={opacity}
                onChange={(e) => setOpacity(Number(e.target.value))}
                aria-label="Floor plan window opacity"
                className="h-1 w-16 cursor-pointer accent-fv-primary"
              />
            </label>
          </div>

          {/* Zoomable & Pannable SVG View */}
          <div className="min-h-0 flex-1 overflow-hidden">
            <TacticalFloor2DView
              snapshot={snapshot}
              selectedFloorId={selectedFloorId}
              selectedRoomId={selectedRoomId}
              selectedMissionId={selectedMissionId}
              layers2d={layers2d}
              onSelectFloor={onSelectFloor}
              onSelectRoom={onSelectRoom}
            />
          </div>

          {/* Corner Resize Handle */}
          {!fullscreen && dockSide === 'free' && (
            <div
              role="separator"
              aria-label="Resize 2D floor plan window"
              onPointerDown={(e) => {
                e.preventDefault();
                resizeRef.current = {
                  startX: e.clientX,
                  startY: e.clientY,
                  origW: size.width,
                  origH: size.height
                };
              }}
              className="absolute bottom-0 right-0 h-4 w-4 cursor-nwse-resize"
              title="Drag to resize"
            >
              <svg viewBox="0 0 12 12" className="h-full w-full text-fv-muted/60">
                <path d="M11 3L3 11M11 7L7 11" stroke="currentColor" strokeWidth="1.2" />
              </svg>
            </div>
          )}
        </>
      )}
    </div>
  );
}
