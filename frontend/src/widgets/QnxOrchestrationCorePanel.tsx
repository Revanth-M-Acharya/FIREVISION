import { useMemo } from 'react';
import { Activity, Cpu, GitBranch, Layers, Radio, ShieldCheck, Zap } from 'lucide-react';
import { computeQnxOrchestrationState } from '../simulation/QnxOrchestrationEngine';
import type { DigitalTwinSnapshot } from '../types/snapshot';

interface QnxOrchestrationCorePanelProps {
  readonly snapshot: DigitalTwinSnapshot;
}

function severityBadgeClass(sev: 'Normal' | 'Alert' | 'Warning' | 'Critical' | 'Success'): string {
  switch (sev) {
    case 'Critical':
      return 'border-red-700/70 bg-red-950/60 text-red-200';
    case 'Warning':
    case 'Alert':
      return 'border-amber-700/60 bg-amber-950/50 text-amber-200';
    case 'Success':
      return 'border-emerald-700/60 bg-emerald-950/50 text-emerald-200';
    default:
      return 'border-fv-border bg-fv-secondary/60 text-fv-muted';
  }
}

export function QnxOrchestrationCorePanel({ snapshot }: QnxOrchestrationCorePanelProps) {
  const qnx = useMemo(() => computeQnxOrchestrationState(snapshot), [snapshot]);

  return (
    <section aria-label="QNX Orchestration Core" className="space-y-2.5 text-[11px] text-fv-text">
      {/* Header Banner */}
      <div className="rounded border border-fv-border bg-[#0c0e13] px-2.5 py-2">
        <div className="flex items-center justify-between gap-2">
          <div className="flex items-center gap-1.5">
            <Cpu className="h-3.5 w-3.5 text-amber-400" aria-hidden="true" />
            <h3 className="font-mono text-[11px] font-semibold uppercase tracking-widest text-fv-text">
              QNX ORCHESTRATION CORE
            </h3>
          </div>
          <span className="rounded border border-emerald-700/60 bg-emerald-950/40 px-1.5 py-0.5 font-mono text-[10px] text-emerald-300">
            {qnx.modeLabel}
          </span>
        </div>
        <div className="mt-1.5 flex items-center justify-between font-mono text-[10px] tabular-nums text-fv-muted">
          <span>{qnx.systemHealth.schedulingPolicy}</span>
          <span>
            RT Deadlines {qnx.systemHealth.rtDeadlinesMetPct}% • Lat {qnx.systemHealth.latencyMs}ms
          </span>
        </div>
      </div>

      {/* 1. QNX Decision Engine (WHY + Confidence) */}
      <div className="rounded border border-fv-border bg-[#101318] p-2.5">
        <div className="mb-1.5 flex items-center justify-between">
          <span className="flex items-center gap-1.5 font-mono text-[10px] font-semibold uppercase tracking-wider text-amber-300">
            <Zap className="h-3 w-3" aria-hidden="true" />
            QNX Decision Engine
          </span>
          <span className="font-mono text-[10px] text-fv-muted">
            {qnx.decisions.filter((d) => d.status === 'Executed').length}/{qnx.decisions.length}{' '}
            Executed
          </span>
        </div>
        <div className="space-y-1.5">
          {qnx.decisions.map((dec) => (
            <div
              key={dec.id}
              className="rounded border border-fv-border/80 bg-[#0b0d11] px-2 py-1.5"
            >
              <div className="flex items-start justify-between gap-2">
                <span className="font-semibold text-fv-text">{dec.decision}</span>
                <span
                  className={`shrink-0 rounded border px-1.5 py-0.5 font-mono text-[9px] tabular-nums ${
                    dec.status === 'Executed'
                      ? 'border-emerald-700/60 bg-emerald-950/40 text-emerald-300'
                      : dec.status === 'Active'
                        ? 'border-amber-700/60 bg-amber-950/40 text-amber-200'
                        : 'border-fv-border bg-fv-secondary/40 text-fv-muted'
                  }`}
                >
                  {dec.confidencePct}% • {dec.status}
                </span>
              </div>
              <p className="mt-0.5 text-[10px] leading-snug text-fv-muted">
                <span className="font-semibold text-amber-200/80">Reason:</span> {dec.reason}
              </p>
            </div>
          ))}
        </div>
      </div>

      {/* 2. Sensor Fusion & World Model */}
      <div className="rounded border border-fv-border bg-[#101318] p-2.5">
        <div className="mb-1.5 flex items-center justify-between">
          <span className="flex items-center gap-1.5 font-mono text-[10px] font-semibold uppercase tracking-wider text-fv-muted">
            <Layers className="h-3 w-3 text-sky-400" aria-hidden="true" />
            Sensor Fusion (World Model)
          </span>
          <span className="font-mono text-[10px] font-semibold tabular-nums text-emerald-300">
            Fused {qnx.fusedWorldConfidencePct}%
          </span>
        </div>
        <div className="grid grid-cols-5 gap-1">
          {qnx.fusionChannels.map((ch) => (
            <div
              key={ch.channel}
              className="rounded border border-fv-border/70 bg-[#0b0d11] p-1.5 text-center"
            >
              <div className="truncate text-[9px] font-semibold uppercase text-fv-muted">
                {ch.channel}
              </div>
              <div className="mt-0.5 truncate font-mono text-[10px] text-fv-text">
                {ch.valueLabel}
              </div>
              <div className="font-mono text-[9px] tabular-nums text-amber-300">
                {ch.confidencePct}%
              </div>
            </div>
          ))}
        </div>
      </div>

      {/* 3. Risk Analysis */}
      <div className="rounded border border-fv-border bg-[#101318] p-2.5">
        <div className="mb-1.5 flex items-center justify-between">
          <span className="flex items-center gap-1.5 font-mono text-[10px] font-semibold uppercase tracking-wider text-fv-muted">
            <Activity className="h-3 w-3 text-red-400" aria-hidden="true" />
            Risk Analysis
          </span>
          <span
            className={`rounded border px-1.5 py-0.5 font-mono text-[9px] ${
              qnx.risk.hazardLevel === 'Critical' || qnx.risk.hazardLevel === 'High'
                ? 'border-red-700/70 bg-red-950/60 text-red-200'
                : qnx.risk.hazardLevel === 'Elevated'
                  ? 'border-amber-700/60 bg-amber-950/50 text-amber-200'
                  : 'border-emerald-700/60 bg-emerald-950/40 text-emerald-300'
            }`}
          >
            {qnx.risk.hazardLevel}
          </span>
        </div>
        <dl className="grid grid-cols-1 gap-1 text-[10px]">
          <div className="flex justify-between gap-2">
            <dt className="text-fv-muted">Critical Zones:</dt>
            <dd className="text-right font-mono text-red-200">
              {qnx.risk.criticalZones.join(', ')}
            </dd>
          </div>
          <div className="flex justify-between gap-2">
            <dt className="text-fv-muted">Safe Zones:</dt>
            <dd className="text-right font-mono text-emerald-300">
              {qnx.risk.safeZones.join(', ')}
            </dd>
          </div>
          <div className="flex justify-between gap-2">
            <dt className="text-fv-muted">Smoke Pred:</dt>
            <dd className="text-right text-fv-text">{qnx.risk.smokePrediction}</dd>
          </div>
          <div className="flex justify-between gap-2">
            <dt className="text-fv-muted">Fire Pred:</dt>
            <dd className="text-right text-amber-200">{qnx.risk.firePrediction}</dd>
          </div>
          <div className="flex justify-between gap-2">
            <dt className="text-fv-muted">Blocked:</dt>
            <dd className="text-right font-mono text-fv-text">
              {qnx.risk.blockedCorridors.length > 0 ? qnx.risk.blockedCorridors.join(', ') : 'None'}
            </dd>
          </div>
          <div className="flex justify-between gap-2">
            <dt className="text-fv-muted">Est. At-Risk:</dt>
            <dd className="font-mono tabular-nums text-amber-300">
              {qnx.risk.estimatedCasualties}
            </dd>
          </div>
        </dl>
      </div>

      {/* 4. Task Distribution */}
      <div className="rounded border border-fv-border bg-[#101318] p-2.5">
        <div className="mb-1.5 flex items-center justify-between">
          <span className="flex items-center gap-1.5 font-mono text-[10px] font-semibold uppercase tracking-wider text-fv-muted">
            <GitBranch className="h-3 w-3 text-emerald-400" aria-hidden="true" />
            Task Distribution
          </span>
          <span className="font-mono text-[10px] text-fv-muted">5 Subsystems</span>
        </div>
        <div className="space-y-1">
          {qnx.tasks.map((t) => (
            <div
              key={t.id}
              className="flex items-center justify-between gap-2 rounded border border-fv-border/60 bg-[#0b0d11] px-2 py-1 text-[10px]"
            >
              <div className="min-w-0">
                <span className="font-mono font-semibold text-fv-text">{t.unitType}:</span>{' '}
                <span className="text-fv-muted">{t.assignment}</span>
              </div>
              <span className="shrink-0 font-mono text-[9px] text-amber-300">{t.state}</span>
            </div>
          ))}
        </div>
      </div>

      {/* 5. Incoming Events */}
      <div className="rounded border border-fv-border bg-[#101318] p-2.5">
        <div className="mb-1.5 flex items-center justify-between">
          <span className="flex items-center gap-1.5 font-mono text-[10px] font-semibold uppercase tracking-wider text-fv-muted">
            <Radio className="h-3 w-3 text-amber-400" aria-hidden="true" />
            Incoming Events (9 Streams)
          </span>
        </div>
        <div className="max-h-36 space-y-1 overflow-y-auto pr-1">
          {qnx.incomingEvents.map((ev) => (
            <div
              key={ev.id}
              className="flex items-center justify-between gap-2 rounded border border-fv-border/50 bg-[#0b0d11] px-2 py-1 text-[10px]"
            >
              <div className="min-w-0 truncate">
                <span className="font-mono text-fv-muted">[{ev.timestamp}]</span>{' '}
                <span className="font-mono font-semibold text-fv-text">{ev.source}</span>{' '}
                <span className="text-fv-muted">{ev.message}</span>
              </div>
              <span
                className={`shrink-0 rounded border px-1 py-0.5 font-mono text-[9px] tabular-nums ${severityBadgeClass(ev.severity)}`}
              >
                {ev.confidencePct}%
              </span>
            </div>
          ))}
        </div>
      </div>

      {/* 6. Chronological Timeline */}
      <div className="rounded border border-fv-border bg-[#101318] p-2.5">
        <div className="mb-1.5 font-mono text-[10px] font-semibold uppercase tracking-wider text-fv-muted">
          Chronological Decision Timeline
        </div>
        <div className="max-h-32 space-y-1 overflow-y-auto pr-1">
          {qnx.timeline.map((item) => (
            <div
              key={`${item.timestamp}-${item.label}`}
              className="flex items-baseline gap-2 text-[10px]"
            >
              <span className="shrink-0 font-mono tabular-nums text-amber-300">
                {item.timestamp}
              </span>
              <span className="font-semibold text-fv-text">{item.label}</span>
              <span className="truncate text-fv-muted">— {item.detail}</span>
            </div>
          ))}
        </div>
      </div>

      {/* 7. System Health */}
      <div className="rounded border border-fv-border bg-[#101318] p-2.5">
        <div className="mb-1.5 flex items-center justify-between">
          <span className="flex items-center gap-1.5 font-mono text-[10px] font-semibold uppercase tracking-wider text-fv-muted">
            <ShieldCheck className="h-3 w-3 text-emerald-400" aria-hidden="true" />
            QNX System Health
          </span>
          <span className="font-mono text-[10px] text-emerald-300">
            {qnx.systemHealth.failoverStatus}
          </span>
        </div>
        <div className="grid grid-cols-4 gap-1 font-mono text-[10px] tabular-nums">
          <div className="rounded border border-fv-border/60 bg-[#0b0d11] px-1.5 py-1">
            <div className="text-[9px] text-fv-muted">CPU</div>
            <div>{qnx.systemHealth.cpuPct}%</div>
          </div>
          <div className="rounded border border-fv-border/60 bg-[#0b0d11] px-1.5 py-1">
            <div className="text-[9px] text-fv-muted">MEM</div>
            <div>{qnx.systemHealth.memoryMb} MB</div>
          </div>
          <div className="rounded border border-fv-border/60 bg-[#0b0d11] px-1.5 py-1">
            <div className="text-[9px] text-fv-muted">TASKS</div>
            <div>{qnx.systemHealth.activeTasks}</div>
          </div>
          <div className="rounded border border-fv-border/60 bg-[#0b0d11] px-1.5 py-1">
            <div className="text-[9px] text-fv-muted">SENSORS</div>
            <div>{qnx.systemHealth.sensorHealthPct}%</div>
          </div>
        </div>
        <div className="mt-1 flex items-center justify-between font-mono text-[9px] text-fv-muted">
          <span>{qnx.systemHealth.commLink}</span>
          <span>{qnx.systemHealth.faultTolerance}</span>
        </div>
      </div>
    </section>
  );
}
