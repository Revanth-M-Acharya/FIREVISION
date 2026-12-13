import { Link } from 'react-router-dom';
import { motion } from 'framer-motion';
import { Map } from 'lucide-react';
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
  const selectFloor = useUiStore((s) => s.selectFloor);
  const selectRoom = useUiStore((s) => s.selectRoom);
  const setFloorPlanOpen = useUiStore((s) => s.setFloorPlanOpen);
  const toggleFloorPlanOpen = useUiStore((s) => s.toggleFloorPlanOpen);
  const toggleFloorPlanPinned = useUiStore((s) => s.toggleFloorPlanPinned);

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
      <div className="grid min-h-[500px] flex-1 grid-cols-1 gap-2.5 xl:grid-cols-12">
        <div className="min-h-[460px] xl:col-span-8">
          <DigitalTwinCanvas snapshot={snapshot} />
        </div>

        <div className="min-h-[360px] xl:col-span-4">
          <MissionWorkspacePanel snapshot={snapshot} operatorRole="Incident Commander" />
        </div>
      </div>

      {/* Draggable / Resizable / Pinnable Floating 2D Floor Layout */}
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

      {/* Compact Lower Telemetry Bar */}
      <div className="grid grid-cols-1 gap-2.5 md:grid-cols-3">
        <section
          aria-label="Building State Summary"
          className="rounded-lg border border-fv-border bg-fv-panel px-3.5 py-2.5 text-xs"
        >
          <h2 className="text-[11px] font-semibold uppercase tracking-wider text-fv-muted">
            Building & Hazard State
          </h2>
          <dl className="mt-1.5 grid grid-cols-2 gap-1 text-[11px] tabular-nums">
            <dt className="text-fv-muted">Active Fires</dt>
            <dd className="font-mono font-medium text-red-400">{snapshot.fires.length}</dd>
            <dt className="text-fv-muted">Affected Floors</dt>
            <dd className="font-mono text-fv-text">
              {affectedFloors.size} / {snapshot.building.floors.length}
            </dd>
            <dt className="text-fv-muted">Sensor Faults</dt>
            <dd className="font-mono text-amber-400">{conflictingSensors.length} nodes</dd>
            <dt className="text-fv-muted">Victims Tracked</dt>
            <dd className="font-mono text-fv-text">{snapshot.occupants.length}</dd>
          </dl>
        </section>

        <section
          aria-label="Responder Crew Status"
          className="rounded-lg border border-fv-border bg-fv-panel px-3.5 py-2.5 text-xs"
        >
          <h2 className="text-[11px] font-semibold uppercase tracking-wider text-fv-muted">
            Responder SCBA & State
          </h2>
          <ul className="mt-1.5 space-y-1 text-[11px] tabular-nums">
            {snapshot.firefighters.map((ff) => (
              <li key={ff.id} className="flex items-center justify-between gap-2">
                <span className="inline-flex items-center gap-1.5 font-mono text-fv-text">
                  <span
                    className="h-2 w-2 rounded-full"
                    style={{ backgroundColor: firefighterStateColor(ff.state) }}
                    aria-hidden="true"
                  />
                  {ff.callsign}
                </span>
                <span className="text-fv-muted">{ff.state}</span>
                <span className="font-mono text-emerald-400">
                  {ff.scbaPressureBar} bar / {formatDurationSeconds(ff.scbaRemainingS)}
                </span>
              </li>
            ))}
          </ul>
        </section>

        <section
          aria-label="Recent Incident Events"
          className="rounded-lg border border-fv-border bg-fv-panel px-3.5 py-2.5 text-xs"
        >
          <div className="flex items-center justify-between">
            <h2 className="text-[11px] font-semibold uppercase tracking-wider text-fv-muted">
              Event Stream
            </h2>
            <Link to="/blackbox" className="text-[11px] text-amber-400 hover:underline">
              Inspect in Black Box →
            </Link>
          </div>
          <ul className="mt-1.5 space-y-1 text-[11px]">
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
