import { AlertTriangle, CheckCircle2, CircleDot, Info, ShieldAlert } from 'lucide-react';

export type BadgeTone = 'primary' | 'danger' | 'warning' | 'success' | 'muted';

interface StatusBadgeProps {
  readonly tone: BadgeTone;
  readonly label: string;
  readonly className?: string;
}

const TONE_CLASSES: Record<BadgeTone, string> = {
  primary: 'border-fv-primary/60 bg-fv-primary/15 text-blue-200',
  danger: 'border-fv-danger/70 bg-fv-danger/20 text-red-200',
  warning: 'border-fv-warning/70 bg-fv-warning/20 text-amber-200',
  success: 'border-fv-success/70 bg-fv-success/20 text-emerald-200',
  muted: 'border-fv-border bg-fv-secondary text-fv-muted'
};

export function StatusBadge({ tone, label, className = '' }: StatusBadgeProps) {
  return (
    <span
      className={`inline-flex items-center gap-1 rounded border px-1.5 py-0.5 text-[11px] font-medium leading-tight ${TONE_CLASSES[tone]} ${className}`}
    >
      {tone === 'danger' && <ShieldAlert className="h-3 w-3 shrink-0" aria-hidden="true" />}
      {tone === 'warning' && <AlertTriangle className="h-3 w-3 shrink-0" aria-hidden="true" />}
      {tone === 'success' && <CheckCircle2 className="h-3 w-3 shrink-0" aria-hidden="true" />}
      {tone === 'primary' && <CircleDot className="h-3 w-3 shrink-0" aria-hidden="true" />}
      {tone === 'muted' && <Info className="h-3 w-3 shrink-0" aria-hidden="true" />}
      <span>{label}</span>
    </span>
  );
}
