type ProgressTone = 'success' | 'warning' | 'danger' | 'info' | 'accent';

interface ProgressBarProps {
  readonly valuePct: number;
  readonly tone?: ProgressTone;
  readonly ariaLabel?: string;
  readonly className?: string;
}

const FILL_CLASS: Record<ProgressTone, string> = {
  success: 'bg-emerald-500',
  warning: 'bg-amber-500',
  danger: 'bg-red-500',
  info: 'bg-sky-500',
  accent: 'bg-amber-400'
};

export function ProgressBar({
  valuePct,
  tone = 'accent',
  ariaLabel,
  className = ''
}: ProgressBarProps) {
  const clamped = Math.max(0, Math.min(100, valuePct));
  return (
    <div className={`fv-progress-track ${className}`} aria-label={ariaLabel}>
      <div className={`fv-progress-fill ${FILL_CLASS[tone]}`} style={{ width: `${clamped}%` }} />
    </div>
  );
}
