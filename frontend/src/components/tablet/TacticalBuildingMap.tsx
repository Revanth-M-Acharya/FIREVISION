import { useEffect, useMemo, useRef, useState } from 'react';
import { RotateCcw, Send, ZoomIn, ZoomOut } from 'lucide-react';
import type { IssueCommandInput } from '../../state/useCommanderDecisionStore';
import type { DigitalTwinSnapshot, FloorModel } from '../../types/snapshot';
import type { CommandActionType, TeamAvailabilityInfo } from './decisions/decisionTypes';
import type { TeamUnitId } from './tabletTeamModels';
import type { TacticalEntity, TacticalEntityKind, TacticalSeverity } from './tabletTypes';

interface TacticalBuildingMapProps {
  readonly snapshot: DigitalTwinSnapshot;
  readonly activeFloor: FloorModel;
  readonly entitiesOnFloor: readonly TacticalEntity[];
  readonly selectedRoomId: number | null;
  readonly resetNonce: number;
  readonly missionElapsedS: number;
  readonly selectedMapTeam: TeamUnitId;
  readonly teamAvailability: Readonly<Record<TeamUnitId, TeamAvailabilityInfo>>;
  readonly onSelectMapTeam: (team: TeamUnitId) => void;
  readonly onIssueCommand: (input: IssueCommandInput) => void;
  readonly onSelectRoom: (roomId: number, floorId: number) => void;
  readonly onSelectFirefighter?: (ffId: number) => void;
}

const ENTITY_GLYPH: Readonly<Record<TacticalEntityKind, { code: string; color: string }>> = {
  Room: { code: 'RM', color: '#9ca3af' },
  Corridor: { code: 'CR', color: '#9ca3af' },
  Door: { code: 'DR', color: '#d97706' },
  Stair: { code: 'ST', color: '#3b82f6' },
  Elevator: { code: 'EL', color: '#60a5fa' },
  Exit: { code: 'EX', color: '#22c55e' },
  Fire: { code: 'FR', color: '#ef4444' },
  Smoke: { code: 'SM', color: '#9ca3af' },
  Gas: { code: 'GS', color: '#eab308' },
  Medical: { code: 'MD', color: '#ef4444' },
  Firefighter: { code: 'FF', color: '#3b82f6' },
  HazMat: { code: 'HZ', color: '#f59e0b' },
  Security: { code: 'SC', color: '#d1d5db' },
  Civilian: { code: 'CV', color: '#f3f4f6' },
  Police: { code: 'PD', color: '#3b82f6' },
  EMS: { code: 'EM', color: '#22c55e' },
  Sensor: { code: 'SN', color: '#22c55e' },
  Valve: { code: 'VL', color: '#f59e0b' },
  HVAC: { code: 'HV', color: '#60a5fa' },
  Camera: { code: 'CM', color: '#93c5fd' },
  Extinguisher: { code: 'FE', color: '#ef4444' },
  Hydrant: { code: 'HY', color: '#ef4444' },
  Sprinkler: { code: 'SP', color: '#3b82f6' },
  RadioTower: { code: 'RT', color: '#22c55e' }
};

function severityHex(severity: TacticalSeverity, fallback: string): string {
  if (severity === 'critical') return '#ef4444';
  if (severity === 'caution') return '#f59e0b';
  if (severity === 'info') return '#3b82f6';
  return fallback;
}

type OverlayId =
  | 'teams'
  | 'hazards'
  | 'fire'
  | 'smoke'
  | 'gas'
  | 'medical'
  | 'cameras'
  | 'sensors'
  | 'exits'
  | 'safeZones';

const OVERLAY_OPTIONS: readonly { id: OverlayId; label: string }[] = [
  { id: 'teams', label: 'Show Teams' },
  { id: 'hazards', label: 'Show Hazards' },
  { id: 'fire', label: 'Show Fire' },
  { id: 'smoke', label: 'Show Smoke' },
  { id: 'gas', label: 'Show Gas' },
  { id: 'medical', label: 'Show Medical' },
  { id: 'cameras', label: 'Show Cameras' },
  { id: 'sensors', label: 'Show Sensors' },
  { id: 'exits', label: 'Show Exits' },
  { id: 'safeZones', label: 'Show Safe Zones' }
];

function isEntityVisibleForOverlays(
  kind: TacticalEntityKind,
  overlays: Record<OverlayId, boolean>
): boolean {
  if (kind === 'Firefighter' || kind === 'HazMat' || kind === 'Police' || kind === 'Security') {
    return overlays.teams;
  }
  if (kind === 'Fire') return overlays.hazards && overlays.fire;
  if (kind === 'Smoke') return overlays.hazards && overlays.smoke;
  if (kind === 'Gas') return overlays.hazards && overlays.gas;
  if (kind === 'Medical' || kind === 'EMS') return overlays.medical;
  if (kind === 'Camera') return overlays.cameras;
  if (kind === 'Sensor') return overlays.sensors;
  if (kind === 'Exit') return overlays.exits;
  return true;
}

export function TacticalBuildingMap({
  snapshot,
  activeFloor,
  entitiesOnFloor,
  selectedRoomId,
  resetNonce,
  missionElapsedS,
  selectedMapTeam,
  teamAvailability,
  onSelectMapTeam,
  onIssueCommand,
  onSelectRoom,
  onSelectFirefighter
}: TacticalBuildingMapProps) {
  const [zoom, setZoom] = useState(1);
  const [pan, setPan] = useState({ x: 0, y: 0 });
  const [selectedId, setSelectedId] = useState<string | null>(null);
  const [hoveredId, setHoveredId] = useState<string | null>(null);
  const [overlays, setOverlays] = useState<Record<OverlayId, boolean>>({
    teams: true,
    hazards: true,
    fire: true,
    smoke: true,
    gas: true,
    medical: true,
    cameras: true,
    sensors: true,
    exits: true,
    safeZones: true
  });
  const dragRef = useRef<{ startX: number; startY: number; origX: number; origY: number } | null>(
    null
  );

  useEffect(() => {
    setZoom(1);
    setPan({ x: 0, y: 0 });
    setSelectedId(null);
    setHoveredId(null);
  }, [resetNonce]);

  const floorRooms = useMemo(
    () => snapshot.building.rooms.filter((r) => r.floorId === activeFloor.id),
    [snapshot.building.rooms, activeFloor.id]
  );

  const floorCorridors = useMemo(
    () => snapshot.building.corridors.filter((c) => c.floorId === activeFloor.id),
    [snapshot.building.corridors, activeFloor.id]
  );

  const safeZonesOnFloor = useMemo(
    () =>
      snapshot.building.zones.filter((z) => z.floorId === activeFloor.id && z.hazardScore < 0.35),
    [snapshot.building.zones, activeFloor.id]
  );

  const entityMap = useMemo(
    () => new Map(entitiesOnFloor.map((e) => [e.id, e])),
    [entitiesOnFloor]
  );

  const iconEntities = useMemo(
    () =>
      entitiesOnFloor.filter(
        (e) =>
          e.kind !== 'Room' && e.kind !== 'Corridor' && isEntityVisibleForOverlays(e.kind, overlays)
      ),
    [entitiesOnFloor, overlays]
  );

  const activeSelection =
    (selectedId ? entityMap.get(selectedId) : null) ??
    (selectedRoomId ? entityMap.get(`room-${selectedRoomId}`) : null) ??
    null;
  const hoveredEntity = hoveredId ? (entityMap.get(hoveredId) ?? null) : null;
  const readoutEntity = hoveredEntity ?? activeSelection;

  const vw = Math.max(56, activeFloor.footprint.widthM) / zoom;
  const vh = Math.max(36, activeFloor.footprint.heightM) / zoom;
  const vbX = activeFloor.footprint.x - 3 + pan.x;
  const vbY = activeFloor.footprint.y - 3 + pan.y;

  const handleSelectEntity = (ent: TacticalEntity) => {
    setSelectedId(ent.id);
    if (ent.kind === 'Room' && ent.roomId !== undefined) {
      onSelectRoom(ent.roomId, ent.floorId);
    } else if (ent.kind === 'Firefighter' && onSelectFirefighter) {
      const numericId = Number(ent.id.replace('ff-', ''));
      if (Number.isFinite(numericId)) onSelectFirefighter(numericId);
    }
  };

  return (
    <section
      aria-label="Interactive Tactical Building Map"
      className="flex min-h-[340px] flex-1 flex-col bg-[#0c0e12]"
    >
      {/* CAD Toolbar & Overlay Filters */}
      <div className="flex flex-col gap-1 border-b border-[#2b313d] bg-[#111318] px-3 py-1.5 text-[10px]">
        <div className="flex items-center justify-between gap-2">
          <div className="flex items-center gap-1.5">
            <span className="font-semibold uppercase tracking-wider text-gray-200">
              Tactical CAD — Floor {activeFloor.label}
            </span>
            <span className="font-mono text-gray-400">({entitiesOnFloor.length} objects)</span>
          </div>
          <div className="flex items-center gap-1">
            <button
              type="button"
              onClick={() => setZoom((z) => Math.min(2.8, Number((z + 0.25).toFixed(2))))}
              aria-label="Zoom in tactical map"
              className="rounded-sm border border-[#2b313d] bg-[#161920] p-1 text-gray-200 hover:border-gray-400"
            >
              <ZoomIn className="h-3 w-3" aria-hidden="true" />
            </button>
            <button
              type="button"
              onClick={() => setZoom((z) => Math.max(0.75, Number((z - 0.25).toFixed(2))))}
              aria-label="Zoom out tactical map"
              className="rounded-sm border border-[#2b313d] bg-[#161920] p-1 text-gray-200 hover:border-gray-400"
            >
              <ZoomOut className="h-3 w-3" aria-hidden="true" />
            </button>
            <button
              type="button"
              onClick={() => {
                setZoom(1);
                setPan({ x: 0, y: 0 });
              }}
              aria-label="Reset tactical map view"
              className="rounded-sm border border-[#2b313d] bg-[#161920] p-1 text-gray-200 hover:border-gray-400"
            >
              <RotateCcw className="h-3 w-3" aria-hidden="true" />
            </button>
          </div>
        </div>

        {/* All 10 Read-Only Tactical Overlay Toggles */}
        <div className="flex flex-wrap items-center gap-1">
          {OVERLAY_OPTIONS.map((opt) => {
            const on = overlays[opt.id];
            return (
              <button
                key={opt.id}
                type="button"
                onClick={() => setOverlays((prev) => ({ ...prev, [opt.id]: !prev[opt.id] }))}
                aria-pressed={on}
                className={`rounded-sm border px-1.5 py-0.2 font-mono text-[8.5px] transition-colors ${
                  on
                    ? 'border-blue-500/80 bg-blue-950/60 text-blue-200'
                    : 'border-[#2b313d] bg-[#161920] text-gray-500'
                }`}
              >
                {opt.label}
              </button>
            );
          })}
        </div>

        {/* Tactical Map Direct Command Workflow: Select Team -> Destination -> Issue Command */}
        <div className="flex flex-wrap items-center justify-between gap-1.5 border-t border-[#202530] pt-1 font-mono text-[9px]">
          <div className="flex items-center gap-1.5">
            <span className="text-gray-400">MAP CMD:</span>
            <select
              aria-label="Map Command Team"
              value={selectedMapTeam}
              onChange={(e) => onSelectMapTeam(e.target.value as TeamUnitId)}
              className="rounded-sm border border-[#2b313d] bg-[#090b0f] px-1.5 py-0.5 text-[9px] text-gray-100"
            >
              {(Object.keys(teamAvailability) as TeamUnitId[]).map((t) => (
                <option key={t} value={t}>
                  {t}
                </option>
              ))}
            </select>
            <span className="text-amber-300">
              → {activeSelection ? activeSelection.name : `Floor ${activeFloor.label}`}
            </span>
          </div>

          <div className="flex items-center gap-1">
            {(
              [
                'Dispatch Team',
                'Evacuate Floor',
                'Seal Fire Door',
                'Isolate Power'
              ] as CommandActionType[]
            ).map((cmd) => {
              const avail = teamAvailability[selectedMapTeam];
              return (
                <button
                  key={`map-cmd-${cmd}`}
                  type="button"
                  disabled={!avail.available}
                  onClick={() =>
                    onIssueCommand({
                      missionElapsedS,
                      command: cmd,
                      team: selectedMapTeam,
                      targetLabel: activeSelection
                        ? activeSelection.name
                        : `Floor ${activeFloor.label}`,
                      floorId: activeFloor.id
                    })
                  }
                  title={avail.available ? `Issue ${cmd}` : `${selectedMapTeam}: ${avail.reason}`}
                  className={`inline-flex items-center gap-1 rounded-sm border px-1.5 py-0.5 text-[8.5px] ${
                    avail.available
                      ? 'border-blue-600/80 bg-blue-950/60 text-blue-200 hover:bg-blue-900'
                      : 'cursor-not-allowed border-[#262c37] bg-[#14171f] text-gray-500 opacity-50'
                  }`}
                >
                  <Send className="h-2.5 w-2.5" aria-hidden="true" />
                  {cmd}
                </button>
              );
            })}
          </div>
        </div>
      </div>

      {/* Main Interactive SVG Map */}
      <div
        className="relative flex-1 cursor-grab overflow-hidden bg-[#08090c] p-2 active:cursor-grabbing"
        onWheel={(e) => {
          const factor = e.deltaY < 0 ? 0.12 : -0.12;
          setZoom((z) => Math.min(2.8, Math.max(0.75, Number((z + factor).toFixed(2)))));
        }}
        onPointerDown={(e) => {
          dragRef.current = { startX: e.clientX, startY: e.clientY, origX: pan.x, origY: pan.y };
        }}
        onPointerMove={(e) => {
          if (!dragRef.current) return;
          const dx = ((e.clientX - dragRef.current.startX) * vw) / 420;
          const dy = ((e.clientY - dragRef.current.startY) * vh) / 300;
          setPan({ x: dragRef.current.origX - dx, y: dragRef.current.origY - dy });
        }}
        onPointerUp={() => {
          dragRef.current = null;
        }}
        onPointerLeave={() => {
          dragRef.current = null;
          setHoveredId(null);
        }}
      >
        <svg
          role="img"
          aria-label={`Interactive tactical building schematic for floor ${activeFloor.label}`}
          viewBox={`${vbX} ${vbY} ${vw + 6} ${vh + 6}`}
          className="h-full w-full select-none"
        >
          {/* Building Slab Footprint */}
          <rect
            x={activeFloor.footprint.x}
            y={activeFloor.footprint.y}
            width={activeFloor.footprint.widthM}
            height={activeFloor.footprint.heightM}
            fill="#101319"
            stroke="#2b313d"
            strokeWidth={0.3}
          />

          {/* Safe Zones Overlay */}
          {overlays.safeZones &&
            safeZonesOnFloor.map((sz) => {
              const pts = sz.boundary.map((p) => `${p.x},${p.y}`).join(' ');
              return (
                <polygon
                  key={`safe-${sz.id}`}
                  points={pts}
                  fill="rgba(22, 163, 74, 0.12)"
                  stroke="#22c55e"
                  strokeOpacity={0.45}
                  strokeWidth={0.22}
                  strokeDasharray="1.1 0.7"
                />
              );
            })}

          {/* Selectable Rooms */}
          {floorRooms.map((room) => {
            const roomEnt = entityMap.get(`room-${room.id}`);
            const pts = room.boundary.map((p) => `${p.x},${p.y}`).join(' ');
            const cx =
              room.boundary.reduce((s, p) => s + p.x, 0) / Math.max(1, room.boundary.length);
            const cy =
              room.boundary.reduce((s, p) => s + p.y, 0) / Math.max(1, room.boundary.length);
            const isSelected =
              selectedId === `room-${room.id}` ||
              (selectedId === null && selectedRoomId === room.id);
            const isCritical = roomEnt?.severity === 'critical';
            return (
              <g
                key={`rm-${room.id}`}
                role="button"
                tabIndex={0}
                aria-label={`Room ${room.label}`}
                className="cursor-pointer"
                onClick={() => roomEnt && handleSelectEntity(roomEnt)}
                onMouseEnter={() => roomEnt && setHoveredId(roomEnt.id)}
                onMouseLeave={() => setHoveredId((h) => (h === roomEnt?.id ? null : h))}
                onKeyDown={(e) => {
                  if ((e.key === 'Enter' || e.key === ' ') && roomEnt) handleSelectEntity(roomEnt);
                }}
              >
                <polygon
                  points={pts}
                  fill={
                    isSelected
                      ? 'rgba(37, 99, 235, 0.22)'
                      : roomEnt?.status === 'Isolated'
                        ? 'rgba(217, 119, 6, 0.18)'
                        : isCritical
                          ? 'rgba(220, 38, 38, 0.16)'
                          : 'rgba(22, 25, 32, 0.9)'
                  }
                  stroke={
                    isSelected
                      ? '#3b82f6'
                      : roomEnt?.status === 'Isolated'
                        ? '#f59e0b'
                        : isCritical
                          ? '#ef4444'
                          : '#323946'
                  }
                  strokeWidth={isSelected ? 0.48 : 0.22}
                />
                <text
                  x={cx}
                  y={cy}
                  textAnchor="middle"
                  fill="#d1d5db"
                  fontSize="1.35"
                  fontFamily="Inter, sans-serif"
                >
                  {room.label}
                </text>
              </g>
            );
          })}

          {/* Selectable Corridors */}
          {floorCorridors.map((corr) => {
            const corrEnt = entityMap.get(`corridor-${corr.id}`);
            const isSelected = selectedId === `corridor-${corr.id}`;
            return (
              <g
                key={`cr-${corr.id}`}
                role="button"
                tabIndex={0}
                aria-label={`Corridor ${corr.label}`}
                className="cursor-pointer"
                onClick={() => corrEnt && handleSelectEntity(corrEnt)}
                onMouseEnter={() => corrEnt && setHoveredId(corrEnt.id)}
                onMouseLeave={() => setHoveredId((h) => (h === corrEnt?.id ? null : h))}
              >
                <line
                  x1={corr.start.x}
                  y1={corr.start.z}
                  x2={corr.end.x}
                  y2={corr.end.z}
                  stroke={isSelected ? '#3b82f6' : '#374151'}
                  strokeWidth={corr.widthM * 0.42}
                  strokeOpacity={isSelected ? 0.55 : 0.28}
                  strokeDasharray="1.2 0.8"
                />
              </g>
            );
          })}

          {/* Expanding Smoke & Gas Plume Polygons */}
          {overlays.hazards &&
            iconEntities
              .filter((e) => e.kind === 'Smoke' || e.kind === 'Gas')
              .map((haz) => {
                const rad = Math.max(3, haz.radiusM ?? 6);
                const opacity = Math.min(0.45, Math.max(0.14, (haz.intensity ?? 0.4) * 0.42));
                const isGas = haz.kind === 'Gas';
                return (
                  <ellipse
                    key={`poly-${haz.id}`}
                    cx={haz.x}
                    cy={haz.z}
                    rx={rad * 1.15}
                    ry={rad * 0.85}
                    fill={isGas ? '#eab308' : '#6b7280'}
                    fillOpacity={opacity}
                    stroke={isGas ? '#facc15' : '#9ca3af'}
                    strokeOpacity={0.35}
                    strokeWidth={0.18}
                    strokeDasharray="0.9 0.6"
                  />
                );
              })}

          {/* Interactive Human Responders & Tactical Asset Icons */}
          {iconEntities.map((ent) => {
            const glyph = ENTITY_GLYPH[ent.kind];
            const color = ent.disabled ? '#ef4444' : severityHex(ent.severity, glyph.color);
            const isSelected = selectedId === ent.id;
            const isHovered = hoveredId === ent.id;
            const fireScale =
              ent.kind === 'Fire'
                ? Math.min(1.65, Math.max(0.9, 0.85 + (ent.intensity ?? 0.5) * 0.7))
                : 1;
            return (
              <g
                key={ent.id}
                role="button"
                tabIndex={0}
                aria-label={`${ent.kind}: ${ent.name}`}
                transform={`translate(${ent.x}, ${ent.z}) scale(${fireScale})`}
                className="cursor-pointer"
                onClick={(e) => {
                  e.stopPropagation();
                  handleSelectEntity(ent);
                }}
                onMouseEnter={() => setHoveredId(ent.id)}
                onMouseLeave={() => setHoveredId((h) => (h === ent.id ? null : h))}
                onKeyDown={(e) => {
                  if (e.key === 'Enter' || e.key === ' ') handleSelectEntity(ent);
                }}
              >
                {(isSelected || isHovered) && (
                  <circle
                    r={2.4}
                    fill="none"
                    stroke={isSelected ? '#3b82f6' : '#f59e0b'}
                    strokeWidth={0.28}
                  />
                )}
                <rect
                  x={-1.5}
                  y={-1.15}
                  width={3.0}
                  height={2.3}
                  rx={0.35}
                  fill={ent.disabled ? '#1a0e10' : '#0b0d12'}
                  stroke={color}
                  strokeWidth={0.32}
                />
                {ent.disabled && (
                  <line
                    x1={-1.3}
                    y1={-0.95}
                    x2={1.3}
                    y2={0.95}
                    stroke="#ef4444"
                    strokeWidth={0.22}
                    strokeOpacity={0.7}
                  />
                )}
                <text
                  y={0.35}
                  textAnchor="middle"
                  fill={color}
                  fontSize="0.95"
                  fontWeight="700"
                  fontFamily="monospace"
                >
                  {glyph.code}
                </text>
              </g>
            );
          })}
        </svg>

        {/* Read-Only Hover / Selected Object Information Card */}
        <div
          role="status"
          aria-live="polite"
          className="pointer-events-none absolute bottom-2 left-2 right-2 rounded-sm border border-[#2b313d] bg-[#111318]/95 px-2.5 py-2 text-[10px]"
        >
          {readoutEntity ? (
            <div className="flex flex-wrap items-center justify-between gap-2">
              <div className="min-w-0">
                <div className="flex items-center gap-2">
                  <span className="rounded-sm border border-[#323946] bg-[#0c0e12] px-1 font-mono text-[9px] font-bold text-amber-400">
                    {readoutEntity.kind.toUpperCase()}
                  </span>
                  <span className="truncate font-semibold text-white">{readoutEntity.name}</span>
                  <span className="font-mono text-[9px] text-gray-400">{readoutEntity.status}</span>
                </div>
                <p className="mt-0.5 truncate text-[10px] text-gray-400">{readoutEntity.summary}</p>
              </div>
              <div className="flex flex-wrap items-center gap-2 font-mono text-[9px]">
                {readoutEntity.details.map((d) => (
                  <span
                    key={d.label}
                    className="rounded-sm border border-[#252a35] bg-[#0b0d12] px-1.5 py-0.5 text-gray-200"
                  >
                    <span className="text-gray-400">{d.label}: </span>
                    {d.value}
                  </span>
                ))}
              </div>
            </div>
          ) : (
            <div className="flex items-center justify-between font-mono text-[10px] text-gray-400">
              <span>
                Hover or click any room, corridor, door, stair, elevator, hazard, human team, or
                asset for live CAD inspection (Read-Only).
              </span>
              <span className="text-gray-500">INFO ONLY • NO ACTIONS</span>
            </div>
          )}
        </div>
      </div>
    </section>
  );
}
