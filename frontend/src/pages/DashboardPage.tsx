import { useMemo } from 'react';
import { Link } from 'react-router-dom';
import { motion } from 'framer-motion';
import { AlertTriangle, Flame, Map, Radio, ShieldAlert, Users } from 'lucide-react';
import { FloatingFloorPlanWindow } from '../components/FloatingFloorPlanWindow';
import { MetricCard, PanelHeader, ProgressBar, StatusBadge } from '../components/ui';
import { getScenarioById } from '../director/ScenarioCatalog';
import { computeCommandCenterActivationState } from '../simulation/CommandCenterActivationEngine';
import { useScenarioDirectorStore } from '../state/useScenarioDirectorStore';
import { useUiStore } from '../state/useUiStore';
import { DigitalTwinCanvas } from '../three/scene/DigitalTwinCanvas';
import type { DigitalTwinSnapshot } from '../types/snapshot';
import { firefighterStateColor } from '../utils/colorScale';
import { formatDurationSeconds } from '../utils/formatters';
import { MissionWorkspacePanel } from '../widgets/MissionWorkspacePanel';
import { QnxOrchestrationCorePanel } from '../widgets/QnxOrchestrationCorePanel';
import { ScenarioDirectorBar } from '../widgets/ScenarioDirectorBar';
import { StoryNarratorBox } from '../widgets/StoryNarratorBox';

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
  const activation = useMemo(() => computeCommandCenterActivationState(snapshot), [snapshot]);
  const scenarioId = useScenarioDirectorStore((s) => s.scenarioId);
  const directorMode = useScenarioDirectorStore((s) => s.directorMode);
  const isPresentation = directorMode === 'presentation';
  const chapterIndex = useScenarioDirectorStore((s) => s.chapterIndex);
  const chapterProgress = useScenarioDirectorStore((s) => s.chapterProgress);
  const scenario = getScenarioById(scenarioId);
  const currentChapter = scenario.chapters[chapterIndex] ?? scenario.chapters[0]!;

  if (modelViewMode) {
    return <DigitalTwinCanvas snapshot={snapshot} />;
  }

  const conflictingSensors = snapshot.sensors.filter(
    (s) => s.health === 'Conflicting' || s.health === 'Degraded' || s.health === 'Offline'
  );
  const affectedFloors = new Set(snapshot.fires.map((f) => f.floorId));
  const postureTone =
    activation.posture === 'QnxAuthoritative' || activation.posture === 'Emergency'
      ? 'danger'
      : activation.posture === 'Alert'
        ? 'warning'
        : 'success';

  return (
    <motion.div
      initial={{ opacity: 0.94 }}
      animate={{ opacity: 1 }}
      transition={{ duration: 0.14 }}
      className="flex min-h-full flex-col gap-4"
    >
      <div className="flex flex-wrap items-center justify-between gap-2">
        <div className="flex items-center gap-3">
          <h1 className="text-xs font-semibold uppercase tracking-widest text-fv-text/90">
            Command Center — Digital Twin & Tactical Mission Control
          </h1>
          <button
            type="button"
            onClick={toggleFloorPlanOpen}
            aria-pressed={floorPlanOpen}
            className={`fv-btn min-h-[26px] text-[11px] ${
              floorPlanOpen ? 'fv-btn-primary' : 'fv-btn-secondary'
            }`}
          >
            <Map className="h-3 w-3 text-amber-400" aria-hidden="true" />
            {floorPlanOpen ? 'Hide 2D Floor Layout' : 'Open 2D Floor Layout'}
          </button>
        </div>
        <span className="fv-type-telemetry text-[10px] text-fv-muted">
          Ch {String(currentChapter.index).padStart(2, '0')}/10 •{' '}
          {Math.round(((chapterIndex + chapterProgress) / scenario.chapters.length) * 100)}%
        </span>
      </div>

      {/* Command Center Activation & Subsystem Health Banner */}
      <section
        aria-label="Command Center Activation Status"
        className={`flex flex-wrap items-center justify-between gap-2 rounded-md border px-4 py-2 text-[11px] transition-colors ${
          activation.posture === 'QnxAuthoritative' || activation.posture === 'Emergency'
            ? 'border-red-700/60 bg-red-950/35 text-red-100'
            : activation.posture === 'Alert'
              ? 'border-amber-600/50 bg-amber-950/25 text-amber-100'
              : 'border-fv-border bg-fv-panel text-fv-text'
        }`}
      >
        <div className="flex min-w-0 items-center gap-2">
          <ShieldAlert className="h-3.5 w-3.5 shrink-0 text-fv-danger" aria-hidden="true" />
          <StatusBadge tone={postureTone} label={activation.posture} />
          <span className="truncate font-semibold tracking-wide">{activation.bannerTitle}</span>
        </div>
        <div className="flex flex-wrap items-center gap-2 font-mono tabular-nums">
          <span>AI {activation.aiConfidencePct}%</span>
          <span className="text-white/20">•</span>
          <span>
            HRR {activation.totalHeatReleaseKw} kW (+{activation.fireGrowthPct}%)
          </span>
          <span className="hidden text-white/20 lg:inline">•</span>
          <span className="hidden lg:inline">
            {activation.activeMissionsCount} Missions / {activation.pendingDecisionsCount} Decisions
          </span>
          <div className="hidden items-center gap-1 2xl:flex">
            {activation.subsystemHealth.map((sub) => (
              <span
                key={sub.name}
                className={`rounded border px-1.5 py-0.5 text-[10px] ${
                  sub.status === 'Degraded'
                    ? 'border-amber-600/60 bg-amber-950/40 text-amber-200'
                    : sub.status === 'Authoritative'
                      ? 'border-red-600/60 bg-red-950/50 text-red-200'
                      : 'border-fv-border bg-fv-secondary/70 text-fv-muted'
                }`}
              >
                {sub.name}: {sub.status}
              </span>
            ))}
          </div>
        </div>
      </section>

      {/* Primary Hero Workspace Grid: Presentation Mode gives full 12-col focus to Digital Twin & Captions */}
      <div className="grid min-h-[580px] grid-cols-1 gap-4 lg:grid-cols-12">
        <div
          className={`flex min-h-[580px] min-w-0 flex-col gap-2 ${
            isPresentation ? 'lg:col-span-12' : 'lg:col-span-7 xl:col-span-8'
          }`}
        >
          <div className="min-h-[520px] flex-1 lg:min-h-[580px]">
            <DigitalTwinCanvas snapshot={snapshot} />
          </div>

          {/* Centered Hollywood Documentary Subtitles */}
          <StoryNarratorBox />

          {/* Single Authoritative Story Director Transport */}
          <ScenarioDirectorBar />
        </div>

        {/* Dedicated Right Column: hidden during Presentation Mode for distraction-free judge focus */}
        {!isPresentation && (
          <div className="flex min-h-[480px] min-w-0 flex-col gap-4 opacity-95 transition-opacity duration-200 hover:opacity-100 lg:col-span-5 lg:max-h-[780px] lg:overflow-y-auto lg:pr-1 xl:col-span-4">
            <MissionWorkspacePanel snapshot={snapshot} operatorRole="Incident Commander" />
            <QnxOrchestrationCorePanel snapshot={snapshot} />
            <section aria-label="Recent Incident Events" className="fv-card shrink-0 p-4 text-xs">
              <PanelHeader
                title="Event Stream"
                icon={<Radio className="h-3 w-3 text-amber-400" aria-hidden="true" />}
                right={
                  <Link to="/blackbox" className="text-[11px] text-amber-400 hover:underline">
                    Black Box →
                  </Link>
                }
              />
              <ul className="mt-2.5 space-y-1.5 text-[11px]">
                {activation.liveComms.slice(-4).map((ev) => (
                  <li key={ev.id} className="truncate text-fv-muted">
                    <span className="font-mono text-fv-text">
                      [T{ev.tick} {ev.sender}]
                    </span>{' '}
                    {ev.message}
                  </li>
                ))}
              </ul>
            </section>
          </div>
        )}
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
      <div className="grid grid-cols-1 gap-4 md:grid-cols-12">
        <section aria-label="Building State Summary" className="fv-card p-4 text-xs md:col-span-5">
          <PanelHeader
            title="Facility Hazard Posture"
            right={<Flame className="h-3.5 w-3.5 text-red-500" aria-hidden="true" />}
          />
          <div className="mt-2.5 grid grid-cols-4 gap-2">
            <MetricCard label="Fires" value={snapshot.fires.length} tone="danger" />
            <MetricCard
              label="Floors"
              value={affectedFloors.size}
              unit={`/${snapshot.building.floors.length}`}
            />
            <MetricCard
              label="Faults"
              value={conflictingSensors.length}
              tone="warning"
              icon={<AlertTriangle className="h-2.5 w-2.5 text-amber-500" aria-hidden="true" />}
            />
            <MetricCard
              label="Victims"
              value={snapshot.occupants.length}
              icon={<Users className="h-2.5 w-2.5 text-fv-muted" aria-hidden="true" />}
            />
          </div>
        </section>

        <section
          aria-label="Responder Crew Status"
          className="fv-card px-4 py-3 text-xs md:col-span-7"
        >
          <div className="flex items-center justify-between">
            <h2 className="fv-card-header">Responder SCBA &amp; State</h2>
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
              const barTone = barPct > 55 ? 'success' : barPct > 30 ? 'warning' : 'danger';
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
                  <ProgressBar
                    valuePct={barPct}
                    tone={barTone}
                    ariaLabel={`SCBA ${barPct}%`}
                    className="col-span-3"
                  />
                  <span className="col-span-3 text-right font-mono text-[10px] text-fv-text">
                    {ff.scbaPressureBar}b / {formatDurationSeconds(ff.scbaRemainingS)}
                  </span>
                </li>
              );
            })}
          </ul>
        </section>
      </div>
    </motion.div>
  );
}
