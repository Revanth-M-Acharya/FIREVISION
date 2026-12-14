interface TimelineRowProps {
  readonly timestamp: string;
  readonly label: string;
  readonly detail?: string;
  readonly reached?: boolean;
  readonly className?: string;
}

export function TimelineRow({
  timestamp,
  label,
  detail,
  reached = true,
  className = ''
}: TimelineRowProps) {
  return (
    <div
      className={`fv-timeline-row transition-opacity duration-300 ${
        reached ? 'opacity-100' : 'opacity-35'
      } ${className}`}
    >
      <span className="shrink-0 font-mono tabular-nums text-amber-300">{timestamp}</span>
      <span className={reached ? 'font-semibold text-fv-text' : 'text-fv-muted'}>{label}</span>
      {detail ? <span className="truncate text-fv-muted">— {detail}</span> : null}
    </div>
  );
}
