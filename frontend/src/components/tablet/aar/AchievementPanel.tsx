import { Award } from 'lucide-react';
import type { MissionBadgeItem } from './AwardEngine';

interface AchievementPanelProps {
  readonly badges: readonly MissionBadgeItem[];
}

export function AchievementPanel({ badges }: AchievementPanelProps) {
  const unlockedCount = badges.filter((b) => b.unlocked).length;

  return (
    <section className="rounded-sm border border-[#2b313d] bg-[#101319] p-2.5 font-mono">
      <div className="mb-1.5 flex items-center justify-between border-b border-[#1f242e] pb-1 text-[10px]">
        <div className="flex items-center gap-1.5 font-bold uppercase tracking-wider text-gray-200">
          <Award className="h-3.5 w-3.5 text-amber-400" aria-hidden="true" />
          Mission Achievement Badges
        </div>
        <span className="text-[9px] text-amber-300">
          {unlockedCount} / {badges.length} UNLOCKED
        </span>
      </div>

      <div className="grid grid-cols-1 gap-1.5 sm:grid-cols-2">
        {badges.map((b) => (
          <div
            key={b.id}
            className={`rounded-sm border px-2 py-1.5 text-[9px] ${
              b.unlocked
                ? 'border-amber-500/80 bg-[#19150b] text-amber-100'
                : 'border-[#222833] bg-[#0b0d12] text-gray-500 opacity-75'
            }`}
          >
            <div className="flex items-center justify-between font-bold">
              <span>{b.title}</span>
              <span className="text-[8px] uppercase">{b.unlocked ? 'AWARDED' : 'LOCKED'}</span>
            </div>
            <div className="mt-0.5 text-[8px] opacity-90">{b.criteria}</div>
          </div>
        ))}
      </div>
    </section>
  );
}
