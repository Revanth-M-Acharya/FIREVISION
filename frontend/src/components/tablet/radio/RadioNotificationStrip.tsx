import { Radio } from 'lucide-react';
import type { RadioNotificationItem } from '../../../director/radio/radioTypes';

interface RadioNotificationStripProps {
  readonly latestNotification: RadioNotificationItem | null;
  readonly unreadCount: number;
  readonly activeTab: 'map' | 'communications';
  readonly onOpenCommunications: () => void;
}

export function RadioNotificationStrip({
  latestNotification,
  unreadCount,
  activeTab,
  onOpenCommunications
}: RadioNotificationStripProps) {
  if (!latestNotification || activeTab === 'communications') {
    return null;
  }

  const isCritical =
    latestNotification.priority === 'CRITICAL' || latestNotification.priority === 'EMERGENCY';

  return (
    <div
      role="status"
      aria-label="Radio Dispatch Notification"
      className={`flex items-center justify-between gap-2 border-b px-3 py-1 font-mono text-[10px] ${
        isCritical
          ? 'border-red-700/70 bg-red-950/70 text-red-100'
          : 'border-amber-700/60 bg-[#17140d] text-amber-100'
      }`}
    >
      <div className="flex min-w-0 items-center gap-2">
        <Radio
          className={`h-3 w-3 shrink-0 ${isCritical ? 'animate-pulse text-red-400' : 'text-amber-400'}`}
          aria-hidden="true"
        />
        <span
          className={`shrink-0 rounded-sm border px-1 py-0.2 text-[8.5px] font-bold uppercase ${
            isCritical
              ? 'border-red-500 bg-red-900/80 text-red-100'
              : 'border-amber-500/70 bg-amber-950 text-amber-200'
          }`}
        >
          {latestNotification.label}
        </span>
        <span className="shrink-0 font-semibold text-gray-300">
          {latestNotification.missionTimeLabel} [{latestNotification.channel}]
        </span>
        <span className="truncate text-gray-100">{latestNotification.summary}</span>
      </div>

      <button
        type="button"
        onClick={onOpenCommunications}
        className="shrink-0 rounded-sm border border-[#323946] bg-[#14171f] px-2 py-0.5 text-[9px] font-semibold text-blue-300 hover:border-blue-500"
      >
        Open Comms {unreadCount > 0 ? `(${unreadCount})` : ''}
      </button>
    </div>
  );
}
