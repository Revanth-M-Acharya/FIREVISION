import { ArrowRight } from 'lucide-react';
import type { QnxMessageFlowState } from './QnxMessageFlowEngine';

interface QnxMessageFlowPanelProps {
  readonly messageFlow: QnxMessageFlowState;
}

export function QnxMessageFlowPanel({ messageFlow }: QnxMessageFlowPanelProps) {
  return (
    <div className="space-y-2.5 font-mono text-[9px]">
      {/* Microkernel Blocks */}
      <section
        aria-label="QNX Microkernel Blocks"
        className="rounded-sm border border-[#2b313d] bg-[#0e1218] p-2.5"
      >
        <div className="mb-1.5 border-b border-[#1f2633] pb-1 text-[10px] font-bold uppercase tracking-wider text-blue-300">
          QNX Microkernel Architecture Blocks
        </div>
        <div className="grid grid-cols-2 gap-1.5 sm:grid-cols-4">
          {messageFlow.microkernelBlocks.map((b) => (
            <div
              key={b.id}
              className={`rounded-sm border px-2 py-1.5 text-center font-bold transition-colors ${
                b.active
                  ? 'border-blue-400 bg-[#142238] text-white'
                  : 'border-[#222833] bg-[#090c10] text-gray-400'
              }`}
            >
              {b.label}
            </div>
          ))}
        </div>
      </section>

      {/* Live IPC SEND / RECEIVE / REPLY Hop Chain */}
      <section
        aria-label="QNX IPC Message Passing"
        className="rounded-sm border border-[#2b313d] bg-[#0e1218] p-2.5"
      >
        <div className="mb-1.5 border-b border-[#1f2633] pb-1 text-[10px] font-bold uppercase tracking-wider text-blue-300">
          Synchronous IPC Pipeline (SEND → RECEIVE → REPLY)
        </div>
        <div className="flex flex-wrap items-center gap-1.5">
          {messageFlow.hops.map((hop, idx) => (
            <div key={hop.id} className="flex items-center gap-1">
              <div
                className={`rounded-sm border px-2 py-1 ${
                  hop.active
                    ? 'border-orange-400 bg-[#22160c] text-white'
                    : 'border-[#222833] bg-[#090c10] text-gray-300'
                }`}
              >
                <div className="font-bold">{hop.nodeName}</div>
                <div className="text-[8px] text-blue-300">
                  {hop.verb} ({hop.latencyUs}µs)
                </div>
              </div>
              {idx < messageFlow.hops.length - 1 && (
                <ArrowRight className="h-3 w-3 text-blue-400" aria-hidden="true" />
              )}
            </div>
          ))}
        </div>
      </section>
    </div>
  );
}
