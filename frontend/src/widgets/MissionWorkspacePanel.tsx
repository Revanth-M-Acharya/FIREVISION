import { useMemo, useState } from 'react';
import {
  createColumnHelper,
  flexRender,
  getCoreRowModel,
  getSortedRowModel,
  type SortingState,
  useReactTable
} from '@tanstack/react-table';
import { Check, Clock, GitBranch, PauseCircle, Shield } from 'lucide-react';
import { ConfirmationDialog } from '../components/ConfirmationDialog';
import { StatusBadge } from '../components/StatusBadge';
import { getScenarioById } from '../director/ScenarioCatalog';
import { computeAiDecisionTraces } from '../simulation/AiDecisionExplainEngine';
import { computeCommunicationNetworkState } from '../simulation/CommunicationNetworkEngine';
import { computeMultiStageDetectionState } from '../simulation/MultiStageDetectionEngine';
import { computeRescueOperationsState } from '../simulation/RescueOperationsEngine';
import { useScenarioDirectorStore } from '../state/useScenarioDirectorStore';
import { useUiStore } from '../state/useUiStore';
import { QnxOrchestrationCorePanel } from './QnxOrchestrationCorePanel';
import type { CommandRecommendation, DigitalTwinSnapshot, MissionItem } from '../types/snapshot';
import { priorityBadgeTone } from '../utils/colorScale';
import { formatPercent } from '../utils/formatters';

interface MissionWorkspacePanelProps {
  readonly snapshot: DigitalTwinSnapshot;
  readonly operatorRole: string;
}

const columnHelper = createColumnHelper<MissionItem>();

export function MissionWorkspacePanel({ snapshot, operatorRole }: MissionWorkspacePanelProps) {
  const rightPanelTab = useUiStore((s) => s.rightPanelTab);
  const selectedMissionId = useUiStore((s) => s.selectedMissionId);
  const replayMode = useUiStore((s) => s.replayMode);
  const advisoryActions = useUiStore((s) => s.advisoryActions);

  const setRightPanelTab = useUiStore((s) => s.setRightPanelTab);
  const directorEnabled = useScenarioDirectorStore((s) => s.enabled);
  const scenarioId = useScenarioDirectorStore((s) => s.scenarioId);
  const chapterIndex = useScenarioDirectorStore((s) => s.chapterIndex);
  const awaitingManualContinue = useScenarioDirectorStore((s) => s.awaitingManualContinue);
  const nextDirectorChapter = useScenarioDirectorStore((s) => s.nextChapter);
  const activeScenario = getScenarioById(scenarioId);
  const activeChapter = activeScenario.chapters[chapterIndex] ?? activeScenario.chapters[0];
  const selectMission = useUiStore((s) => s.selectMission);
  const selectFloor = useUiStore((s) => s.selectFloor);
  const selectRoom = useUiStore((s) => s.selectRoom);
  const recordAdvisoryDecision = useUiStore((s) => s.recordAdvisoryDecision);

  const [sorting, setSorting] = useState<SortingState>([]);
  const [pendingRec, setPendingRec] = useState<{
    rec: CommandRecommendation;
    kind: 'Approved' | 'Held' | 'Dismissed';
  } | null>(null);

  const rescueOps = useMemo(() => computeRescueOperationsState(snapshot), [snapshot]);

  const selectedMission = useMemo(
    () =>
      rescueOps.effectiveMissions.find((m) => m.id === selectedMissionId) ??
      rescueOps.effectiveMissions[0] ??
      null,
    [rescueOps.effectiveMissions, selectedMissionId]
  );

  const detectionTimeline = useMemo(
    () => computeMultiStageDetectionState(snapshot).timelineEvents,
    [snapshot]
  );

  const aiTraces = useMemo(() => computeAiDecisionTraces(snapshot), [snapshot]);
  const commNetwork = useMemo(() => computeCommunicationNetworkState(snapshot), [snapshot]);

  const combinedTimeline = useMemo(
    () =>
      [...detectionTimeline, ...commNetwork.timelineEvents, ...snapshot.timeline].sort(
        (a, b) => a.tick - b.tick
      ),
    [detectionTimeline, commNetwork.timelineEvents, snapshot.timeline]
  );

  const missionAssignment = useMemo(
    () =>
      selectedMission
        ? (snapshot.assignments.find((a) => a.missionId === selectedMission.id) ?? null)
        : null,
    [snapshot.assignments, selectedMission]
  );

  const columns = useMemo(
    () => [
      columnHelper.accessor('priority', {
        header: 'Priority',
        cell: (info) => (
          <StatusBadge tone={priorityBadgeTone(info.getValue())} label={info.getValue()} />
        )
      }),
      columnHelper.accessor('kind', {
        header: 'Kind',
        cell: (info) => <span className="font-mono text-[11px]">{info.getValue()}</span>
      }),
      columnHelper.accessor('progressRatio', {
        header: 'Progress',
        cell: (info) => {
          const pct = Math.round(info.getValue() * 100);
          const r = 8;
          const circ = 2 * Math.PI * r;
          const offset = circ * (1 - info.getValue());
          return (
            <div className="flex items-center gap-1.5 font-mono text-[11px] tabular-nums">
              <svg width="20" height="20" viewBox="0 0 20 20" aria-hidden="true">
                <circle
                  cx="10"
                  cy="10"
                  r={r}
                  fill="none"
                  stroke="rgba(255,255,255,0.1)"
                  strokeWidth="2.2"
                />
                <circle
                  cx="10"
                  cy="10"
                  r={r}
                  fill="none"
                  stroke="#B91C1C"
                  strokeWidth="2.2"
                  strokeDasharray={circ}
                  strokeDashoffset={offset}
                  transform="rotate(-90 10 10)"
                />
              </svg>
              <span>{pct}%</span>
            </div>
          );
        }
      }),
      columnHelper.accessor('assigneeCallsign', {
        header: 'Crew / ETA',
        cell: (info) => (
          <span className="inline-flex items-center rounded border border-fv-border bg-fv-secondary px-1.5 py-0.5 font-mono text-[10px]">
            {info.getValue() ?? 'Queue'}
          </span>
        )
      })
    ],
    []
  );

  const data = useMemo(() => [...rescueOps.effectiveMissions], [rescueOps.effectiveMissions]);

  const table = useReactTable({
    data,
    columns,
    state: { sorting },
    onSortingChange: setSorting,
    getCoreRowModel: getCoreRowModel(),
    getSortedRowModel: getSortedRowModel()
  });

  const primaryFire = snapshot.fires[0];
  const primaryFloor = primaryFire
    ? snapshot.building.floors.find((f) => f.id === primaryFire.floorId)
    : undefined;
  const trappedCount = snapshot.occupants.filter((o) => o.trapped).length;
  const nextRec = snapshot.recommendations[0];

  return (
    <aside
      aria-label="Mission Workspace and Advisories"
      className="flex h-full min-h-[360px] flex-col overflow-hidden rounded-lg border border-fv-border bg-fv-panel shadow-fv-elevated"
    >
      <div className="flex items-center justify-between border-b border-fv-border bg-[#0c0e12] px-3.5 py-2">
        <h2 className="text-[11px] font-semibold uppercase tracking-widest text-fv-text">
          Mission Workspace
        </h2>
        <span className="font-mono text-[11px] tabular-nums text-fv-muted">
          {snapshot.missions.length} active
        </span>
      </div>

      {/* Incident Storytelling Attention Strip (Presentation-Only Snapshot Summary) */}
      <div
        aria-label="Incident situation brief"
        className="border-b border-fv-border bg-gradient-to-r from-red-950/40 via-[#101216] to-[#101216] px-3.5 py-2 text-[11px]"
      >
        <div className="flex items-center justify-between gap-2">
          <span className="font-semibold text-red-200">
            {primaryFire
              ? `Active Fire • Floor ${primaryFloor?.label ?? primaryFire.floorId}`
              : 'Monitoring Facility'}
          </span>
          <span className="font-mono tabular-nums text-amber-300">
            {trappedCount} Trapped • {snapshot.firefighters.length} Responding
          </span>
        </div>
        <p className="mt-0.5 truncate text-fv-muted">
          Next:{' '}
          <span className="text-fv-text">{nextRec ? nextRec.title : 'Maintain perimeter'}</span>
        </p>
      </div>

      <div
        role="tablist"
        aria-label="Mission sections"
        className="grid grid-cols-5 border-b border-fv-border bg-[#0c0e12] text-[11px]"
      >
        {(
          [
            ['qnx', 'QNX Core'],
            ['queue', 'Queue'],
            ['details', 'Details'],
            ['advisories', `Advisories (${snapshot.recommendations.length})`],
            ['timeline', 'Timeline']
          ] as const
        ).map(([key, label]) => {
          const active = rightPanelTab === key;
          return (
            <button
              key={key}
              type="button"
              role="tab"
              aria-selected={active}
              onClick={() => setRightPanelTab(key)}
              className={`min-h-[32px] truncate px-2 py-1 font-medium ${
                active
                  ? 'border-b-2 border-fv-primary bg-fv-panel text-fv-text'
                  : 'text-fv-muted hover:text-fv-text'
              }`}
            >
              {label}
            </button>
          );
        })}
      </div>

      <div className="flex-1 overflow-y-auto p-3 text-xs">
        {directorEnabled && activeChapter && (
          <section
            aria-label="Scenario Live Narrative"
            className="mb-3 rounded border border-amber-800/40 bg-[#12151B] p-2.5 text-[11px]"
          >
            <div className="flex items-center justify-between gap-2 border-b border-fv-border/70 pb-1.5">
              <span className="font-semibold uppercase tracking-wider text-amber-300">
                Ch {String(activeChapter.index).padStart(2, '0')} • {activeChapter.title}
              </span>
              {awaitingManualContinue && (
                <button
                  type="button"
                  onClick={nextDirectorChapter}
                  className="rounded bg-amber-600 px-2 py-0.5 text-[10px] font-semibold text-black hover:bg-amber-500"
                >
                  Continue →
                </button>
              )}
            </div>
            <p className="mt-1.5 leading-relaxed text-fv-text">
              {activeChapter.rightOverlay.liveExplanation}
            </p>
            <dl className="mt-2 grid grid-cols-1 gap-1 border-t border-fv-border/60 pt-1.5 text-[10px]">
              <div>
                <dt className="inline font-semibold text-fv-muted">Why it happened: </dt>
                <dd className="inline text-fv-text">{activeChapter.rightOverlay.whyItHappened}</dd>
              </div>
              <div>
                <dt className="inline font-semibold text-fv-muted">System responded: </dt>
                <dd className="inline text-fv-text">
                  {activeChapter.rightOverlay.systemResponded}
                </dd>
              </div>
              <div>
                <dt className="inline font-semibold text-fv-muted">AI decision: </dt>
                <dd className="inline text-amber-200">{activeChapter.rightOverlay.aiDecision}</dd>
              </div>
              <div>
                <dt className="inline font-semibold text-fv-muted">What changed: </dt>
                <dd className="inline text-fv-text">{activeChapter.rightOverlay.whatChanged}</dd>
              </div>
              <div>
                <dt className="inline font-semibold text-fv-muted">Safety impact: </dt>
                <dd className="inline text-emerald-300">
                  {activeChapter.rightOverlay.safetyImpact}
                </dd>
              </div>
            </dl>
          </section>
        )}
        {rightPanelTab === 'qnx' && <QnxOrchestrationCorePanel snapshot={snapshot} />}
        {rightPanelTab === 'queue' && (
          <div className="space-y-2">
            <div
              className="table-wrapper rounded border border-fv-border"
              tabIndex={0}
              role="region"
              aria-label="Mission queue table"
            >
              <table className="w-full border-collapse text-left">
                <caption className="visually-hidden">Prioritized Mission Queue</caption>
                <thead className="bg-fv-secondary text-[11px] text-fv-muted">
                  {table.getHeaderGroups().map((hg) => (
                    <tr key={hg.id}>
                      {hg.headers.map((header) => (
                        <th key={header.id} scope="col" className="px-2 py-1.5 font-semibold">
                          <button
                            type="button"
                            onClick={header.column.getToggleSortingHandler()}
                            className="inline-flex items-center gap-1 hover:text-fv-text"
                          >
                            {flexRender(header.column.columnDef.header, header.getContext())}
                          </button>
                        </th>
                      ))}
                    </tr>
                  ))}
                </thead>
                <tbody className="divide-y divide-fv-border">
                  {table.getRowModel().rows.map((row) => {
                    const m = row.original;
                    const selected = m.id === selectedMission?.id;
                    return (
                      <tr
                        key={row.id}
                        onClick={() => {
                          selectMission(m.id);
                          selectFloor(m.floorId);
                          selectRoom(m.roomId);
                        }}
                        className={`cursor-pointer transition-colors ${
                          selected ? 'bg-red-950/30' : 'hover:bg-white/[0.03]'
                        }`}
                      >
                        {row.getVisibleCells().map((cell) => (
                          <td key={cell.id} className="px-2 py-1.5">
                            {flexRender(cell.column.columnDef.cell, cell.getContext())}
                          </td>
                        ))}
                      </tr>
                    );
                  })}
                </tbody>
              </table>
            </div>

            {selectedMission && (
              <div className="rounded-md border border-fv-border bg-fv-secondary/50 p-3">
                <div className="flex items-center justify-between gap-2">
                  <span className="font-semibold text-fv-text">{selectedMission.title}</span>
                  <StatusBadge
                    tone="warning"
                    label={`ETA ~${Math.max(15, Math.round((1 - selectedMission.progressRatio) * 140))}s`}
                  />
                </div>
                <p className="mt-1 text-[11px] text-fv-muted">{selectedMission.reason}</p>
                <div className="mt-2 flex flex-wrap items-center gap-2 text-[10px] text-fv-muted">
                  <span className="font-mono">Floor #{selectedMission.floorId}</span>
                  <span>•</span>
                  <span className="font-mono">Room #{selectedMission.roomId}</span>
                  <span>•</span>
                  <span className="font-mono text-emerald-400">
                    Evidence ({selectedMission.evidence.length})
                  </span>
                </div>
              </div>
            )}
          </div>
        )}

        {rightPanelTab === 'details' && selectedMission && (
          <div className="space-y-3">
            <div className="rounded border border-fv-border bg-fv-secondary/60 p-3">
              <div className="flex flex-wrap items-center justify-between gap-1">
                <span className="font-mono text-[11px] text-fv-muted">
                  MISSION #{selectedMission.id}
                </span>
                <StatusBadge
                  tone={priorityBadgeTone(selectedMission.priority)}
                  label={selectedMission.priority}
                />
              </div>
              <h3 className="mt-1.5 text-sm font-semibold text-fv-text">{selectedMission.title}</h3>
              <p className="mt-1 text-fv-muted">{selectedMission.reason}</p>

              <div className="mt-3">
                <div className="mb-1 flex justify-between text-[11px] text-fv-muted">
                  <span>Progress</span>
                  <span className="font-mono">{formatPercent(selectedMission.progressRatio)}</span>
                </div>
                <div className="h-2 w-full overflow-hidden rounded bg-fv-bg">
                  <div
                    className="h-full bg-fv-primary transition-[width] duration-300 ease-out"
                    style={{ width: formatPercent(selectedMission.progressRatio) }}
                  />
                </div>
              </div>
            </div>

            <div className="rounded border border-fv-border bg-fv-secondary/40 p-3">
              <h4 className="flex items-center gap-1.5 font-semibold text-fv-text">
                <Shield className="h-3.5 w-3.5 text-amber-500" aria-hidden="true" />
                Crew Assignment & SCBA Margin
              </h4>
              {missionAssignment ? (
                <dl className="mt-2 grid grid-cols-2 gap-1.5 text-[11px]">
                  <dt className="text-fv-muted">Primary:</dt>
                  <dd className="font-mono">{missionAssignment.primaryCallsign}</dd>
                  <dt className="text-fv-muted">Backup:</dt>
                  <dd className="font-mono">
                    {missionAssignment.backupCallsigns.join(', ') || 'None'}
                  </dd>
                  <dt className="text-fv-muted">RIT Standby:</dt>
                  <dd className="font-mono">{missionAssignment.ritCallsign ?? 'None'}</dd>
                  <dt className="text-fv-muted">SCBA Margin:</dt>
                  <dd className="font-mono text-fv-success">{missionAssignment.scbaMarginS}s</dd>
                </dl>
              ) : (
                <p className="mt-1 text-[11px] text-fv-muted">Queued / awaiting team assignment.</p>
              )}
            </div>

            <div className="rounded border border-fv-border bg-fv-secondary/40 p-3">
              <h4 className="flex items-center gap-1.5 font-semibold text-fv-text">
                <GitBranch className="h-3.5 w-3.5 text-fv-warning" aria-hidden="true" />
                Mission DAG Dependencies &amp; Evidence
              </h4>
              <p className="mt-1 text-[11px] text-fv-muted">
                Parent: {selectedMission.parentMissionId ?? 'Root'} • Children:{' '}
                {selectedMission.childMissionIds.join(', ') || 'None'}
              </p>
              <ul className="mt-2 list-disc space-y-1 pl-4 text-[11px] text-fv-muted">
                {selectedMission.evidence.map((ev) => (
                  <li key={ev}>{ev}</li>
                ))}
              </ul>
            </div>

            <div className="rounded border border-fv-border bg-fv-secondary/40 p-3">
              <h4 className="fv-card-header">
                Victim Rescue Lifecycle ({rescueOps.rescuedCount} Evacuated)
              </h4>
              <ul className="mt-2 space-y-1 text-[11px]">
                {rescueOps.victimRecords.map((vr) => (
                  <li key={vr.occupantId} className="flex items-center justify-between gap-2">
                    <span className="truncate text-fv-text">{vr.label}</span>
                    <span className="shrink-0 font-mono text-[10px] text-emerald-300">
                      {vr.stage}
                    </span>
                  </li>
                ))}
              </ul>
            </div>
          </div>
        )}

        {rightPanelTab === 'advisories' && (
          <div className="space-y-2.5">
            {replayMode && (
              <div
                role="status"
                className="rounded border border-fv-warning/60 bg-fv-warning/10 p-2 text-[11px] text-amber-200"
              >
                Read-Only Replay Active: Advisory action submission is locked.
              </div>
            )}
            {snapshot.recommendations.length === 0 ? (
              <div className="rounded border border-fv-border bg-fv-secondary/35 p-4 text-center text-xs text-fv-muted">
                No pending advisory recommendations for the current tick.
              </div>
            ) : (
              snapshot.recommendations.map((rec) => {
                const logged = advisoryActions[rec.id];
                const currentDecision = logged?.decision ?? rec.operatorDecision;
                return (
                  <div
                    key={rec.id}
                    className="rounded border border-fv-border bg-fv-secondary/50 p-2.5 transition-colors hover:border-white/15"
                  >
                    <div className="flex items-start justify-between gap-2">
                      <span className="font-semibold text-fv-text">{rec.title}</span>
                      <StatusBadge tone="muted" label="Advisory Only" />
                    </div>
                    <p className="mt-1 text-[11px] text-fv-muted">{rec.reason}</p>
                    <p className="mt-1 font-mono text-[11px] text-fv-muted">
                      Confidence: {formatPercent(rec.confidence)} • Status: {currentDecision}
                    </p>
                    {logged && (
                      <p className="mt-1 text-[11px] text-emerald-300">
                        Logged by {logged.operatorRole}: &ldquo;{logged.reason}&rdquo;
                      </p>
                    )}
                    <div className="mt-2 flex flex-wrap gap-1.5">
                      <button
                        type="button"
                        disabled={replayMode}
                        onClick={() => setPendingRec({ rec, kind: 'Approved' })}
                        className="inline-flex min-h-[28px] items-center gap-1 rounded bg-fv-success px-2 py-1 text-[11px] font-medium text-white transition-all hover:brightness-110 disabled:cursor-not-allowed disabled:opacity-45"
                      >
                        <Check className="h-3 w-3" aria-hidden="true" />
                        Approve
                      </button>
                      <button
                        type="button"
                        disabled={replayMode}
                        onClick={() => setPendingRec({ rec, kind: 'Held' })}
                        className="inline-flex min-h-[28px] items-center gap-1 rounded border border-fv-warning/70 bg-fv-warning/15 px-2 py-1 text-[11px] text-amber-200 transition-all hover:bg-fv-warning/25 disabled:cursor-not-allowed disabled:opacity-45"
                      >
                        <PauseCircle className="h-3 w-3" aria-hidden="true" />
                        Hold
                      </button>
                    </div>
                  </div>
                );
              })
            )}

            {aiTraces.length > 0 && (
              <div className="space-y-2 border-t border-fv-border pt-2.5">
                <h3 className="fv-card-header">AI Decision &amp; Replanning Trace</h3>
                {aiTraces.map((trace) => (
                  <div
                    key={trace.id}
                    className="rounded border border-fv-border bg-fv-bg/70 p-2.5 text-[11px]"
                  >
                    <div className="flex items-center justify-between gap-2">
                      <span className="font-semibold text-fv-text">{trace.title}</span>
                      <span className="font-mono text-[10px] text-emerald-400">
                        {trace.confidencePct}% Conf • -{trace.timeSavingsS}s
                      </span>
                    </div>
                    <p className="mt-1 text-fv-muted">{trace.triggerReason}</p>
                    <div className="mt-1.5 flex flex-wrap gap-1">
                      {trace.alternatives.map((alt) => (
                        <span
                          key={alt.label}
                          className={`rounded border px-1.5 py-0.5 font-mono text-[10px] ${
                            alt.selected
                              ? 'border-emerald-700/60 bg-emerald-950/40 text-emerald-200'
                              : 'border-fv-border bg-fv-secondary/40 text-fv-muted line-through'
                          }`}
                        >
                          {alt.label} ({alt.riskPct}% risk, {alt.etaS}s)
                        </span>
                      ))}
                    </div>
                    <p className="mt-1.5 font-mono text-[10px] text-amber-300">
                      Risk -{trace.riskReductionPct}% • Redirected:{' '}
                      {trace.unitsRedirected.join(', ')}
                    </p>
                    <p className="mt-0.5 text-[10px] text-fv-muted">Impact: {trace.impact}</p>
                  </div>
                ))}
              </div>
            )}
          </div>
        )}

        {rightPanelTab === 'timeline' && (
          <div className="space-y-2.5">
            <div className="grid grid-cols-2 gap-1.5">
              {commNetwork.channels.map((ch) => (
                <div
                  key={ch.channel}
                  className="rounded border border-fv-border bg-fv-secondary/50 px-2 py-1 text-[10px]"
                >
                  <div className="flex items-center justify-between gap-1">
                    <span className="font-semibold text-fv-text">{ch.label}</span>
                    <span
                      className={
                        ch.status === 'Priority'
                          ? 'text-red-400'
                          : ch.status === 'Active'
                            ? 'text-emerald-400'
                            : 'text-fv-muted'
                      }
                    >
                      {ch.status}
                    </span>
                  </div>
                  <div className="truncate font-mono text-[9px] text-fv-muted">{ch.detail}</div>
                </div>
              ))}
            </div>

            {combinedTimeline.length === 0 ? (
              <div className="rounded border border-fv-border bg-fv-secondary/35 p-4 text-center text-xs text-fv-muted">
                No incident timeline events recorded yet.
              </div>
            ) : (
              <ul className="space-y-2">
                {combinedTimeline.map((ev) => (
                  <li
                    key={ev.sequence}
                    className="rounded border border-fv-border bg-fv-secondary/40 p-2 text-[11px]"
                  >
                    <div className="flex items-center justify-between text-fv-muted">
                      <span className="inline-flex items-center gap-1 font-mono">
                        <Clock className="h-3 w-3" aria-hidden="true" />
                        Tick {ev.tick} • {ev.category}
                      </span>
                      <span>BSM v{ev.bsmVersion}</span>
                    </div>
                    <p className="mt-1 text-fv-text">{ev.summary}</p>
                    <p className="mt-0.5 text-fv-muted">Source: {ev.source}</p>
                  </li>
                ))}
              </ul>
            )}
          </div>
        )}
      </div>

      <ConfirmationDialog
        recommendation={pendingRec?.rec ?? null}
        decisionKind={pendingRec?.kind ?? 'Approved'}
        onCancel={() => setPendingRec(null)}
        onConfirm={(id, kind, reason) => {
          recordAdvisoryDecision({
            recommendationId: id,
            decision: kind,
            reason,
            operatorRole,
            decidedAtMs: Date.now()
          });
          setPendingRec(null);
        }}
      />
    </aside>
  );
}
