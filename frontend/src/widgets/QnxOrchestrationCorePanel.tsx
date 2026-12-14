import { useMemo } from 'react';
import { motion } from 'framer-motion';
import { Cpu, GitBranch, Layers, Radio, ShieldCheck, Zap } from 'lucide-react';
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
      className="fv-card flex flex-col gap-2.5 p-3 text-[11px] text-fv-text"
    >
      {/* Header */}
      <div className="flex items-center justify-between border-b border-fv-border pb-2">
        <div className="flex items-center gap-1.5">
          <Cpu className="h-3.5 w-3.5 text-amber-400" aria-hidden="true" />
          <h2 className="font-mono text-[11px] font-semibold uppercase tracking-widest text-fv-text">
            QNX ORCHESTRATION CORE
          </h2>
        </div>
        <span className="rounded border border-emerald-700/60 bg-emerald-950/40 px-1.5 py-0.5 font-mono text-[9px] text-emerald-300">
          {qnx.missionState.currentMode}
        </span>
      </div>

      {/* Section 1: Mission State & Deterministic Scheduler (Momentics Live) */}
      <div className="rounded border border-fv-border/80 bg-[#0b0d12] p-2">
        <div className="mb-1.5 flex items-center justify-between">
          <span className="flex items-center gap-1 font-mono text-[10px] font-semibold uppercase tracking-wider text-fv-muted">
            <ShieldCheck className="h-3 w-3 text-emerald-400" aria-hidden="true" />
            1. Mission State &amp; Deterministic Scheduler
          </span>
          <span
            className={`rounded border px-1.5 py-0.5 font-mono text-[9px] ${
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
        <div className="grid grid-cols-2 gap-x-3 gap-y-1 font-mono text-[10px] tabular-nums">
          <div className="flex justify-between">
            <span className="text-fv-muted">Cycle:</span>
            <span>#{qnx.missionState.decisionCycle}</span>
          </div>
          <div className="flex justify-between">
            <span className="text-fv-muted">Scheduler:</span>
            <span className="text-emerald-300">{qnx.missionState.schedulerState}</span>
          </div>
          <div className="flex justify-between">
            <span className="text-fv-muted">CPU / Mem:</span>
            <span>
              {qnx.missionState.cpuPct}% / {qnx.missionState.memoryMb}MB
            </span>
          </div>
          <div className="flex justify-between">
            <span className="text-fv-muted">RT Latency:</span>
            <span>{qnx.missionState.realtimeLatencyMs}ms</span>
          </div>
          <div className="flex justify-between">
            <span className="text-fv-muted">Determinism:</span>
            <span className="text-emerald-300">{qnx.missionState.determinismStatus}</span>
          </div>
          <div className="flex justify-between">
            <span className="text-fv-muted">Failover:</span>
            <span className="text-sky-300">{qnx.missionState.failoverStatus}</span>
          </div>
        </div>
        <div className="mt-1.5 space-y-0.5 border-t border-fv-border/50 pt-1.5 font-mono text-[9px]">
          <div className="flex justify-between">
            <span className="text-fv-muted">Current RT Task:</span>
            <span className="text-amber-300">{qnx.scheduler.currentRtTask}</span>
          </div>
          <div className="flex justify-between">
            <span className="text-fv-muted">Next RT Task:</span>
            <span className="text-fv-text">{qnx.scheduler.nextRtTask}</span>
          </div>
          <div className="flex justify-between">
            <span className="text-fv-muted">IPC Health:</span>
            <span className="text-emerald-300">{qnx.scheduler.ipcHealth}</span>
          </div>
        </div>
      </div>

      {/* Section 2: Incoming Sensor Fusion */}
      <div className="rounded border border-fv-border/80 bg-[#0b0d12] p-2">
        <div className="mb-1.5 flex items-center justify-between">
          <span className="flex items-center gap-1 font-mono text-[10px] font-semibold uppercase tracking-wider text-fv-muted">
            <Radio className="h-3 w-3 text-sky-400" aria-hidden="true" />
            2. Incoming Sensor Fusion (10 Channels)
          </span>
          <span className="font-mono text-[9px] text-amber-300">
            Fused {qnx.missionState.sensorConfidencePct}%
          </span>
        </div>
        <div className="grid grid-cols-2 gap-1.5">
          {qnx.incomingSensors.map((s) => (
            <div
              key={s.id}
              className={`rounded border px-1.5 py-1 transition-colors duration-300 ${
                s.active
                  ? 'border-amber-700/60 bg-amber-950/20'
                  : 'border-fv-border/60 bg-[#101319]'
              }`}
            >
              <div className="flex items-center justify-between font-mono text-[9px]">
                <span className="font-semibold text-fv-text">{s.name}</span>
                <span className="tabular-nums text-amber-300">{s.confidencePct}%</span>
              </div>
              <div className="truncate font-mono text-[9px] text-fv-muted">{s.valueLabel}</div>
              <div className="mt-0.5 h-1 w-full overflow-hidden rounded-full bg-fv-bg">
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
      </div>

      {/* Section 3: Reasoning Graph + Live Decision Explanation */}
      <div className="rounded border border-fv-border/80 bg-[#0b0d12] p-2">
        <div className="mb-1.5 flex items-center justify-between">
          <span className="flex items-center gap-1 font-mono text-[10px] font-semibold uppercase tracking-wider text-amber-300">
            <Zap className="h-3 w-3" aria-hidden="true" />
            3. Decision Pipeline &amp; Live Explanation
          </span>
        </div>
        <div className="space-y-1">
          {qnx.pipeline.map((step) => (
            <motion.div
              key={step.stage}
              layout
              className={`flex items-center justify-between gap-2 rounded border px-2 py-0.5 text-[9.5px] transition-colors duration-300 ${
                step.status === 'active'
                  ? 'border-amber-500/80 bg-amber-950/35 text-amber-100'
                  : step.status === 'done'
                    ? 'border-emerald-800/50 bg-emerald-950/20 text-emerald-200'
                    : 'border-fv-border/40 bg-[#0f1218] text-fv-muted'
              }`}
            >
              <span className="font-mono font-semibold">{step.stage}</span>
              <span className="truncate opacity-90">{step.detail}</span>
            </motion.div>
          ))}
        </div>

        {/* Full Explainable Decision Card */}
        <div className="mt-2 rounded border border-amber-700/60 bg-[#14171f] p-2 text-[10px]">
          <div className="flex items-center justify-between font-semibold text-amber-200">
            <span>Decision: {qnx.activeDecision.decision}</span>
            <span className="font-mono tabular-nums">{qnx.activeDecision.confidencePct}%</span>
          </div>
          <div className="mt-1 flex flex-wrap gap-1">
            {qnx.activeDecision.evidence.map((ev) => (
              <span
                key={ev.source}
                className="rounded border border-fv-border bg-[#0b0d12] px-1.5 py-0.5 font-mono text-[9px] text-sky-300"
              >
                {ev.source}: {ev.confidencePct}%
              </span>
            ))}
          </div>
          <p className="mt-1 text-[9.5px] text-fv-muted">
            <span className="font-semibold text-fv-text">Reason:</span> {qnx.activeDecision.reason}
          </p>
          <p className="text-[9.5px] text-fv-muted">
            <span className="font-semibold text-fv-text">Expected:</span>{' '}
            {qnx.activeDecision.expectedResult}
          </p>
          <p className="text-[9.5px] text-emerald-300">
            <span className="font-semibold">Actual:</span> {qnx.activeDecision.actualResult}
          </p>
        </div>
      </div>

      {/* Section 4: Adaptive Partitioning & Resource Ownership */}
      <div className="rounded border border-fv-border/80 bg-[#0b0d12] p-2">
        <div className="mb-1.5 flex items-center justify-between">
          <span className="flex items-center gap-1 font-mono text-[10px] font-semibold uppercase tracking-wider text-fv-muted">
            <Layers className="h-3 w-3 text-amber-400" aria-hidden="true" />
            4. Adaptive Partitioning &amp; Resource Allocation
          </span>
        </div>
        <div className="mb-1.5 grid grid-cols-2 gap-1">
          {qnx.partitions.map((p) => (
            <div
              key={p.name}
              className="rounded border border-fv-border/60 bg-[#101319] px-1.5 py-1 font-mono text-[9px]"
            >
              <div className="flex justify-between">
                <span className="font-semibold text-fv-text">{p.name}</span>
                <span className={p.health === 'Isolated' ? 'text-amber-300' : 'text-emerald-300'}>
                  {p.health}
                </span>
              </div>
              <div className="text-fv-muted">
                CPU {p.cpuUsedPct}/{p.budgetPct}% • {p.memoryMb}MB
              </div>
            </div>
          ))}
        </div>
        <div className="grid grid-cols-2 gap-1">
          {qnx.resources.map((res) => (
            <div
              key={res.resource}
              className="flex items-center justify-between gap-1 rounded border border-fv-border/50 bg-[#101319] px-1.5 py-0.5 text-[9px]"
            >
              <span className="font-semibold text-fv-text">{res.resource}</span>
              <span
                className={`truncate font-mono ${res.active ? 'text-emerald-300' : 'text-fv-muted'}`}
              >
                {res.status}
              </span>
            </div>
          ))}
        </div>
      </div>

      {/* Section 5: Chronological Decision Timeline */}
      <div className="rounded border border-fv-border/80 bg-[#0b0d12] p-2">
        <div className="mb-1 flex items-center gap-1 font-mono text-[10px] font-semibold uppercase tracking-wider text-fv-muted">
          <GitBranch className="h-3 w-3 text-emerald-400" aria-hidden="true" />
          5. Decision Timeline
        </div>
        <div className="max-h-24 space-y-0.5 overflow-y-auto pr-1">
          {qnx.timeline.map((item) => (
            <div
              key={item.timestamp}
              className={`flex items-baseline gap-2 text-[9.5px] transition-opacity duration-300 ${
                item.reached ? 'opacity-100' : 'opacity-35'
              }`}
            >
              <span className="font-mono tabular-nums text-amber-300">{item.timestamp}</span>
              <span className={item.reached ? 'font-semibold text-fv-text' : 'text-fv-muted'}>
                {item.label}
              </span>
            </div>
          ))}
        </div>
      </div>
    </section>
  );
}
