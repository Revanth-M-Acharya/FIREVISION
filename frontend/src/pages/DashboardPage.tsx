import { Link } from 'react-router-dom';
import { motion } from 'framer-motion';
import { TacticalFloor2DView } from '../components/TacticalFloor2DView';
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
  const selectFloor = useUiStore((s) => s.selectFloor);
  const selectRoom = useUiStore((s) => s.selectRoom);

  const conflictingSensors = snapshot.sensors.filter(
    (s) => s.health === 'Conflicting' || s.health === 'Degraded' || s.health === 'Offline'
  );
  const affectedFloors = new Set(snapshot.fires.map((f) => f.floorId));

  return (
    <motion.div
      initial={{ opacity: 0.92 }}
      animate={{ opacity: 1 }}
      transition={{ duration: 0.15 }}
      className="flex h-full flex-col gap-3"
    >
      <div className="flex flex-wrap items-center justify-between gap-2">
        <h1 className="text-sm font-semibold uppercase tracking-wider text-fv-text">
          Command Center — Digital Twin & Tactical Mission Control
        </h1>
        <span className="font-mono text-[11px] text-fv-muted">
          Hotkeys: [Space] Play/Pause • [ / ] Step • R Reset • Alt+Arrows Floor
        </span>
      </div>

      {/* Primary Synchronized Workspace Grid */}
      <div className="grid min-h-[460px] flex-1 grid-cols-1 gap-3 xl:grid-cols-12">
        {/* Left/Center Visualization (3D Exploded Twin + 2D Synchronized Plan) */}
        <div className="grid grid-cols-1 gap-3 lg:grid-cols-12 xl:col-span-8">
          <div className="min-h-[360px] lg:col-span-7">
            <DigitalTwinCanvas snapshot={snapshot} />
          </div>
          <div className="min-h-[300px] lg:col-span-5">
            <TacticalFloor2DView
              snapshot={snapshot}
              selectedFloorId={selectedFloorId}
              selectedRoomId={selectedRoomId}
              selectedMissionId={selectedMissionId}
              onSelectFloor={selectFloor}
              onSelectRoom={(roomId, floorId) => {
                selectFloor(floorId);
                selectRoom(roomId);
              }}
            />
          </div>
        </div>

        {/* Right Mission Panel */}
        <div className="min-h-[360px] xl:col-span-4">
          <MissionWorkspacePanel snapshot={snapshot} operatorRole="Incident Commander" />
        </div>
      </div>

      {/* Lower Support Strip: Building State, Crew Telemetry, and Live Event Feed */}
      <div className="grid grid-cols-1 gap-3 md:grid-cols-3">
        <section
          aria-label="Building State Summary"
          className="rounded border border-fv-border bg-fv-panel p-3 text-xs"
        >
          <h2 className="font-semibold text-fv-text">Building & Hazard State</h2>
          <dl className="mt-2 grid grid-cols-2 gap-1 text-[11px]">
            <dt className="text-fv-muted">Active Fires:</dt>
            <dd className="font-mono text-fv-danger">{snapshot.fires.length}</dd>
            <dt className="text-fv-muted">Affected Floors:</dt>
            <dd className="font-mono">
              {affectedFloors.size} / {snapshot.building.floors.length}
            </dd>
            <dt className="text-fv-muted">Degraded/Conflicting:</dt>
            <dd className="font-mono text-fv-warning">{conflictingSensors.length} sensors</dd>
            <dt className="text-fv-muted">Victims Tracked:</dt>
            <dd className="font-mono">{snapshot.occupants.length}</dd>
          </dl>
        </section>

        <section
          aria-label="Responder Crew Status"
          className="rounded border border-fv-border bg-fv-panel p-3 text-xs"
        >
          <h2 className="font-semibold text-fv-text">Responder SCBA & State</h2>
          <ul className="mt-2 space-y-1 text-[11px]">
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
                <span className="font-mono text-fv-success">
                  {ff.scbaPressureBar} bar / {formatDurationSeconds(ff.scbaRemainingS)}
                </span>
              </li>
            ))}
          </ul>
        </section>

        <section
          aria-label="Recent Incident Events"
          className="rounded border border-fv-border bg-fv-panel p-3 text-xs"
        >
          <div className="flex items-center justify-between">
            <h2 className="font-semibold text-fv-text">Event Stream</h2>
            <Link to="/blackbox" className="text-[11px] text-fv-primary hover:underline">
              Inspect in Black Box →
            </Link>
          </div>
          <ul className="mt-2 space-y-1 text-[11px]">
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
