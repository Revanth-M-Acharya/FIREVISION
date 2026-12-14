import type { ReactNode } from 'react';

interface PanelProps {
  readonly children: ReactNode;
  readonly variant?: 'card' | 'glass' | 'subcard';
  readonly className?: string;
  readonly ariaLabel?: string;
}

export function Panel({ children, variant = 'card', className = '', ariaLabel }: PanelProps) {
  const baseClass =
    variant === 'glass' ? 'fv-glass' : variant === 'subcard' ? 'fv-subcard' : 'fv-card';
  return (
    <section
      aria-label={ariaLabel}
      className={`${baseClass} transition-colors duration-200 ${className}`}
    >
      {children}
    </section>
  );
}

interface PanelHeaderProps {
  readonly title: string;
  readonly icon?: ReactNode;
  readonly right?: ReactNode;
  readonly className?: string;
}

export function PanelHeader({ title, icon, right, className = '' }: PanelHeaderProps) {
  return (
    <div
      className={`flex items-center justify-between gap-2 border-b border-white/[0.06] pb-2 ${className}`}
    >
      <div className="flex min-w-0 items-center gap-1.5">
        {icon}
        <h2 className="fv-card-header truncate">{title}</h2>
      </div>
      {right ? <div className="shrink-0">{right}</div> : null}
    </div>
  );
}

interface PanelFooterProps {
  readonly children: ReactNode;
  readonly className?: string;
}

export function PanelFooter({ children, className = '' }: PanelFooterProps) {
  return (
    <div
      className={`mt-2 flex items-center justify-between gap-2 border-t border-white/[0.06] pt-2 text-[10px] text-fv-muted ${className}`}
    >
      {children}
    </div>
  );
}
