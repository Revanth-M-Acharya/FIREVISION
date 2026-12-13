import { useEffect, useRef, useState } from 'react';
import { GripHorizontal, Map, Pin, PinOff, X } from 'lucide-react';
import type { DigitalTwinSnapshot } from '../types/snapshot';
import { TacticalFloor2DView } from './TacticalFloor2DView';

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
  const [pos, setPos] = useState({ x: 24, y: 72 });
  const [size, setSize] = useState({ width: 520, height: 390 });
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
        const dx = e.clientX - moveRef.current.startX;
        const dy = e.clientY - moveRef.current.startY;
        setPos({
          x: Math.max(8, moveRef.current.origX + dx),
          y: Math.max(48, moveRef.current.origY + dy)
        });
      } else if (resizeRef.current) {
        const dw = e.clientX - resizeRef.current.startX;
        const dh = e.clientY - resizeRef.current.startY;
        setSize({
          width: Math.max(340, Math.min(860, resizeRef.current.origW + dw)),
          height: Math.max(260, Math.min(680, resizeRef.current.origH + dh))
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

  return (
    <div
      role="region"
      aria-label="Floating 2D Tactical Floor Plan Window"
      style={{
        left: `${pos.x}px`,
        top: `${pos.y}px`,
        width: `${size.width}px`,
        height: `${size.height}px`
      }}
      className="fixed z-40 flex max-w-[calc(100vw-16px)] flex-col overflow-hidden rounded-lg border border-fv-border bg-fv-panel shadow-fv-elevated"
    >
      {/* Draggable tactical header */}
      <div
        onPointerDown={(e) => {
          if ((e.target as HTMLElement).closest('button')) return;
          moveRef.current = { startX: e.clientX, startY: e.clientY, origX: pos.x, origY: pos.y };
        }}
        className="flex cursor-move select-none items-center justify-between border-b border-fv-border bg-[#0c0e12] px-3 py-2 text-xs"
      >
        <div className="flex items-center gap-2">
          <Map className="h-3.5 w-3.5 text-amber-500" aria-hidden="true" />
          <span className="font-semibold tracking-tight text-fv-text">2D Tactical Floor Plan</span>
          <GripHorizontal className="h-3.5 w-3.5 text-fv-muted/60" aria-hidden="true" />
        </div>
        <div className="flex items-center gap-1">
          <button
            type="button"
            onClick={onTogglePin}
            aria-pressed={pinned}
            aria-label={pinned ? 'Unpin 2D floor plan window' : 'Pin 2D floor plan window'}
            title={pinned ? 'Pinned (Esc disabled)' : 'Pin floating window'}
            className={`inline-flex min-h-[26px] items-center gap-1 rounded px-2 text-[11px] font-medium transition-colors ${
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
            onClick={onClose}
            aria-label="Close 2D floor plan window"
            className="inline-flex min-h-[26px] items-center rounded border border-fv-border bg-fv-secondary p-1 text-fv-muted hover:text-fv-text"
          >
            <X className="h-3.5 w-3.5" aria-hidden="true" />
          </button>
        </div>
      </div>

      {/* Zoomable + pannable SVG floor view */}
      <div className="min-h-0 flex-1 overflow-hidden">
        <TacticalFloor2DView
          snapshot={snapshot}
          selectedFloorId={selectedFloorId}
          selectedRoomId={selectedRoomId}
          selectedMissionId={selectedMissionId}
          onSelectFloor={onSelectFloor}
          onSelectRoom={onSelectRoom}
        />
      </div>

      {/* Bottom-right corner resize grip */}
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
    </div>
  );
}
