import type { QnxSensorTimelineEvent } from './QnxSensorTimeline';

interface QnxSensorTimelinePanelProps {
  readonly events: readonly QnxSensorTimelineEvent[];
  readonly onHighlightRoom?: (roomId: number | null, floorId: number) => void;
}

export function QnxSensorTimelinePanel({ events, onHighlightRoom }: QnxSensorTimelinePanelProps) {
  return (
    <section
      aria-label="QNX Sensor Event Timeline"
      className="rounded-sm border border-[#2b313d] bg-[#0e1218] p-2.5 font-mono text-[9px]"
    >
      <div className="mb-1.5 flex items-center justify-between border-b border-[#1f2633] pb-1 text-[10px]">
        <span className="font-bold uppercase tracking-wider text-blue-300">
          Deterministic Sensor Timeline (Left → Right)
        </span>
        <span className="text-[8px] text-gray-400">SELECT EVENT TO HIGHLIGHT ROOM</span>
      </div>

      <div className="flex gap-2 overflow-x-auto pb-1">
        {events.map((ev) => (
          <button
            key={ev.id}
            type="button"
            onClick={() => onHighlightRoom?.(ev.roomId, ev.floorId)}
            className={`min-w-[165px] shrink-0 rounded-sm border p-2 text-left transition-colors hover:border-blue-400 ${
              ev.severity === 'CRITICAL'
                ? 'border-orange-600/80 bg-[#1c100b] text-orange-100'
                : ev.severity === 'WARNING'
                  ? 'border-amber-600/60 bg-[#15120b] text-amber-100'
                  : 'border-[#222833] bg-[#090c10] text-gray-200'
            }`}
          >
            <div className="flex items-center justify-between font-bold">
              <span>{ev.sensorType}</span>
              <span className="text-blue-300">{ev.timestampLabel}</span>
            </div>
            <div className="mt-1 text-[8px] opacity-90">{ev.summary}</div>
          </button>
        ))}
      </div>
    </section>
  );
}
