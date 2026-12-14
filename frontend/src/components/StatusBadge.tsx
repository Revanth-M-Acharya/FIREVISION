import { AlertTriangle, CheckCircle2, CircleDot, Info, ShieldAlert } from 'lucide-react';

export type BadgeTone = 'primary' | 'info' | 'danger' | 'warning' | 'success' | 'muted';

interface StatusBadgeProps {
  readonly tone: BadgeTone;
  readonly label: string;
  readonly className?: string;
}

const TONE_CLASSES: Record<BadgeTone, string> = {
  primary: 'border-red-800/70 bg-red-950/60 text-red-100',
  info: 'border-blue-700/60 bg-blue-950/50 text-blue-200',
  danger: 'border-red-600/70 bg-red-950/75 text-red-100',
  warning: 'border-amber-600/60 bg-amber-950/55 text-amber-200',
  success: 'border-emerald-700/60 bg-emerald-950/50 text-emerald-200',
  muted: 'border-fv-border bg-fv-secondary/90 text-fv-muted'
};

export function StatusBadge({ tone, label, className = '' }: StatusBadgeProps) {
  return (
    <span
      className={`inline-flex items-center gap-1 rounded border px-1.5 py-0.5 text-[11px] font-medium leading-tight tracking-wide transition-colors duration-200 ${TONE_CLASSES[tone]} ${className}`}
    >
      {tone === 'danger' && <ShieldAlert className="h-3 w-3 shrink-0" aria-hidden="true" />}
      {tone === 'warning' && <AlertTriangle className="h-3 w-3 shrink-0" aria-hidden="true" />}
      {tone === 'success' && <CheckCircle2 className="h-3 w-3 shrink-0" aria-hidden="true" />}
      {tone === 'primary' && <CircleDot className="h-3 w-3 shrink-0" aria-hidden="true" />}
      {(tone === 'muted' || tone === 'info') && (
        <Info className="h-3 w-3 shrink-0" aria-hidden="true" />
      )}
      <span>{label}</span>
    </span>
  );
}
