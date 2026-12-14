import type { ReactNode } from 'react';

interface DataTableShellProps {
  readonly ariaLabel: string;
  readonly children: ReactNode;
  readonly className?: string;
}

export function DataTableShell({ ariaLabel, children, className = '' }: DataTableShellProps) {
  return (
    <div
      className={`table-wrapper fv-subcard overflow-x-auto ${className}`}
      tabIndex={0}
      role="region"
      aria-label={ariaLabel}
    >
      {children}
    </div>
  );
}
