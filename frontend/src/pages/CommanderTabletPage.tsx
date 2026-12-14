import { useMemo, useState } from 'react';
import { AlertTriangle, CheckCircle2, Map, Radio, ShieldAlert, Users } from 'lucide-react';
import { FloatingFloorPlanWindow } from '../components/FloatingFloorPlanWindow';
import { getScenarioById } from '../director/ScenarioCatalog';
import { computeCommandCenterActivationState } from '../simulation/CommandCenterActivationEngine';
import { computeQnxOrchestrationState } from '../simulation/QnxOrchestrationEngine';
import { useScenarioDirectorStore } from '../state/useScenarioDirectorStore';
import { useUiStore } from '../state/useUiStore';
import type { DigitalTwinSnapshot } from '../types/snapshot';

interface CommanderTabletPageProps {
  readonly snapshot: DigitalTwinSnapshot;
}

export default function CommanderTabletPage({ snapshot }: CommanderTabletPageProps) {
  const scenarioId = useScenarioDirectorStore((s) => s.scenarioId);
  const chapterIndex = useScenarioDirectorStore((s) => s.chapterIndex);
  const selectedFloorId = useUiStore((s) => s.selectedFloorId);
  const selectedRoomId = useUiStore((s) => s.selectedRoomId);
  const selectedMissionId = useUiStore((s) => s.selectedMissionId);
  const selectFloor = useUiStore((s) => s.selectFloor);
  const selectRoom = useUiStore((s) => s.selectRoom);

  const [floorModalOpen, setFloorModalOpen] = useState(false);
  const [lastCmdAck, setLastCmdAck] = useState<string>('Standing by for Commander input');

  const qnx = useMemo(() => computeQnxOrchestrationState(snapshot), [snapshot]);
  const activation = useMemo(() => computeCommandCenterActivationState(snapshot), [snapshot]);
  const scenario = getScenarioById(scenarioId);
  const chapter = scenario.chapters[chapterIndex] ?? scenario.chapters[0]!;

  const trappedCount = snapshot.occupants.filter((o) => o.trapped).length;
  const peopleRemaining = snapshot.occupants.length;

  const qnxPostureVerb =
    snapshot.tick >= 29
      ? 'Rescue & Verify'
      : snapshot.tick >= 14
        ? 'Evacuate & Contain'
        : snapshot.tick >= 8
          ? 'Contain'
          : 'Hold & Monitor';

  const greenZones = snapshot.building.zones.filter((z) => z.hazardScore < 0.35);
  const yellowZones = snapshot.building.zones.filter(
    (z) => z.hazardScore >= 0.35 && z.hazardScore < 0.7
  );
  const redZones = snapshot.building.zones.filter((z) => z.hazardScore >= 0.7);
  const topMission = snapshot.missions[0];

  return (
    <div
      aria-label="Commander Tablet Console"
      className="mx-auto flex max-w-6xl flex-col gap-3 text-xs text-fv-text"
    >
      {/* Top Status Strip */}
      <section className="fv-card grid grid-cols-2 gap-3 p-3.5 sm:grid-cols-5">
        <div>
          <div className="font-mono text-[10px] uppercase tracking-wider text-fv-muted">
            Mission Status
          </div>
          <div className="mt-0.5 font-mono text-sm font-bold text-emerald-300">
            {qnx.missionState.currentMode}
          </div>
        </div>
        <div>
          <div className="font-mono text-[10px] uppercase tracking-wider text-fv-muted">
            Threat Level
          </div>
          <div className="mt-0.5 font-mono text-sm font-bold text-red-400">
            {qnx.missionState.threatLevel}
          </div>
        </div>
        <div>
          <div className="font-mono text-[10px] uppercase tracking-wider text-fv-muted">
            People Remaining
          </div>
          <div className="mt-0.5 font-mono text-sm font-bold tabular-nums text-amber-300">
            {peopleRemaining} ({trappedCount} Trapped)
          </div>
        </div>
        <div>
          <div className="font-mono text-[10px] uppercase tracking-wider text-fv-muted">
            Responder Status
          </div>
          <div className="mt-0.5 font-mono text-sm font-bold text-fv-text">
            {snapshot.firefighters.length} Active Crews
          </div>
        </div>
        <div className="col-span-2 sm:col-span-1">
          <div className="font-mono text-[10px] uppercase tracking-wider text-fv-muted">
            Current Objective
          </div>
          <div className="mt-0.5 line-clamp-2 text-[11px] font-semibold text-fv-text">
            {chapter.leftOverlay.objective}
          </div>
        </div>
      </section>

      {/* Live Building Green / Yellow / Red + QNX Recommendation */}
      <div className="grid grid-cols-1 gap-3 md:grid-cols-12">
        <section className="fv-card p-3.5 md:col-span-7">
          <h2 className="fv-card-header">Live Building Zone Status</h2>
          <div className="mt-2.5 grid grid-cols-3 gap-2 font-mono">
            <div className="rounded border border-emerald-700/60 bg-emerald-950/30 p-2.5">
              <div className="text-[10px] font-bold uppercase text-emerald-300">
                Green Safe ({greenZones.length})
              </div>
              <div className="mt-1 text-[10px] text-fv-muted">
                {greenZones.map((z) => z.name).join(', ') || 'Muster Zone A'}
              </div>
            </div>
            <div className="rounded border border-amber-700/60 bg-amber-950/30 p-2.5">
              <div className="text-[10px] font-bold uppercase text-amber-300">
                Yellow Caution ({yellowZones.length})
              </div>
              <div className="mt-1 text-[10px] text-fv-muted">
                {yellowZones.map((z) => z.name).join(', ') || '1F Spine Buffer'}
              </div>
            </div>
            <div className="rounded border border-red-700/70 bg-red-950/40 p-2.5">
              <div className="text-[10px] font-bold uppercase text-red-300">
                Red Critical ({redZones.length})
              </div>
              <div className="mt-1 text-[10px] text-fv-muted">
                {redZones.map((z) => z.name).join(', ') || 'Thermal Lab 201'}
              </div>
            </div>
          </div>
        </section>

        <section className="fv-card flex flex-col justify-between border-amber-600/50 p-3.5 md:col-span-5">
          <div>
            <div className="flex items-center justify-between">
              <h2 className="fv-card-header text-amber-300">Current QNX Recommendation</h2>
              <ShieldAlert className="h-4 w-4 text-amber-400" aria-hidden="true" />
            </div>
            <div className="mt-1.5 font-mono text-lg font-bold text-fv-text">{qnxPostureVerb}</div>
            <p className="mt-1 text-[11px] text-fv-muted">{qnx.activeDecision.decision}</p>
          </div>
          <div className="mt-2 border-t border-fv-border/60 pt-2 font-mono text-[10px]">
            <span className="text-fv-muted">Highest Priority: </span>
            <span className="font-semibold text-red-300">
              {topMission ? topMission.title : 'Extract Occupant-01 in Thermal Lab 201'}
            </span>
          </div>
        </section>
      </div>

      {/* Critical Decisions, Crew Locations, Victim Status */}
      <div className="grid grid-cols-1 gap-3 md:grid-cols-3">
        <section className="fv-card p-3.5">
          <h2 className="fv-card-header">Critical Decisions</h2>
          <div className="mt-2 space-y-1.5 text-[11px]">
            <div className="rounded border border-amber-700/50 bg-[#0b0d12] p-2">
              <div className="font-semibold text-amber-200">{qnx.activeDecision.decision}</div>
              <div className="mt-0.5 text-[10px] text-fv-muted">{qnx.activeDecision.reason}</div>
              <div className="mt-1 font-mono text-[10px] text-emerald-300">
                Confidence {qnx.activeDecision.confidencePct}% • {qnx.activeDecision.actualResult}
              </div>
            </div>
          </div>
        </section>

        <section className="fv-card p-3.5">
          <h2 className="fv-card-header">Current Crew Locations</h2>
          <ul className="mt-2 space-y-1.5 font-mono text-[11px]">
            {snapshot.firefighters.map((ff) => (
              <li
                key={ff.id}
                className="flex items-center justify-between rounded bg-[#0b0d12] px-2 py-1"
              >
                <span className="font-semibold text-fv-text">{ff.callsign}</span>
                <span className="text-fv-muted">
                  Floor {ff.floorId} • {ff.state}
                </span>
              </li>
            ))}
          </ul>
        </section>

        <section className="fv-card p-3.5">
          <div className="flex items-center justify-between">
            <h2 className="fv-card-header">Victim Status</h2>
            <Users className="h-3.5 w-3.5 text-amber-400" aria-hidden="true" />
          </div>
          <ul className="mt-2 space-y-1.5 text-[11px]">
            {snapshot.occupants.slice(0, 4).map((occ) => (
              <li
                key={occ.id}
                className="flex items-center justify-between rounded bg-[#0b0d12] px-2 py-1"
              >
                <span className="font-mono text-fv-text">{occ.label}</span>
                <span
                  className={`font-mono text-[10px] ${
                    occ.trapped ? 'text-red-300' : 'text-emerald-300'
                  }`}
                >
                  {occ.trapped ? 'TRAPPED' : occ.bucket} ({Math.round(occ.survivability * 100)}%)
                </span>
              </li>
            ))}
          </ul>
        </section>
      </div>

      {/* Next Action, Comms, Timeline */}
      <div className="grid grid-cols-1 gap-3 md:grid-cols-2">
        <section className="fv-card p-3.5">
          <div className="flex items-center justify-between">
            <h2 className="fv-card-header">Next Recommended Action &amp; Communication</h2>
            <Radio className="h-3.5 w-3.5 text-amber-400" aria-hidden="true" />
          </div>
          <p className="mt-1.5 text-xs font-semibold text-amber-200">
            {snapshot.recommendations[0]?.title ?? qnx.activeDecision.decision}
          </p>
          <ul className="mt-2 space-y-1 font-mono text-[10px] text-fv-muted">
            {activation.liveComms.slice(-3).map((c) => (
              <li key={c.id} className="truncate">
                [T{c.tick} {c.sender}] {c.message}
              </li>
            ))}
          </ul>
        </section>

        <section className="fv-card p-3.5">
          <h2 className="fv-card-header">Emergency Timeline</h2>
          <div className="mt-2 grid grid-cols-2 gap-1.5 font-mono text-[10px]">
            {qnx.timeline.map((t) => (
              <div
                key={t.timestamp}
                className={`flex items-center gap-1.5 ${t.reached ? 'text-fv-text' : 'text-fv-muted opacity-40'}`}
              >
                <span className="text-amber-300">{t.timestamp}</span>
                <span className="truncate">{t.label}</span>
              </div>
            ))}
          </div>
        </section>
      </div>

      {/* Large Tactile Tablet Action Buttons */}
      <section aria-label="Commander Actions" className="fv-card p-3.5">
        <div className="mb-2 flex items-center justify-between text-[11px]">
          <span className="font-mono uppercase tracking-wider text-fv-muted">
            Tactical Command Actions
          </span>
          <span className="inline-flex items-center gap-1.5 font-mono text-emerald-300">
            <CheckCircle2 className="h-3.5 w-3.5" aria-hidden="true" />
            {lastCmdAck}
          </span>
        </div>
        <div className="grid grid-cols-2 gap-2.5 sm:grid-cols-5">
          <button
            type="button"
            onClick={() => setLastCmdAck(`Acknowledged QNX advisory at tick ${snapshot.tick}`)}
            className="min-h-[48px] rounded-md border border-emerald-600/70 bg-emerald-950/50 px-3 py-2 font-mono text-xs font-bold tracking-wider text-emerald-200 hover:bg-emerald-900/60"
          >
            ACKNOWLEDGE
          </button>
          <button
            type="button"
            onClick={() => setLastCmdAck(`Authorized QNX execution plan at tick ${snapshot.tick}`)}
            className="min-h-[48px] rounded-md border border-amber-500/80 bg-amber-600 px-3 py-2 font-mono text-xs font-bold tracking-wider text-black hover:bg-amber-500"
          >
            AUTHORIZE
          </button>
          <button
            type="button"
            onClick={() =>
              setLastCmdAck(`Manual Commander Override logged at tick ${snapshot.tick}`)
            }
            className="min-h-[48px] rounded-md border border-red-600/70 bg-red-950/60 px-3 py-2 font-mono text-xs font-bold tracking-wider text-red-200 hover:bg-red-900/60"
          >
            <AlertTriangle className="mr-1 inline h-3.5 w-3.5" aria-hidden="true" />
            OVERRIDE
          </button>
          <button
            type="button"
            onClick={() => setLastCmdAck(`Telemetry refresh requested from QNX Core`)}
            className="min-h-[48px] rounded-md border border-fv-border bg-fv-secondary px-3 py-2 font-mono text-xs font-bold tracking-wider text-fv-text hover:border-amber-400/60"
          >
            REQUEST UPDATE
          </button>
          <button
            type="button"
            onClick={() => setFloorModalOpen((v) => !v)}
            className="col-span-2 min-h-[48px] rounded-md border border-sky-600/60 bg-sky-950/40 px-3 py-2 font-mono text-xs font-bold tracking-wider text-sky-200 hover:bg-sky-900/50 sm:col-span-1"
          >
            <Map className="mr-1 inline h-3.5 w-3.5" aria-hidden="true" />
            VIEW FLOOR
          </button>
        </div>
      </section>

      <FloatingFloorPlanWindow
        open={floorModalOpen}
        pinned={false}
        snapshot={snapshot}
        selectedFloorId={selectedFloorId}
        selectedRoomId={selectedRoomId}
        selectedMissionId={selectedMissionId}
        onSelectFloor={selectFloor}
        onSelectRoom={(roomId, floorId) => {
          selectFloor(floorId);
          selectRoom(roomId);
        }}
        onTogglePin={() => undefined}
        onClose={() => setFloorModalOpen(false)}
      />
    </div>
  );
}
