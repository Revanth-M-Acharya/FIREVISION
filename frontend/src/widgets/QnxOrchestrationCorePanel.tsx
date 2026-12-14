import { useMemo } from 'react';
import { motion } from 'framer-motion';
import { Cpu, GitBranch, Layers, Radio, ShieldCheck, Zap } from 'lucide-react';
import { Panel, ProgressBar, TimelineRow } from '../components/ui';
import { computeQnxOrchestrationState } from '../simulation/QnxOrchestrationEngine';
import type { DigitalTwinSnapshot } from '../types/snapshot';

interface QnxOrchestrationCorePanelProps {
  readonly snapshot: DigitalTwinSnapshot;
}

export function QnxOrchestrationCorePanel({ snapshot }: QnxOrchestrationCorePanelProps) {
  const qnx = useMemo(() => computeQnxOrchestrationState(snapshot), [snapshot]);

  return (
    <section
      aria-label="QNX Orchestration Core"
      className="fv-card flex flex-col gap-2 p-3 text-fv-text"
    >
      {/* Header */}
      <div className="flex items-center justify-between gap-2 border-b border-white/[0.06] pb-2">
        <div className="flex min-w-0 items-center gap-2">
          <Cpu className="h-3.5 w-3.5 shrink-0 text-amber-400" aria-hidden="true" />
          <h2 className="fv-type-panel-title truncate">QNX ORCHESTRATION CORE</h2>
        </div>
        <div className="flex shrink-0 items-center gap-1.5">
          <span className="fv-type-telemetry rounded border border-white/[0.08] bg-white/[0.03] px-1.5 py-0.5 text-[9px] text-fv-muted">
            {qnx.scheduler.syncedServicesCount} SVCS
          </span>
          <span className="fv-type-telemetry rounded border border-emerald-700/60 bg-emerald-950/40 px-1.5 py-0.5 text-[9px] text-emerald-300">
            {qnx.missionState.currentMode}
          </span>
        </div>
      </div>

      {/* Section 1: Mission State & Deterministic Scheduler (Momentics Live) */}
      <Panel variant="subcard" className="p-2">
        <div className="mb-2 flex items-center justify-between gap-2">
          <span className="fv-type-section flex items-center gap-1.5">
            <ShieldCheck className="h-3 w-3 text-emerald-400" aria-hidden="true" />
            1. Mission State &amp; Deterministic Scheduler
          </span>
          <span
            className={`fv-type-telemetry rounded border px-1.5 py-0.5 text-[9px] ${
              qnx.missionState.threatLevel === 'Critical' || qnx.missionState.threatLevel === 'High'
                ? 'border-red-700/70 bg-red-950/60 text-red-200'
                : qnx.missionState.threatLevel === 'Elevated'
                  ? 'border-amber-700/60 bg-amber-950/40 text-amber-200'
                  : 'border-emerald-700/60 bg-emerald-950/40 text-emerald-300'
            }`}
          >
            {qnx.missionState.threatLevel}
          </span>
        </div>
        <div className="grid grid-cols-1 gap-x-3 gap-y-1 xl:grid-cols-2">
          <div className="flex items-center justify-between gap-2">
            <span className="fv-type-caption text-fv-muted">Cycle</span>
            <span className="fv-type-telemetry">#{qnx.missionState.decisionCycle}</span>
          </div>
          <div className="flex items-center justify-between gap-2">
            <span className="fv-type-caption text-fv-muted">Scheduler</span>
            <span className="fv-type-telemetry text-emerald-300">
              {qnx.missionState.schedulerState}
            </span>
          </div>
          <div className="flex items-center justify-between gap-2">
            <span className="fv-type-caption text-fv-muted">CPU / Mem</span>
            <span className="fv-type-telemetry">
              {qnx.missionState.cpuPct}% / {qnx.missionState.memoryMb}MB
            </span>
          </div>
          <div className="flex items-center justify-between gap-2">
            <span className="fv-type-caption text-fv-muted">RT Latency</span>
            <span className="fv-type-telemetry">{qnx.missionState.realtimeLatencyMs}ms</span>
          </div>
          <div className="flex items-center justify-between gap-2">
            <span className="fv-type-caption text-fv-muted">Determinism</span>
            <span className="fv-type-telemetry text-emerald-300">
              {qnx.missionState.determinismStatus}
            </span>
          </div>
          <div className="flex items-center justify-between gap-2">
            <span className="fv-type-caption text-fv-muted">Failover</span>
            <span className="fv-type-telemetry text-sky-300">
              {qnx.missionState.failoverStatus}
            </span>
          </div>
        </div>
        <div className="mt-2 space-y-1 border-t border-white/[0.06] pt-2">
          <div className="flex items-center justify-between gap-2">
            <span className="fv-type-caption text-fv-muted">Current RT Task</span>
            <span className="fv-type-telemetry text-[9px] text-amber-300">
              {qnx.scheduler.currentRtTask}
            </span>
          </div>
          <div className="flex items-center justify-between gap-2">
            <span className="fv-type-caption text-fv-muted">Next RT Task</span>
            <span className="fv-type-telemetry text-[9px] text-fv-text">
              {qnx.scheduler.nextRtTask}
            </span>
          </div>
          <div className="flex items-center justify-between gap-2">
            <span className="fv-type-caption text-fv-muted">IPC Health</span>
            <span className="fv-type-telemetry text-[9px] text-emerald-300">
              {qnx.scheduler.ipcHealth}
            </span>
          </div>
          <div className="flex flex-wrap items-center gap-1 pt-0.5">
            <span className="fv-type-caption mr-1 text-[9px] text-fv-muted">RT Queue</span>
            {qnx.scheduler.executionQueue.map((task, idx) => (
              <span
                key={task}
                className={`fv-type-telemetry rounded border px-1.5 py-0.5 text-[8.5px] ${
                  idx === 0
                    ? 'border-amber-500/40 bg-amber-950/30 text-amber-200'
                    : 'border-white/[0.06] bg-white/[0.02] text-fv-muted'
                }`}
              >
                {task}
              </span>
            ))}
          </div>
        </div>
      </Panel>

      {/* Section 2: Incoming Sensor Fusion */}
      <Panel variant="subcard" className="p-2">
        <div className="mb-2 flex items-center justify-between gap-2">
          <span className="fv-type-section flex items-center gap-1.5">
            <Radio className="h-3 w-3 text-sky-400" aria-hidden="true" />
            2. Incoming Sensor Fusion (10 Channels)
          </span>
          <span className="fv-type-telemetry text-[9px] text-amber-300">
            Fused {qnx.missionState.sensorConfidencePct}%
          </span>
        </div>
        <div className="grid grid-cols-2 gap-1.5">
          {qnx.incomingSensors.map((s) => (
            <div
              key={s.id}
              className={`rounded border px-2 py-1 transition-colors duration-300 ${
                s.active
                  ? 'border-amber-500/35 bg-amber-950/20'
                  : 'border-white/[0.06] bg-white/[0.02]'
              }`}
            >
              <div className="flex items-center justify-between gap-1">
                <span className="fv-type-caption font-semibold text-fv-text">{s.name}</span>
                <span className="fv-type-telemetry text-[9px] text-amber-300">
                  {s.confidencePct}%
                </span>
              </div>
              <div className="fv-type-telemetry truncate text-[9px] text-fv-muted">
                {s.valueLabel}
              </div>
              <div className="mt-1 h-1 w-full overflow-hidden rounded-full bg-white/[0.06]">
                <motion.div
                  className={`h-full ${s.active ? 'bg-amber-400' : 'bg-emerald-500/70'}`}
                  initial={false}
                  animate={{ width: `${s.confidencePct}%` }}
                  transition={{ duration: 0.35 }}
                />
              </div>
            </div>
          ))}
        </div>
      </Panel>

      {/* Section 3: Reasoning Graph + Live Decision Explanation */}
      <Panel variant="subcard" className="p-2">
        <div className="mb-2 flex items-center justify-between">
          <span className="fv-type-section flex items-center gap-1.5 text-amber-300">
            <Zap className="h-3 w-3" aria-hidden="true" />
            3. Decision Pipeline &amp; Live Explanation
          </span>
        </div>
        <div className="space-y-1">
          {qnx.pipeline.map((step) => (
            <motion.div
              key={step.stage}
              layout
              className={`flex items-center justify-between gap-2 rounded border px-2 py-1 text-[9.5px] transition-colors duration-300 ${
                step.status === 'active'
                  ? 'border-amber-500/50 bg-amber-950/30 text-amber-100'
                  : step.status === 'done'
                    ? 'border-emerald-700/40 bg-emerald-950/20 text-emerald-200'
                    : 'border-white/[0.05] bg-white/[0.015] text-fv-muted'
              }`}
            >
              <span className="fv-type-telemetry flex items-center gap-1.5 text-[9px] font-semibold">
                <span
                  className={`h-1.5 w-1.5 rounded-full ${
                    step.status === 'active'
                      ? 'bg-amber-400'
                      : step.status === 'done'
                        ? 'bg-emerald-400'
                        : 'bg-white/20'
                  }`}
                />
                {step.stage}
              </span>
              <span className="truncate opacity-90">{step.detail}</span>
            </motion.div>
          ))}
        </div>

        {/* Full Explainable Decision Card */}
        <div className="mt-2 rounded border border-amber-500/30 bg-amber-950/15 p-2 text-[10px]">
          <div className="flex items-center justify-between gap-2 font-semibold text-amber-200">
            <span className="truncate">Decision: {qnx.activeDecision.decision}</span>
            <span className="fv-type-telemetry shrink-0">{qnx.activeDecision.confidencePct}%</span>
          </div>
          <div className="mt-1.5 flex flex-wrap gap-1">
            {qnx.activeDecision.evidence.map((ev) => (
              <span
                key={ev.source}
                className="fv-type-telemetry rounded border border-white/[0.08] bg-black/30 px-1.5 py-0.5 text-[9px] text-sky-300"
              >
                {ev.source}: {ev.confidencePct}%
              </span>
            ))}
          </div>
          <div className="mt-1.5 space-y-0.5 text-[9.5px]">
            <p className="text-fv-muted">
              <span className="font-semibold text-fv-text">Reason:</span>{' '}
              {qnx.activeDecision.reason}
            </p>
            <p className="text-fv-muted">
              <span className="font-semibold text-fv-text">Expected:</span>{' '}
              {qnx.activeDecision.expectedResult}
            </p>
            <p className="text-emerald-300">
              <span className="font-semibold">Actual:</span> {qnx.activeDecision.actualResult}
            </p>
          </div>
        </div>
      </Panel>

      {/* Section 4: Adaptive Partitioning & Resource Ownership */}
      <Panel variant="subcard" className="p-2">
        <div className="mb-2 flex items-center justify-between">
          <span className="fv-type-section flex items-center gap-1.5">
            <Layers className="h-3 w-3 text-amber-400" aria-hidden="true" />
            4. Adaptive Partitioning &amp; Resource Allocation
          </span>
        </div>
        <div className="mb-2 grid grid-cols-2 gap-1.5">
          {qnx.partitions.map((p) => {
            const utilizationPct = Math.round((p.cpuUsedPct / Math.max(1, p.budgetPct)) * 100);
            return (
              <div
                key={p.name}
                className="rounded border border-white/[0.06] bg-white/[0.02] px-2 py-1.5"
              >
                <div className="flex items-center justify-between gap-1">
                  <span className="fv-type-caption font-semibold text-fv-text">{p.name}</span>
                  <span
                    className={`fv-type-telemetry text-[9px] ${
                      p.health === 'Isolated' ? 'text-amber-300' : 'text-emerald-300'
                    }`}
                  >
                    {p.health}
                  </span>
                </div>
                <div className="fv-type-telemetry mt-0.5 text-[9px] text-fv-muted">
                  CPU {p.cpuUsedPct}/{p.budgetPct}% • {p.memoryMb}MB
                </div>
                <ProgressBar
                  valuePct={utilizationPct}
                  tone={p.health === 'Isolated' ? 'warning' : 'success'}
                  ariaLabel={`${p.name} partition CPU utilization`}
                  className="mt-1"
                />
              </div>
            );
          })}
        </div>
        <div className="grid grid-cols-2 gap-1.5">
          {qnx.resources.map((res) => (
            <div
              key={res.resource}
              className="flex items-center justify-between gap-1.5 rounded border border-white/[0.06] bg-white/[0.02] px-2 py-1 text-[9px]"
            >
              <span className="fv-type-caption font-semibold text-fv-text">{res.resource}</span>
              <span
                className={`fv-type-telemetry truncate text-[9px] ${
                  res.active ? 'text-emerald-300' : 'text-fv-muted'
                }`}
              >
                {res.status}
              </span>
            </div>
          ))}
        </div>
      </Panel>

      {/* Section 5: Chronological Decision Timeline */}
      <Panel variant="subcard" className="p-2">
        <div className="fv-type-section mb-1.5 flex items-center gap-1.5">
          <GitBranch className="h-3 w-3 text-emerald-400" aria-hidden="true" />
          5. Decision Timeline
        </div>
        <div className="max-h-28 space-y-0.5 overflow-y-auto pr-1">
          {qnx.timeline.map((item) => (
            <TimelineRow
              key={item.timestamp}
              timestamp={item.timestamp}
              label={item.label}
              reached={item.reached}
              className="text-[9.5px]"
            />
          ))}
        </div>
      </Panel>
    </section>
  );
}
