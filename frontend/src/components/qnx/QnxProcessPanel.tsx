import type { QnxCpuAndRealtimeMetrics } from './QnxCpuMonitor';
import type { QnxServiceProcessInfo } from './QnxProcessVisualizer';

interface QnxProcessPanelProps {
  readonly processes: readonly QnxServiceProcessInfo[];
  readonly cpu: QnxCpuAndRealtimeMetrics;
}

export function QnxProcessPanel({ processes, cpu }: QnxProcessPanelProps) {
  return (
    <div className="space-y-2.5 font-mono text-[9px]">
      {/* CPU Monitor */}
      <section
        aria-label="QNX CPU Monitor"
        className="rounded-sm border border-[#2b313d] bg-[#0e1218] p-2.5"
      >
        <div className="mb-1.5 border-b border-[#1f2633] pb-1 text-[10px] font-bold uppercase tracking-wider text-blue-300">
          CPU Core & Kernel Time Partition
        </div>
        <div className="grid grid-cols-2 gap-1.5 sm:grid-cols-3">
          <div className="rounded-sm border border-[#222833] bg-[#090c10] px-2 py-1">
            <div className="text-[8px] text-gray-400">CORE USAGE</div>
            <div className="font-bold text-white">{cpu.coreUsagePct}%</div>
          </div>
          <div className="rounded-sm border border-[#222833] bg-[#090c10] px-2 py-1">
            <div className="text-[8px] text-gray-400">KERNEL / USER</div>
            <div className="font-bold text-blue-200">
              {cpu.kernelTimePct}% / {cpu.userTimePct}%
            </div>
          </div>
          <div className="rounded-sm border border-[#222833] bg-[#090c10] px-2 py-1">
            <div className="text-[8px] text-gray-400">IDLE / IRQ LOAD</div>
            <div className="font-bold text-gray-200">
              {cpu.idlePct}% / {cpu.interruptLoadPct}%
            </div>
          </div>
        </div>
      </section>

      {/* Isolated User-Space Processes */}
      <section
        aria-label="QNX Process Visualizer"
        className="rounded-sm border border-[#2b313d] bg-[#0e1218] p-2.5"
      >
        <div className="mb-1.5 border-b border-[#1f2633] pb-1 text-[10px] font-bold uppercase tracking-wider text-blue-300">
          Microkernel Isolated Service Processes
        </div>
        <div className="space-y-1">
          {processes.map((p) => (
            <div
              key={p.pid}
              className="flex flex-wrap items-center justify-between gap-2 rounded-sm border border-[#222833] bg-[#090c10] px-2 py-1"
            >
              <div>
                <span className="text-gray-400">PID {p.pid} </span>
                <span className="font-bold text-white">{p.serviceName}</span>
              </div>
              <div className="flex items-center gap-2 text-gray-300">
                <span>PRI {p.priority}</span>
                <span>{p.memoryMb} MB</span>
                <span>IPC {p.ipcMessagesCount}</span>
                <span
                  className={`rounded-sm border px-1.5 py-0.5 text-[8px] font-bold ${
                    p.state === 'Running' || p.state === 'Recovered'
                      ? 'border-emerald-600/70 bg-emerald-950/50 text-emerald-300'
                      : p.state === 'Blocked'
                        ? 'border-orange-600/70 bg-orange-950/50 text-orange-300'
                        : 'border-blue-600/70 bg-blue-950/50 text-blue-200'
                  }`}
                >
                  {p.state}
                </span>
              </div>
            </div>
          ))}
        </div>
      </section>
    </div>
  );
}
