import type { ButtonHTMLAttributes, ReactNode } from 'react';

type CommandButtonTone = 'primary' | 'secondary' | 'success' | 'warning' | 'danger' | 'info';

interface CommandButtonProps extends ButtonHTMLAttributes<HTMLButtonElement> {
  readonly tone?: CommandButtonTone;
  readonly icon?: ReactNode;
}

const TONE_STYLES: Record<CommandButtonTone, string> = {
  primary: 'border-red-700/80 bg-fv-primary text-white hover:bg-red-800',
  secondary: 'border-fv-border bg-fv-secondary text-fv-text hover:border-amber-400/60',
  success: 'border-emerald-600/70 bg-emerald-950/50 text-emerald-200 hover:bg-emerald-900/60',
  warning: 'border-amber-500/80 bg-amber-600 text-black hover:bg-amber-500',
  danger: 'border-red-600/70 bg-red-950/60 text-red-200 hover:bg-red-900/60',
  info: 'border-sky-600/60 bg-sky-950/40 text-sky-200 hover:bg-sky-900/50'
};

export function CommandButton({
  tone = 'secondary',
  icon,
  children,
  className = '',
  type = 'button',
  ...rest
}: CommandButtonProps) {
  return (
    <button
      type={type}
      className={`fv-cmd-btn transition-all duration-150 active:scale-[0.98] focus-visible:outline-none focus-visible:ring-1 focus-visible:ring-amber-400/70 disabled:cursor-not-allowed disabled:opacity-45 ${TONE_STYLES[tone]} ${className}`}
      {...rest}
    >
      {icon}
      {children}
    </button>
  );
}
