import type { ReactNode } from 'react';
import { NavLink } from 'react-router-dom';
import {
  Activity,
  BarChart3,
  BookOpen,
  Flame,
  HardDrive,
  Info,
  Settings,
  ShieldCheck
} from 'lucide-react';
import { StatusBadge } from '../components/StatusBadge';
import { useKeyboardShortcuts } from '../hooks/useKeyboardShortcuts';
import type { DigitalTwinSnapshot } from '../types/snapshot';
import { ReplayTimelineBar } from '../widgets/ReplayTimelineBar';

interface CommandShellProps {
  readonly snapshot: DigitalTwinSnapshot;
  readonly gatewayWarning?: string;
  readonly children: ReactNode;
}

const NAV_ITEMS = [
  { to: '/', label: 'Command Center', icon: Activity },
  { to: '/blackbox', label: 'Black Box', icon: HardDrive },
  { to: '/analytics', label: 'Analytics', icon: BarChart3 },
  { to: '/guide', label: 'Guide', icon: BookOpen },
  { to: '/settings', label: 'Settings', icon: Settings },
  { to: '/about', label: 'About', icon: Info }
] as const;

export function CommandShell({ snapshot, gatewayWarning, children }: CommandShellProps) {
  useKeyboardShortcuts(snapshot.building.floors.map((f) => f.id));

  const feedTone =
    snapshot.feedStatus === 'Nominal'
      ? 'success'
      : snapshot.feedStatus === 'Degraded'
        ? 'warning'
        : 'danger';

  return (
    <div className="flex h-screen flex-col overflow-hidden bg-fv-bg text-fv-text">
      <a href="#main-content" className="skip-link visually-hidden">
        Skip to main content
      </a>

      {/* Persistent Top Status Bar */}
      <header className="flex flex-wrap items-center justify-between gap-3 border-b border-fv-border bg-[#0b0c10] px-4 py-2 text-xs">
        <div className="flex flex-wrap items-center gap-3">
          <div className="flex items-center gap-2 font-semibold tracking-wide text-fv-text">
            <Flame className="h-4 w-4 text-fv-danger" aria-hidden="true" />
            <span className="tracking-wider">FIREVISION</span>
            <span className="text-white/20">|</span>
            <span className="text-[11px] font-medium text-fv-muted">QNX SDP 8.0 Twin</span>
          </div>

          <StatusBadge
            tone="warning"
            label="SIMULATED DATA (SOFTWARE-ONLY)"
            className="font-semibold"
          />

          <span className="hidden text-fv-muted md:inline">
            Site <strong className="font-medium text-fv-text">{snapshot.building.name}</strong>
          </span>

          <span className="hidden font-mono tabular-nums text-fv-muted lg:inline">
            {snapshot.incidentId}
          </span>
        </div>

        <div className="flex flex-wrap items-center gap-2">
          {gatewayWarning && <StatusBadge tone="warning" label={gatewayWarning} />}
          <StatusBadge
            tone={feedTone}
            label={`Feed: ${snapshot.feedStatus} (${snapshot.feedAgeMs}ms)`}
          />
          <StatusBadge tone="info" label={`Mode: ${snapshot.sourceMode}`} />
          <span className="inline-flex items-center gap-1.5 rounded border border-fv-border bg-fv-secondary/80 px-2.5 py-0.5 text-[11px] text-fv-text">
            <ShieldCheck className="h-3.5 w-3.5 text-amber-500" aria-hidden="true" />
            Incident Commander
          </span>
        </div>
      </header>

      {/* Center Workspace Frame: Left Nav + Main */}
      <div className="flex min-h-0 flex-1 flex-col md:flex-row">
        <nav
          aria-label="Primary"
          className="flex shrink-0 flex-row gap-1 overflow-x-auto border-b border-fv-border bg-[#0b0c10] p-2 md:w-44 md:flex-col md:border-b-0 md:border-r"
        >
          {NAV_ITEMS.map(({ to, label, icon: Icon }) => (
            <NavLink
              key={to}
              to={to}
              end={to === '/'}
              className={({ isActive }) =>
                `flex min-h-[34px] items-center gap-2.5 rounded px-3 py-1.5 text-xs font-medium transition-colors ${
                  isActive
                    ? 'border-l-2 border-fv-primary bg-red-950/35 text-white'
                    : 'text-fv-muted hover:bg-white/[0.04] hover:text-fv-text'
                }`
              }
            >
              <Icon className="h-4 w-4 shrink-0" aria-hidden="true" />
              <span className="whitespace-nowrap">{label}</span>
            </NavLink>
          ))}
        </nav>

        <main
          id="main-content"
          tabIndex={-1}
          className="min-h-0 flex-1 overflow-y-auto p-2.5 focus:outline-none"
        >
          {children}
        </main>
      </div>

      {/* Persistent Bottom Replay Timeline */}
      <ReplayTimelineBar snapshot={snapshot} />
    </div>
  );
}
