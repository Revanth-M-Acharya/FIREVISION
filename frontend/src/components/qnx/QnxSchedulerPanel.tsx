import { Cpu } from 'lucide-react';
import type { QnxSchedulerSnapshot } from './QnxSchedulerEngine';

interface QnxSchedulerPanelProps {
  readonly scheduler: QnxSchedulerSnapshot;
}

export function QnxSchedulerPanel({ scheduler }: QnxSchedulerPanelProps) {
  const { priorityState } = scheduler;

  return (
    <section
      aria-label="QNX Real-Time Scheduler"
      className="rounded-sm border border-[#2b313d] bg-[#0e1218] p-2.5 font-mono text-[9px]"
    >
      <div className="mb-2 flex flex-wrap items-center justify-between gap-2 border-b border-[#1f2633] pb-1 text-[10px]">
        <div className="flex items-center gap-1.5 font-bold uppercase tracking-wider text-blue-300">
          <Cpu className="h-3.5 w-3.5 text-blue-400" aria-hidden="true" />
          QNX Neutrino Priority Scheduler ({scheduler.schedulingFreqHz} Hz)
        </div>
        <div className="flex items-center gap-1.5">
          {scheduler.dispatcherPreemption && (
            <span className="rounded-sm border border-orange-500/80 bg-orange-950/60 px-1.5 py-0.5 text-[8px] font-bold text-orange-300">
              DISPATCHER PREEMPTION
            </span>
          )}
          {priorityState.priorityBoostActive && (
            <span className="rounded-sm border border-blue-500/80 bg-blue-950/60 px-1.5 py-0.5 text-[8px] font-bold text-blue-200">
              PRIORITY BOOST
            </span>
          )}
        </div>
      </div>

      {/* Queue Summary */}
      <div className="mb-2 grid grid-cols-3 gap-1.5 sm:grid-cols-6">
        <div className="rounded-sm border border-[#222833] bg-[#090c10] px-2 py-1">
          <div className="text-[8px] text-gray-400">CPU CORE</div>
          <div className="font-bold text-white">CORE {scheduler.cpuCoreId}</div>
        </div>
        <div className="rounded-sm border border-[#222833] bg-[#090c10] px-2 py-1">
          <div className="text-[8px] text-gray-400">RUNNING</div>
          <div className="font-bold text-emerald-300">{priorityState.runningQueueCount}</div>
        </div>
        <div className="rounded-sm border border-[#222833] bg-[#090c10] px-2 py-1">
          <div className="text-[8px] text-gray-400">READY</div>
          <div className="font-bold text-blue-300">{priorityState.readyQueueCount}</div>
        </div>
        <div className="rounded-sm border border-[#222833] bg-[#090c10] px-2 py-1">
          <div className="text-[8px] text-gray-400">BLOCKED</div>
          <div className="font-bold text-orange-300">{priorityState.blockedQueueCount}</div>
        </div>
        <div className="rounded-sm border border-[#222833] bg-[#090c10] px-2 py-1">
          <div className="text-[8px] text-gray-400">INTERRUPT</div>
          <div className="font-bold text-white">
            {scheduler.interruptActive ? 'IRQ ACTIVE' : 'NOMINAL'}
          </div>
        </div>
        <div className="rounded-sm border border-[#222833] bg-[#090c10] px-2 py-1">
          <div className="text-[8px] text-gray-400">TASK SWITCHES</div>
          <div className="font-bold text-white">{scheduler.taskSwitchCount}</div>
        </div>
      </div>

      {/* Priority Bands 255 -> 50 */}
      <div className="space-y-1">
        {priorityState.bands.map((b) => (
          <div
            key={b.priority}
            className={`flex flex-wrap items-center justify-between gap-2 rounded-sm border px-2 py-1 ${
              b.queueState === 'RUNNING'
                ? 'border-blue-500 bg-[#121c2e] text-white'
                : 'border-[#222833] bg-[#090c10] text-gray-300'
            }`}
          >
            <div className="flex items-center gap-2">
              <span className="w-12 font-bold text-blue-300">PRI {b.priority}</span>
              <span className="font-bold">{b.threadName}</span>
              <span className="text-[8px] text-gray-400">({b.subsystem})</span>
            </div>
            <div className="flex items-center gap-1.5">
              {b.preempted && (
                <span className="text-[8px] font-bold text-orange-300">PREEMPTED</span>
              )}
              <span
                className={`rounded-sm border px-1.5 py-0.5 text-[8px] font-bold ${
                  b.queueState === 'RUNNING'
                    ? 'border-emerald-500/70 bg-emerald-950/60 text-emerald-300'
                    : b.queueState === 'READY'
                      ? 'border-blue-600/70 bg-blue-950/50 text-blue-200'
                      : 'border-orange-700/70 bg-orange-950/50 text-orange-300'
                }`}
              >
                {b.queueState}
              </span>
            </div>
          </div>
        ))}
      </div>
    </section>
  );
}
