import type { AssignmentQueueState, TeamAssignmentItem } from '../tabletTeamModels';

interface AssignmentsPanelProps {
  readonly assignments: readonly TeamAssignmentItem[];
}

const STATE_STYLE: Readonly<Record<AssignmentQueueState, string>> = {
  'Current Assignment': 'border-blue-600/80 bg-blue-950/70 text-blue-200',
  'Upcoming Assignment': 'border-[#323946] bg-[#161920] text-gray-200',
  'Completed Assignment': 'border-emerald-700/80 bg-emerald-950/70 text-emerald-300',
  Waiting: 'border-amber-700/70 bg-amber-950/50 text-amber-300',
  Delayed: 'border-red-700/80 bg-red-950/70 text-red-300',
  Cancelled: 'border-[#2b313d] bg-[#0d0f14] text-gray-500 line-through'
};

export function AssignmentsPanel({ assignments }: AssignmentsPanelProps) {
  return (
    <section
      aria-label="Assignment Queue (Read-Only)"
      className="flex min-h-[340px] flex-1 flex-col bg-[#0c0e12] text-[10px]"
    >
      <div className="flex items-center justify-between border-b border-[#2b313d] bg-[#111318] px-3 py-1.5">
        <span className="font-semibold uppercase tracking-wider text-gray-200">
          Team Assignment Queue (Read-Only)
        </span>
        <span className="font-mono text-[9px] text-amber-400">
          Modifications unlock in Phase 12.5
        </span>
      </div>

      <div className="flex-1 overflow-y-auto p-2.5">
        <div className="grid grid-cols-1 gap-2">
          {assignments.map((asg) => (
            <div key={asg.id} className="rounded-sm border border-[#252a35] bg-[#101319] p-2.5">
              <div className="flex flex-wrap items-center justify-between gap-2 font-mono text-[9.5px]">
                <div className="flex items-center gap-2">
                  <span className="rounded-sm bg-[#19202e] px-1.5 py-0.5 font-bold text-blue-300">
                    {asg.team}
                  </span>
                  <span className="font-semibold text-white">{asg.title}</span>
                </div>
                <span
                  className={`rounded-sm border px-1.5 py-0.5 text-[8.5px] font-bold ${STATE_STYLE[asg.queueState]}`}
                >
                  {asg.queueState}
                </span>
              </div>

              <div className="mt-1.5 flex items-center justify-between font-mono text-[9px] text-gray-400">
                <span>
                  Floor {asg.floorId} • {asg.zone} • Priority: {asg.priority}
                </span>
                <span className="text-gray-200">{asg.progressPct}%</span>
              </div>
              <div className="mt-1 h-1 w-full overflow-hidden rounded-sm bg-[#1b202a]">
                <div
                  className={`h-full ${
                    asg.queueState === 'Completed Assignment'
                      ? 'bg-emerald-500'
                      : asg.queueState === 'Delayed'
                        ? 'bg-red-500'
                        : 'bg-blue-500'
                  }`}
                  style={{ width: `${asg.progressPct}%` }}
                />
              </div>
            </div>
          ))}
        </div>
      </div>
    </section>
  );
}
