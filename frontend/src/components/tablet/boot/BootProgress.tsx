import { BOOT_PROGRESS_ITEMS } from './BootAnimationController';

interface BootProgressProps {
  readonly percentages: readonly number[];
}

export function BootProgress({ percentages }: BootProgressProps) {
  return (
    <div aria-label="QNX Subsystem Load Progress" className="space-y-2 font-mono text-[10px]">
      <div className="border-b border-[#1f2633] pb-1 text-[10px] font-bold uppercase tracking-wider text-blue-300">
        Loading Tactical Subsystems
      </div>

      <div className="space-y-1.5">
        {BOOT_PROGRESS_ITEMS.map((item, idx) => {
          const pct = percentages[idx] ?? 0;
          return (
            <div key={item.id} className="space-y-0.5">
              <div className="flex items-center justify-between text-[9px]">
                <span className="text-gray-200">{item.label}</span>
                <span className={pct >= 100 ? 'font-bold text-emerald-300' : 'text-blue-300'}>
                  {pct}%
                </span>
              </div>
              <div className="h-2 w-full overflow-hidden rounded-sm border border-[#222833] bg-[#0b0d12]">
                <div
                  className={`h-full transition-all duration-100 ${
                    pct >= 100 ? 'bg-emerald-500' : 'bg-blue-500'
                  }`}
                  style={{ width: `${pct}%` }}
                />
              </div>
            </div>
          );
        })}
      </div>
    </div>
  );
}
