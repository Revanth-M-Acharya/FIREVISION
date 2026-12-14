import type { QnxCpuAndRealtimeMetrics } from './QnxCpuMonitor';

interface QnxRealtimeMetricsProps {
  readonly metrics: QnxCpuAndRealtimeMetrics;
}

export function QnxRealtimeMetrics({ metrics }: QnxRealtimeMetricsProps) {
  const rows: readonly { label: string; value: string }[] = [
    { label: 'Decision Latency', value: `${metrics.decisionLatencyMs} ms` },
    { label: 'Sensor Latency', value: `${metrics.sensorLatencyMs} ms` },
    { label: 'IPC Latency', value: `${metrics.ipcLatencyUs} µs` },
    { label: 'Mission Update Time', value: `${metrics.missionUpdateTimeMs} ms` },
    { label: 'Rendering Time', value: `${metrics.renderingTimeMs} ms` },
    { label: 'StoryClock Tick', value: `${metrics.storyClockTick}` },
    { label: 'Synchronization State', value: metrics.synchronizationState },
    { label: 'Target FPS / Actual FPS', value: `${metrics.targetFps} / ${metrics.actualFps}` },
    { label: 'Update Frequency', value: `${metrics.updateFrequencyHz} Hz` },
    { label: 'Scheduler Tick Rate', value: `${metrics.schedulingFreqHz} Hz` }
  ];

  return (
    <section
      aria-label="QNX Real-Time Performance Metrics"
      className="rounded-sm border border-[#2b313d] bg-[#0e1218] p-2.5 font-mono text-[9px]"
    >
      <div className="mb-1.5 border-b border-[#1f2633] pb-1 text-[10px] font-bold uppercase tracking-wider text-blue-300">
        Deterministic Real-Time Telemetry Metrics
      </div>
      <div className="grid grid-cols-2 gap-1.5 sm:grid-cols-5">
        {rows.map((r) => (
          <div key={r.label} className="rounded-sm border border-[#222833] bg-[#090c10] px-2 py-1">
            <div className="text-[8px] text-gray-400">{r.label}</div>
            <div className="font-bold text-white">{r.value}</div>
          </div>
        ))}
      </div>
    </section>
  );
}
