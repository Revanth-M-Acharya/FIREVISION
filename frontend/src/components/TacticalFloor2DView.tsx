import { useMemo, useState } from 'react';
import { RotateCcw, ZoomIn, ZoomOut } from 'lucide-react';
import type { DigitalTwinSnapshot } from '../types/snapshot';
import {
  firefighterStateColor,
  routeKindColor,
  sensorHealthColor,
  victimBucketColor
} from '../utils/colorScale';

interface TacticalFloor2DViewProps {
  readonly snapshot: DigitalTwinSnapshot;
  readonly selectedFloorId: number;
  readonly selectedRoomId: number | null;
  readonly selectedMissionId: number | null;
  readonly onSelectFloor: (floorId: number) => void;
  readonly onSelectRoom: (roomId: number, floorId: number) => void;
}

export function TacticalFloor2DView({
  snapshot,
  selectedFloorId,
  selectedRoomId,
  selectedMissionId,
  onSelectFloor,
  onSelectRoom
}: TacticalFloor2DViewProps) {
  const [zoom, setZoom] = useState(1);

  const activeFloor = useMemo(
    () =>
      snapshot.building.floors.find((f) => f.id === selectedFloorId) ??
      snapshot.building.floors[0]!,
    [snapshot.building.floors, selectedFloorId]
  );

  const floorRooms = useMemo(
    () => snapshot.building.rooms.filter((r) => r.floorId === activeFloor.id),
    [snapshot.building.rooms, activeFloor.id]
  );

  const floorHeat = useMemo(
    () => snapshot.heatCells.filter((h) => h.floorId === activeFloor.id),
    [snapshot.heatCells, activeFloor.id]
  );

  const floorRoutes = useMemo(
    () => snapshot.routes.filter((r) => r.floorId === activeFloor.id),
    [snapshot.routes, activeFloor.id]
  );

  const floorOccupants = useMemo(
    () => snapshot.occupants.filter((o) => o.floorId === activeFloor.id),
    [snapshot.occupants, activeFloor.id]
  );

  const floorFirefighters = useMemo(
    () => snapshot.firefighters.filter((f) => f.floorId === activeFloor.id),
    [snapshot.firefighters, activeFloor.id]
  );

  const floorSensors = useMemo(
    () => snapshot.sensors.filter((s) => s.floorId === activeFloor.id),
    [snapshot.sensors, activeFloor.id]
  );

  const vw = Math.max(48, activeFloor.footprint.widthM) / zoom;
  const vh = Math.max(32, activeFloor.footprint.heightM) / zoom;

  return (
    <section
      aria-label="Synchronized 2D Tactical Floor Plan"
      className="flex h-full min-h-[260px] flex-col overflow-hidden rounded border border-fv-border bg-fv-panel"
    >
      <div className="flex flex-wrap items-center justify-between gap-2 border-b border-fv-border px-3 py-2 text-xs">
        <div className="flex items-center gap-2">
          <h2 className="font-semibold text-fv-text">
            2D Tactical Floor {activeFloor.label} ({activeFloor.kind})
          </h2>
          <span className="font-mono text-[11px] text-fv-muted">{floorRooms.length} rooms</span>
        </div>
        <div className="flex items-center gap-1">
          {snapshot.building.floors.map((fl) => (
            <button
              key={fl.id}
              type="button"
              onClick={() => onSelectFloor(fl.id)}
              aria-pressed={fl.id === activeFloor.id}
              className={`min-h-[26px] rounded px-1.5 font-mono text-[11px] ${
                fl.id === activeFloor.id
                  ? 'bg-fv-primary text-white'
                  : 'border border-fv-border bg-fv-secondary text-fv-muted'
              }`}
            >
              {fl.label}
            </button>
          ))}
          <button
            type="button"
            onClick={() => setZoom((z) => Math.min(2.2, Number((z + 0.25).toFixed(2))))}
            aria-label="Zoom in 2D floor view"
            className="ml-1 inline-flex min-h-[26px] items-center rounded border border-fv-border bg-fv-secondary p-1 text-fv-text"
          >
            <ZoomIn className="h-3.5 w-3.5" aria-hidden="true" />
          </button>
          <button
            type="button"
            onClick={() => setZoom((z) => Math.max(0.8, Number((z - 0.25).toFixed(2))))}
            aria-label="Zoom out 2D floor view"
            className="inline-flex min-h-[26px] items-center rounded border border-fv-border bg-fv-secondary p-1 text-fv-text"
          >
            <ZoomOut className="h-3.5 w-3.5" aria-hidden="true" />
          </button>
          <button
            type="button"
            onClick={() => setZoom(1)}
            aria-label="Reset 2D zoom"
            className="inline-flex min-h-[26px] items-center rounded border border-fv-border bg-fv-secondary p-1 text-fv-text"
          >
            <RotateCcw className="h-3.5 w-3.5" aria-hidden="true" />
          </button>
        </div>
      </div>

      <div className="flex-1 bg-[#0b1017] p-2">
        <svg
          role="img"
          aria-label={`Top-down tactical plan for floor ${activeFloor.label}`}
          viewBox={`-2 -2 ${vw + 4} ${vh + 4}`}
          className="h-full w-full"
        >
          <rect
            x={activeFloor.footprint.x}
            y={activeFloor.footprint.y}
            width={activeFloor.footprint.widthM}
            height={activeFloor.footprint.heightM}
            fill="#121822"
            stroke="#2f3b4d"
            strokeWidth={0.25}
          />

          {/* Translucent Heat Maps preserving geometry below */}
          {floorHeat.map((h) => (
            <rect
              key={`h-${h.id}`}
              x={h.center.x - h.widthM / 2}
              y={h.center.z - h.depthM / 2}
              width={h.widthM}
              height={h.depthM}
              fill={h.normalizedHeat > 0.65 ? '#E53935' : '#FFB300'}
              fillOpacity={0.18 + h.normalizedHeat * 0.28}
            />
          ))}

          {/* Rooms */}
          {floorRooms.map((room) => {
            const pts = room.boundary.map((p) => `${p.x},${p.y}`).join(' ');
            const cx =
              room.boundary.reduce((s, p) => s + p.x, 0) / Math.max(1, room.boundary.length);
            const cy =
              room.boundary.reduce((s, p) => s + p.y, 0) / Math.max(1, room.boundary.length);
            const isSelected = room.id === selectedRoomId;
            return (
              <g
                key={room.id}
                className="cursor-pointer"
                onClick={() => onSelectRoom(room.id, room.floorId)}
              >
                <polygon
                  points={pts}
                  fill={isSelected ? 'rgba(25,118,210,0.22)' : 'rgba(27,34,44,0.65)'}
                  stroke={isSelected ? '#64b5f6' : '#55657b'}
                  strokeWidth={isSelected ? 0.38 : 0.2}
                />
                <text
                  x={cx}
                  y={cy}
                  textAnchor="middle"
                  fill="#dbe2ea"
                  fontSize="1.2"
                  fontFamily="Inter, sans-serif"
                >
                  {room.label}
                </text>
              </g>
            );
          })}

          {/* Routes */}
          {floorRoutes.map((route) => {
            const pts = route.waypoints.map((p) => `${p.x},${p.z}`).join(' ');
            const highlighted = selectedMissionId !== null && route.missionId === selectedMissionId;
            return (
              <polyline
                key={`r-${route.id}`}
                points={pts}
                fill="none"
                stroke={routeKindColor(route.kind)}
                strokeWidth={highlighted ? 0.55 : 0.32}
                strokeDasharray={route.kind === 'Blocked' ? '0.8 0.5' : undefined}
              />
            );
          })}

          {/* Exits */}
          {snapshot.building.exits
            .filter((e) => e.floorId === activeFloor.id)
            .map((ex) => (
              <rect
                key={`ex-${ex.id}`}
                x={ex.position.x - 1.2}
                y={ex.position.z - 0.5}
                width={2.4}
                height={1.0}
                fill={ex.blocked ? '#E53935' : '#43A047'}
              />
            ))}

          {/* Sensors */}
          {floorSensors.map((s) => (
            <circle
              key={`s-${s.id}`}
              cx={s.position.x}
              cy={s.position.z}
              r={0.55}
              fill={sensorHealthColor(s.health)}
              stroke="#0B0F14"
              strokeWidth={0.15}
            />
          ))}

          {/* Occupants */}
          {floorOccupants.map((o) => (
            <circle
              key={`o-${o.id}`}
              cx={o.position.x}
              cy={o.position.z}
              r={0.75}
              fill={victimBucketColor(o.bucket)}
              stroke="#ffffff"
              strokeWidth={o.trapped ? 0.25 : 0.12}
            />
          ))}

          {/* Firefighters */}
          {floorFirefighters.map((ff) => (
            <g key={`ff-${ff.id}`} transform={`translate(${ff.position.x}, ${ff.position.z})`}>
              <polygon
                points="0,-1 0.9,0.7 -0.9,0.7"
                fill={firefighterStateColor(ff.state)}
                stroke="#ffffff"
                strokeWidth={0.18}
              />
            </g>
          ))}
        </svg>
      </div>
    </section>
  );
}
