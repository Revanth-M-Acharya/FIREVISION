import type { EvaluatedMissionObjective, MissionTimelineNode } from './missionTypes';

interface MissionTimelineProps {
  readonly timeline: readonly MissionTimelineNode[];
  readonly priorityQueue: readonly EvaluatedMissionObjective[];
}

export function MissionTimeline({ timeline, priorityQueue }: MissionTimelineProps) {
  const past = timeline.filter((n) => n.phaseBucket === 'Past');
  const current = timeline.filter((n) => n.phaseBucket === 'Current');
  const future = timeline.filter((n) => n.phaseBucket === 'Future');

  return (
    <div className="space-y-2.5 font-mono">
      {/* Priority Queue */}
      <section className="rounded-sm border border-[#2b313d] bg-[#101319] p-2.5">
        <div className="mb-1.5 flex items-center justify-between border-b border-[#1f242e] pb-1 text-[10px]">
          <span className="font-bold uppercase tracking-wider text-gray-200">
            Active Priority Queue
          </span>
          <span className="text-[8px] text-gray-400">{priorityQueue.length} QUEUED</span>
        </div>

        {priorityQueue.length === 0 ? (
          <div className="text-[9px] text-gray-400">No active objectives pending execution.</div>
        ) : (
          <ol className="space-y-1 text-[9px]">
            {priorityQueue.slice(0, 5).map((item, idx) => (
              <li
                key={item.id}
                className="flex items-center justify-between gap-2 rounded-sm border border-[#222833] bg-[#0b0d12] px-2 py-1"
              >
                <span className="truncate font-bold text-gray-100">
                  {idx + 1}. {item.title}
                </span>
                <span className="shrink-0 text-[8px] text-amber-300">{item.priority}</span>
              </li>
            ))}
          </ol>
        )}
      </section>

      {/* Past / Current / Future 3-Column Timeline */}
      <section className="rounded-sm border border-[#2b313d] bg-[#101319] p-2.5">
        <div className="mb-1.5 border-b border-[#1f242e] pb-1 text-[10px] font-bold uppercase tracking-wider text-gray-200">
          Mission Sequence (Past • Current • Future)
        </div>

        <div className="grid grid-cols-1 gap-2 sm:grid-cols-3 text-[9px]">
          <div className="rounded-sm border border-[#222833] bg-[#0b0d12] p-2">
            <div className="mb-1 font-bold uppercase text-emerald-300">Past ({past.length})</div>
            <ul className="space-y-1">
              {past.map((n) => (
                <li key={n.objectiveId} className="truncate text-gray-300">
                  [{n.status}] {n.title}
                </li>
              ))}
              {past.length === 0 && <li className="text-gray-500">None yet</li>}
            </ul>
          </div>

          <div className="rounded-sm border border-blue-700/60 bg-[#0d131d] p-2">
            <div className="mb-1 font-bold uppercase text-blue-300">Current ({current.length})</div>
            <ul className="space-y-1">
              {current.map((n) => (
                <li key={n.objectiveId} className="truncate text-white">
                  [{n.progressPct}%] {n.title}
                </li>
              ))}
              {current.length === 0 && <li className="text-gray-500">None active</li>}
            </ul>
          </div>

          <div className="rounded-sm border border-[#222833] bg-[#0b0d12] p-2">
            <div className="mb-1 font-bold uppercase text-gray-400">Future ({future.length})</div>
            <ul className="space-y-1">
              {future.map((n) => (
                <li key={n.objectiveId} className="truncate text-gray-400">
                  [LOCKED] {n.title}
                </li>
              ))}
              {future.length === 0 && <li className="text-gray-500">End of sequence</li>}
            </ul>
          </div>
        </div>
      </section>
    </div>
  );
}
