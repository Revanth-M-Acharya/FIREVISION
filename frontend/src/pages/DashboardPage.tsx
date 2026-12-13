import { Link } from 'react-router-dom';
import { motion } from 'framer-motion';
import { AlertTriangle, Flame, Map, Radio, Users } from 'lucide-react';
import { FloatingFloorPlanWindow } from '../components/FloatingFloorPlanWindow';
import { useUiStore } from '../state/useUiStore';
import { DigitalTwinCanvas } from '../three/scene/DigitalTwinCanvas';
import type { DigitalTwinSnapshot } from '../types/snapshot';
import { firefighterStateColor } from '../utils/colorScale';
import { formatDurationSeconds } from '../utils/formatters';
import { MissionWorkspacePanel } from '../widgets/MissionWorkspacePanel';

interface DashboardPageProps {
  readonly snapshot: DigitalTwinSnapshot;
}

export default function DashboardPage({ snapshot }: DashboardPageProps) {
  const selectedFloorId = useUiStore((s) => s.selectedFloorId);
  const selectedRoomId = useUiStore((s) => s.selectedRoomId);
  const selectedMissionId = useUiStore((s) => s.selectedMissionId);
  const floorPlanOpen = useUiStore((s) => s.floorPlanOpen);
  const floorPlanPinned = useUiStore((s) => s.floorPlanPinned);
  const modelViewMode = useUiStore((s) => s.modelViewMode);
  const selectFloor = useUiStore((s) => s.selectFloor);
  const selectRoom = useUiStore((s) => s.selectRoom);
  const setFloorPlanOpen = useUiStore((s) => s.setFloorPlanOpen);
  const toggleFloorPlanOpen = useUiStore((s) => s.toggleFloorPlanOpen);
  const toggleFloorPlanPinned = useUiStore((s) => s.toggleFloorPlanPinned);

  if (modelViewMode) {
    return <DigitalTwinCanvas snapshot={snapshot} />;
  }

  const conflictingSensors = snapshot.sensors.filter(
    (s) => s.health === 'Conflicting' || s.health === 'Degraded' || s.health === 'Offline'
  );
  const affectedFloors = new Set(snapshot.fires.map((f) => f.floorId));

  return (
    <motion.div
      initial={{ opacity: 0.94 }}
      animate={{ opacity: 1 }}
      transition={{ duration: 0.14 }}
      className="flex h-full flex-col gap-2.5"
    >
      <div className="flex flex-wrap items-center justify-between gap-2 px-0.5">
        <div className="flex items-center gap-3">
          <h1 className="text-xs font-semibold uppercase tracking-widest text-fv-text">
            Command Center — Digital Twin & Tactical Mission Control
          </h1>
          <button
            type="button"
            onClick={toggleFloorPlanOpen}
            aria-pressed={floorPlanOpen}
            className={`inline-flex min-h-[26px] items-center gap-1.5 rounded px-2.5 py-0.5 text-[11px] font-medium transition-colors ${
              floorPlanOpen
                ? 'bg-fv-primary text-white'
                : 'border border-fv-border bg-fv-secondary text-fv-text hover:bg-white/10'
            }`}
          >
            <Map className="h-3 w-3 text-amber-400" aria-hidden="true" />
            {floorPlanOpen ? 'Hide 2D Floor Layout' : 'Open 2D Floor Layout'}
          </button>
        </div>
        <span className="font-mono text-[11px] text-fv-muted">
          [Space] Play/Pause • [ / ] Step • R Reset • Alt+Arrows Floor
        </span>
      </div>

      {/* Primary Hero Workspace Grid: ~68% 3D Digital Twin + 32% Mission Control */}
      <div className="grid min-h-[540px] flex-1 grid-cols-1 gap-2.5 xl:grid-cols-12">
        <div className="min-h-[500px] xl:col-span-8">
          <DigitalTwinCanvas snapshot={snapshot} />
        </div>

        <div className="min-h-[380px] xl:col-span-4">
          <MissionWorkspacePanel snapshot={snapshot} operatorRole="Incident Commander" />
        </div>
      </div>

      {/* Draggable / Resizable / Dockable / Pinnable Floating 2D Floor Layout */}
      <FloatingFloorPlanWindow
        open={floorPlanOpen}
        pinned={floorPlanPinned}
        snapshot={snapshot}
        selectedFloorId={selectedFloorId}
        selectedRoomId={selectedRoomId}
        selectedMissionId={selectedMissionId}
        onSelectFloor={selectFloor}
        onSelectRoom={(roomId, floorId) => {
          selectFloor(floorId);
          selectRoom(roomId);
        }}
        onTogglePin={toggleFloorPlanPinned}
        onClose={() => setFloorPlanOpen(false)}
      />

      {/* Asymmetric Command Status Telemetry Bar */}
      <div className="grid grid-cols-1 gap-2.5 md:grid-cols-12">
        <section
          aria-label="Building State Summary"
          className="rounded-lg border border-fv-border bg-fv-panel px-4 py-3 text-xs shadow-fv-elevated md:col-span-4"
        >
          <div className="flex items-center justify-between">
            <h2 className="text-[11px] font-semibold uppercase tracking-widest text-fv-muted">
              Facility Hazard Posture
            </h2>
            <Flame className="h-3.5 w-3.5 text-red-500" aria-hidden="true" />
          </div>
          <div className="mt-2.5 grid grid-cols-4 gap-2 tabular-nums">
            <div>
              <div className="font-mono text-lg font-semibold leading-none text-red-400">
                {snapshot.fires.length}
              </div>
              <div className="mt-1 text-[10px] uppercase tracking-wide text-fv-muted">Fires</div>
            </div>
            <div>
              <div className="font-mono text-lg font-semibold leading-none text-fv-text">
                {affectedFloors.size}
                <span className="text-xs text-fv-muted">/{snapshot.building.floors.length}</span>
              </div>
              <div className="mt-1 text-[10px] uppercase tracking-wide text-fv-muted">Floors</div>
            </div>
            <div>
              <div className="font-mono text-lg font-semibold leading-none text-amber-400">
                {conflictingSensors.length}
              </div>
              <div className="mt-1 flex items-center gap-0.5 text-[10px] uppercase tracking-wide text-fv-muted">
                <AlertTriangle className="h-2.5 w-2.5 text-amber-500" aria-hidden="true" />
                Faults
              </div>
            </div>
            <div>
              <div className="font-mono text-lg font-semibold leading-none text-fv-text">
                {snapshot.occupants.length}
              </div>
              <div className="mt-1 flex items-center gap-0.5 text-[10px] uppercase tracking-wide text-fv-muted">
                <Users className="h-2.5 w-2.5 text-fv-muted" aria-hidden="true" />
                Victims
              </div>
            </div>
          </div>
        </section>

        <section
          aria-label="Responder Crew Status"
          className="rounded-lg border border-fv-border bg-fv-panel px-4 py-3 text-xs shadow-fv-elevated md:col-span-5"
        >
          <div className="flex items-center justify-between">
            <h2 className="text-[11px] font-semibold uppercase tracking-widest text-fv-muted">
              Responder SCBA & State
            </h2>
            <span className="font-mono text-[10px] tabular-nums text-fv-muted">
              {snapshot.firefighters.length} active units
            </span>
          </div>
          <ul className="mt-2 space-y-1.5 text-[11px] tabular-nums">
            {snapshot.firefighters.map((ff) => {
              const barPct = Math.max(
                0,
                Math.min(100, Math.round((ff.scbaPressureBar / 300) * 100))
              );
              const barColor =
                barPct > 55 ? 'bg-emerald-500' : barPct > 30 ? 'bg-amber-500' : 'bg-red-500';
              return (
                <li key={ff.id} className="grid grid-cols-12 items-center gap-2">
                  <span className="col-span-4 inline-flex items-center gap-1.5 font-mono text-fv-text">
                    <span
                      className="h-2 w-2 shrink-0 rounded-full"
                      style={{ backgroundColor: firefighterStateColor(ff.state) }}
                      aria-hidden="true"
                    />
                    <span className="truncate">{ff.callsign}</span>
                  </span>
                  <span className="col-span-2 truncate text-[10px] text-fv-muted">{ff.state}</span>
                  <div
                    className="col-span-3 h-1.5 overflow-hidden rounded-full bg-fv-bg"
                    aria-label={`SCBA ${barPct}%`}
                  >
                    <div className={`h-full ${barColor}`} style={{ width: `${barPct}%` }} />
                  </div>
                  <span className="col-span-3 text-right font-mono text-[10px] text-fv-text">
                    {ff.scbaPressureBar}b / {formatDurationSeconds(ff.scbaRemainingS)}
                  </span>
                </li>
              );
            })}
          </ul>
        </section>

        <section
          aria-label="Recent Incident Events"
          className="rounded-lg border border-fv-border bg-fv-panel px-4 py-3 text-xs shadow-fv-elevated md:col-span-3"
        >
          <div className="flex items-center justify-between">
            <h2 className="flex items-center gap-1.5 text-[11px] font-semibold uppercase tracking-widest text-fv-muted">
              <Radio className="h-3 w-3 text-amber-400" aria-hidden="true" />
              Event Stream
            </h2>
            <Link to="/blackbox" className="text-[11px] text-amber-400 hover:underline">
              Black Box →
            </Link>
          </div>
          <ul className="mt-2 space-y-1.5 text-[11px]">
            {snapshot.timeline.slice(-3).map((ev) => (
              <li key={ev.sequence} className="truncate text-fv-muted">
                <span className="font-mono text-fv-text">[T{ev.tick}]</span> {ev.summary}
              </li>
            ))}
          </ul>
        </section>
      </div>
    </motion.div>
  );
}
