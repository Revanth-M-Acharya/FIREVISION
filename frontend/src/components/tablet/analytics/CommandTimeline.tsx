import { ArrowRight } from 'lucide-react';
import type { ConsequenceChainNode } from './ConsequenceEngine';

interface CommandTimelineProps {
  readonly timeline: readonly ConsequenceChainNode[];
}

export function CommandTimeline({ timeline }: CommandTimelineProps) {
  return (
    <section
      aria-label="Command Consequence Timeline"
      className="rounded-sm border border-[#2b313d] bg-[#101319] p-2.5 font-mono"
    >
      <div className="mb-1.5 border-b border-[#1f242e] pb-1 text-[10px] font-bold uppercase tracking-wider text-gray-200">
        Linked Command Consequence Timeline (Decision → Consequence → Outcome → Mission Effect)
      </div>

      <div className="space-y-1.5">
        {timeline.map((node) => (
          <div
            key={node.id}
            className="rounded-sm border border-[#222833] bg-[#0b0d12] p-2 text-[9px]"
          >
            <div className="flex flex-wrap items-center justify-between gap-2 font-bold text-gray-100">
              <span>
                [{node.timestampLabel}] {node.decision}
              </span>
              <span className={node.positive ? 'text-emerald-300' : 'text-red-300'}>
                {node.outcome}
              </span>
            </div>
            <div className="mt-1 flex flex-wrap items-center gap-1.5 text-gray-300">
              <span>{node.consequence}</span>
              <ArrowRight className="h-3 w-3 text-blue-400" aria-hidden="true" />
              <span className="text-blue-200">{node.missionEffect}</span>
            </div>
          </div>
        ))}
      </div>
    </section>
  );
}
