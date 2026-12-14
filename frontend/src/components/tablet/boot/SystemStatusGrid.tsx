import { CheckCircle2 } from 'lucide-react';
import { BOOT_STATUS_CARDS } from './BootAnimationController';

interface SystemStatusGridProps {
  readonly visibleCount: number;
}

export function SystemStatusGrid({ visibleCount }: SystemStatusGridProps) {
  return (
    <div aria-label="QNX System Status Verification" className="space-y-2 font-mono">
      <div className="border-b border-[#1f2633] pb-1 text-[10px] font-bold uppercase tracking-wider text-emerald-300">
        QNX Subsystem Health Verification
      </div>

      <div className="grid grid-cols-2 gap-1.5 sm:grid-cols-4">
        {BOOT_STATUS_CARDS.map((card, idx) => {
          const revealed = idx < visibleCount;
          return (
            <div
              key={card.id}
              className={`rounded-sm border px-2 py-1.5 text-[9px] transition-opacity duration-150 ${
                revealed
                  ? 'border-emerald-700/70 bg-[#0d1612] opacity-100'
                  : 'border-[#1d222c] bg-[#0b0d12] opacity-25'
              }`}
            >
              <div className="flex items-center justify-between gap-1">
                <CheckCircle2
                  className={`h-3 w-3 shrink-0 ${revealed ? 'text-emerald-400' : 'text-gray-600'}`}
                  aria-hidden="true"
                />
                <span
                  className={`text-[8px] font-bold ${
                    revealed ? 'text-emerald-300' : 'text-gray-600'
                  }`}
                >
                  {revealed ? card.status : 'WAIT'}
                </span>
              </div>
              <div className="mt-1 truncate font-bold text-gray-100">{card.system}</div>
            </div>
          );
        })}
      </div>
    </div>
  );
}
