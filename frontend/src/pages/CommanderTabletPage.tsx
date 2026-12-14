import { useMemo, useState } from 'react';
import { motion } from 'framer-motion';
import { AlertTriangle, CheckCircle2, Map, Pin, Radio, ShieldAlert, Users } from 'lucide-react';
import { FloatingFloorPlanWindow } from '../components/FloatingFloorPlanWindow';
import { TacticalFloor2DView } from '../components/TacticalFloor2DView';
import {
  CommandButton,
  MetricCard,
  Panel,
  PanelHeader,
  ProgressBar,
  TimelineRow
} from '../components/ui';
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
  const selectedFirefighterId = useUiStore((s) => s.selectedFirefighterId);
  const selectFloor = useUiStore((s) => s.selectFloor);
  const selectRoom = useUiStore((s) => s.selectRoom);
  const selectFirefighter = useUiStore((s) => s.selectFirefighter);

  const [floorModalOpen, setFloorModalOpen] = useState(false);
  const [floorPinned, setFloorPinned] = useState(true);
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
    <motion.div
      initial={{ opacity: 0.92, y: 4 }}
      animate={{ opacity: 1, y: 0 }}
      transition={{ duration: 0.16, ease: 'easeOut' }}
      aria-label="Commander Tablet Console"
      className="mx-auto flex max-w-6xl flex-col gap-3 text-xs text-fv-text"
    >
      {/* Top Status Strip */}
      <Panel className="grid grid-cols-2 gap-2.5 p-3 sm:grid-cols-5">
        <MetricCard label="Mission Status" value={qnx.missionState.currentMode} tone="success" />
        <MetricCard label="Threat Level" value={qnx.missionState.threatLevel} tone="danger" />
        <MetricCard
          label="People Remaining"
          value={`${peopleRemaining} (${trappedCount} Trapped)`}
          tone="accent"
        />
        <MetricCard label="Responder Status" value={`${snapshot.firefighters.length} Active`} />
        <div className="fv-subcard col-span-2 px-2.5 py-2 sm:col-span-1">
          <div className="text-[10px] uppercase tracking-wider text-fv-muted">
            Current Objective
          </div>
          <div className="mt-1 line-clamp-2 text-[11px] font-semibold text-fv-text">
            {chapter.leftOverlay.objective}
          </div>
        </div>
      </Panel>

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

        <Panel className="p-3.5">
          <PanelHeader title="Pinned Team Locations & SCBA" className="mb-2" />
          <ul className="space-y-2 text-[11px]">
            {snapshot.firefighters.map((ff) => {
              const scbaPct = Math.max(
                0,
                Math.min(100, Math.round((ff.scbaPressureBar / 300) * 100))
              );
              const isSelected = selectedFirefighterId === ff.id;
              return (
                <li key={ff.id}>
                  <button
                    type="button"
                    onClick={() => {
                      selectFirefighter(ff.id);
                      selectFloor(ff.floorId);
                    }}
                    aria-pressed={isSelected}
                    className={`fv-subcard w-full space-y-1 px-2.5 py-1.5 text-left transition-colors ${
                      isSelected ? 'border-amber-500/70 bg-amber-950/20' : 'hover:border-white/15'
                    }`}
                  >
                    <div className="flex items-center justify-between font-mono">
                      <span className="font-semibold text-fv-text">{ff.callsign}</span>
                      <span className="text-[10px] text-fv-muted">
                        F{ff.floorId} • {ff.state} • {ff.scbaPressureBar}b
                      </span>
                    </div>
                    <ProgressBar
                      valuePct={scbaPct}
                      tone={scbaPct > 55 ? 'success' : scbaPct > 30 ? 'warning' : 'danger'}
                      ariaLabel={`${ff.callsign} SCBA ${scbaPct}%`}
                    />
                  </button>
                </li>
              );
            })}
          </ul>
        </Panel>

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

      {/* Pinned Tactical Floor Layout */}
      <Panel ariaLabel="Pinned Floor Layout" className="p-3.5">
        <PanelHeader
          title={`Pinned Floor Layout — Floor ${selectedFloorId}`}
          icon={<Pin className="h-3.5 w-3.5 text-amber-400" aria-hidden="true" />}
          right={
            <div className="flex items-center gap-1">
              {snapshot.building.floors.map((fl) => (
                <button
                  key={fl.id}
                  type="button"
                  onClick={() => selectFloor(fl.id)}
                  aria-pressed={selectedFloorId === fl.id}
                  className={`rounded border px-1.5 py-0.5 font-mono text-[10px] transition-colors ${
                    selectedFloorId === fl.id
                      ? 'border-amber-500/70 bg-amber-950/40 text-amber-200'
                      : 'border-fv-border text-fv-muted hover:text-fv-text'
                  }`}
                >
                  {fl.label}
                </button>
              ))}
              <button
                type="button"
                onClick={() => setFloorPinned((v) => !v)}
                className="ml-1 rounded border border-fv-border px-2 py-0.5 font-mono text-[10px] text-fv-muted hover:text-fv-text"
              >
                {floorPinned ? 'Collapse' : 'Pin Floor'}
              </button>
            </div>
          }
          className="mb-2.5"
        />
        {floorPinned && (
          <div className="h-[240px] overflow-hidden rounded border border-fv-border bg-[#07090d]">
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
        )}
      </Panel>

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

        <Panel className="p-3.5">
          <PanelHeader title="Emergency Timeline" className="mb-2" />
          <div className="grid grid-cols-2 gap-1.5">
            {qnx.timeline.map((t) => (
              <TimelineRow
                key={t.timestamp}
                timestamp={t.timestamp}
                label={t.label}
                reached={t.reached}
              />
            ))}
          </div>
        </Panel>
      </div>

      {/* Large Tactile Tablet Action Buttons */}
      <Panel ariaLabel="Commander Actions" className="p-3.5">
        <div className="mb-2 flex items-center justify-between text-[11px]">
          <span className="fv-type-section">Tactical Command Actions</span>
          <span className="inline-flex items-center gap-1.5 font-mono text-emerald-300">
            <CheckCircle2 className="h-3.5 w-3.5" aria-hidden="true" />
            {lastCmdAck}
          </span>
        </div>
        <div className="grid grid-cols-2 gap-2.5 sm:grid-cols-5">
          <CommandButton
            tone="success"
            onClick={() => setLastCmdAck(`Acknowledged QNX advisory at tick ${snapshot.tick}`)}
          >
            ACKNOWLEDGE
          </CommandButton>
          <CommandButton
            tone="warning"
            onClick={() => setLastCmdAck(`Authorized QNX execution plan at tick ${snapshot.tick}`)}
          >
            AUTHORIZE
          </CommandButton>
          <CommandButton
            tone="danger"
            icon={<AlertTriangle className="h-3.5 w-3.5" aria-hidden="true" />}
            onClick={() =>
              setLastCmdAck(`Manual Commander Override logged at tick ${snapshot.tick}`)
            }
          >
            OVERRIDE
          </CommandButton>
          <CommandButton
            tone="secondary"
            onClick={() => setLastCmdAck('Telemetry refresh requested from QNX Core')}
          >
            REQUEST UPDATE
          </CommandButton>
          <CommandButton
            tone="info"
            icon={<Map className="h-3.5 w-3.5" aria-hidden="true" />}
            onClick={() => setFloorModalOpen((v) => !v)}
            className="col-span-2 sm:col-span-1"
          >
            VIEW FLOOR
          </CommandButton>
        </div>
      </Panel>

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
    </motion.div>
  );
}
