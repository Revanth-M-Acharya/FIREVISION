import { ArrowRight, ShieldCheck } from 'lucide-react';
import type { QnxFaultIsolationState } from './QnxFaultIsolationEngine';
import type { QnxHealthMonitorMetrics } from './QnxHealthMonitor';

interface QnxFaultIsolationPanelProps {
  readonly health: QnxHealthMonitorMetrics;
  readonly faultIsolation: QnxFaultIsolationState;
}

export function QnxFaultIsolationPanel({ health, faultIsolation }: QnxFaultIsolationPanelProps) {
  const healthItems: readonly { label: string; value: string }[] = [
    { label: 'CPU %', value: `${health.cpuPct}%` },
    { label: 'Memory', value: `${health.memoryPct}%` },
    { label: 'Threads', value: `${health.threadCount}` },
    { label: 'Msg Queue', value: `${health.messageQueueDepth}` },
    { label: 'Scheduler', value: health.schedulerState },
    { label: 'Sensors', value: health.sensorHealthLabel },
    { label: 'Services', value: health.serviceHealthLabel },
    { label: 'Network', value: health.networkStatus },
    { label: 'Watchdog', value: health.watchdogStatus },
    { label: 'Heartbeat', value: health.heartbeatLabel }
  ];

  const badgeClass =
    health.overallColor === 'red'
      ? 'border-red-600 bg-red-950/60 text-red-200'
      : health.overallColor === 'yellow'
        ? 'border-orange-500 bg-orange-950/60 text-orange-200'
        : 'border-emerald-600 bg-emerald-950/60 text-emerald-200';

  return (
    <div className="space-y-2.5 font-mono text-[9px]">
      {/* Health Monitor */}
      <section
        aria-label="QNX Health Monitor"
        className="rounded-sm border border-[#2b313d] bg-[#0e1218] p-2.5"
      >
        <div className="mb-1.5 flex items-center justify-between border-b border-[#1f2633] pb-1 text-[10px]">
          <span className="font-bold uppercase tracking-wider text-blue-300">
            QNX System Health & Watchdog Monitor
          </span>
          <span
            className={`rounded-sm border px-1.5 py-0.5 text-[8px] font-bold uppercase ${badgeClass}`}
          >
            {health.overallColor.toUpperCase()}
          </span>
        </div>

        <div className="grid grid-cols-2 gap-1.5 sm:grid-cols-5">
          {healthItems.map((item) => (
            <div
              key={item.label}
              className="rounded-sm border border-[#222833] bg-[#090c10] px-2 py-1"
            >
              <div className="text-[8px] text-gray-400">{item.label}</div>
              <div className="truncate font-bold text-white">{item.value}</div>
            </div>
          ))}
        </div>
      </section>

      {/* Fault Isolation & Self-Healing Chain */}
      <section
        aria-label="QNX Fault Isolation Pipeline"
        className="rounded-sm border border-[#2b313d] bg-[#0e1218] p-2.5"
      >
        <div className="mb-1.5 flex items-center gap-1.5 border-b border-[#1f2633] pb-1 text-[10px] font-bold uppercase tracking-wider text-blue-300">
          <ShieldCheck className="h-3.5 w-3.5 text-emerald-400" aria-hidden="true" />
          Fault Isolation & Redundant Failover
        </div>

        <div className="mb-2 text-gray-200">
          Component: <strong className="text-orange-300">{faultIsolation.affectedComponent}</strong>{' '}
          • Fallback: <strong className="text-emerald-300">{faultIsolation.fallbackAction}</strong>
        </div>

        <div className="flex flex-wrap items-center gap-1.5">
          {faultIsolation.stages.map((s, idx) => (
            <div key={s.stage} className="flex items-center gap-1">
              <span
                className={`rounded-sm border px-2 py-1 text-[8px] font-bold ${
                  s.stage === faultIsolation.activeStage
                    ? 'border-blue-400 bg-[#142238] text-white'
                    : s.reached
                      ? 'border-emerald-700/70 bg-[#0d1813] text-emerald-300'
                      : 'border-[#222833] bg-[#090c10] text-gray-500'
                }`}
              >
                {s.stage}
              </span>
              {idx < faultIsolation.stages.length - 1 && (
                <ArrowRight className="h-3 w-3 text-gray-500" aria-hidden="true" />
              )}
            </div>
          ))}
        </div>

        <div className="mt-1.5 text-[8px] text-emerald-300">{faultIsolation.missionContinuity}</div>
      </section>
    </div>
  );
}
