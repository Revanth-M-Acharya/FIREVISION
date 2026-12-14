import type { ReactNode } from 'react';

type MetricTone = 'default' | 'danger' | 'warning' | 'success' | 'info' | 'accent';

interface MetricCardProps {
  readonly label: string;
  readonly value: string | number;
  readonly unit?: string;
  readonly icon?: ReactNode;
  readonly tone?: MetricTone;
  readonly className?: string;
}

const TONE_CLASS: Record<MetricTone, string> = {
  default: 'text-fv-text',
  danger: 'text-red-400',
  warning: 'text-amber-400',
  success: 'text-emerald-400',
  info: 'text-sky-400',
  accent: 'text-amber-300'
};

export function MetricCard({
  label,
  value,
  unit,
  icon,
  tone = 'default',
  className = ''
}: MetricCardProps) {
  return (
    <div
      className={`fv-subcard px-2.5 py-2 tabular-nums transition-colors duration-150 hover:border-white/[0.12] ${className}`}
    >
      <div className="flex items-center justify-between gap-1 text-[10px] uppercase tracking-wider text-fv-muted">
        <span className="truncate">{label}</span>
        {icon}
      </div>
      <div className={`fv-type-metric mt-1 ${TONE_CLASS[tone]}`}>
        {value}
        {unit ? <span className="ml-0.5 text-[11px] font-normal text-fv-muted">{unit}</span> : null}
      </div>
    </div>
  );
}
