import { useEffect, type ReactNode } from 'react';
import { NavLink, useLocation } from 'react-router-dom';
import {
  Activity,
  BarChart3,
  BookOpen,
  Clock,
  Eye,
  Flame,
  HardDrive,
  Info,
  Maximize2,
  Minimize2,
  Settings,
  ShieldCheck,
  Wind
} from 'lucide-react';
import { StatusBadge } from '../components/StatusBadge';
import { useFpsMonitor } from '../hooks/useFpsMonitor';
import { useKeyboardShortcuts } from '../hooks/useKeyboardShortcuts';
import { useUiStore } from '../state/useUiStore';
import type { DigitalTwinSnapshot } from '../types/snapshot';
import { formatUtcTimestamp } from '../utils/formatters';
import { ReplayTimelineBar } from '../widgets/ReplayTimelineBar';

interface CommandShellProps {
  readonly snapshot: DigitalTwinSnapshot;
  readonly gatewayWarning?: string;
  readonly children: ReactNode;
}

const NAV_ITEMS = [
  { to: '/', label: 'Command Center', icon: Activity },
  { to: '/tablet', label: 'Commander Tablet', icon: ShieldCheck },
  { to: '/blackbox', label: 'Black Box', icon: HardDrive },
  { to: '/analytics', label: 'Analytics', icon: BarChart3 },
  { to: '/guide', label: 'Guide', icon: BookOpen },
  { to: '/settings', label: 'Settings', icon: Settings },
  { to: '/about', label: 'About', icon: Info }
] as const;

export function CommandShell({ snapshot, gatewayWarning, children }: CommandShellProps) {
  useKeyboardShortcuts(snapshot.building.floors.map((f) => f.id));
  const { pathname } = useLocation();
  const isDashboard = pathname === '/';
  const fps = useFpsMonitor(true);
  const modelViewMode = useUiStore((s) => s.modelViewMode);
  const toggleModelViewMode = useUiStore((s) => s.toggleModelViewMode);
  const isFullscreen = useUiStore((s) => s.isFullscreen);
  const setIsFullscreen = useUiStore((s) => s.setIsFullscreen);

  useEffect(() => {
    const syncFs = () => {
      setIsFullscreen(Boolean(document.fullscreenElement));
    };
    document.addEventListener('fullscreenchange', syncFs);
    return () => document.removeEventListener('fullscreenchange', syncFs);
  }, [setIsFullscreen]);

  const handleToggleFullscreen = async () => {
    try {
      if (!document.fullscreenElement) {
        await document.documentElement.requestFullscreen();
        const kb = (
          navigator as Navigator & { keyboard?: { lock?: (keys: string[]) => Promise<void> } }
        ).keyboard;
        kb?.lock?.(['Escape']).catch(() => undefined);
      } else {
        await document.exitFullscreen();
      }
    } catch {
      setIsFullscreen(!isFullscreen);
    }
  };

  const feedTone =
    snapshot.feedStatus === 'Nominal'
      ? 'success'
      : snapshot.feedStatus === 'Degraded'
        ? 'warning'
        : 'danger';

  if (modelViewMode) {
    return (
      <div className="h-screen w-screen overflow-hidden bg-fv-bg text-fv-text">
        <main id="main-content" className="h-full w-full">
          {children}
        </main>
      </div>
    );
  }

  return (
    <div
      className={`flex h-screen flex-col overflow-hidden bg-fv-bg text-fv-text ${
        isFullscreen ? 'fv-fullscreen-active' : ''
      }`}
    >
      <a href="#main-content" className="skip-link visually-hidden">
        Skip to main content
      </a>

      {/* Persistent Top Status Bar */}
      <header className="flex flex-wrap items-center justify-between gap-2 border-b border-white/[0.06] bg-[#0b0c10] px-4 py-2 text-xs">
        <div className="flex min-w-0 items-center gap-2.5">
          <div className="flex shrink-0 items-center gap-2 font-semibold tracking-wide text-fv-text">
            <Flame className="h-4 w-4 text-fv-danger" aria-hidden="true" />
            <span className="tracking-wider">FIREVISION</span>
            <span className="text-white/20">|</span>
            <span className="text-[11px] font-medium text-fv-muted">QNX SDP 8.0 Twin</span>
          </div>

          <StatusBadge
            tone="warning"
            label="SIMULATED DATA (SOFTWARE-ONLY)"
            className="shrink-0 font-semibold"
          />

          <span
            className="hidden shrink-0 whitespace-nowrap text-fv-muted 2xl:inline"
            title={snapshot.building.name}
          >
            Site <strong className="font-medium text-fv-text">AMC-01</strong>
          </span>

          <span className="hidden shrink-0 font-mono tabular-nums text-fv-muted 2xl:inline">
            {snapshot.incidentId}
          </span>
        </div>

        <div className="flex shrink-0 items-center gap-1.5">
          {gatewayWarning && <StatusBadge tone="warning" label={gatewayWarning} />}
          <span
            className="hidden items-center gap-1 rounded border border-fv-border bg-fv-panel px-2 py-0.5 font-mono text-[11px] tabular-nums text-fv-muted 2xl:inline-flex"
            title="Simulated site meteorological reference"
          >
            <Wind className="h-3 w-3 text-fv-muted" aria-hidden="true" />
            WNW 6 kt • 21°C (Sim)
          </span>
          <span className="hidden items-center gap-1.5 rounded border border-fv-border bg-fv-panel px-2 py-0.5 font-mono text-[11px] tabular-nums text-fv-muted xl:inline-flex">
            <span className="text-emerald-400">{fps} FPS</span>
            <span className="text-white/20">•</span>
            <span>{snapshot.metrics.missionGenerationMs.toFixed(1)}ms</span>
          </span>
          <StatusBadge
            tone={feedTone}
            label={`Feed: ${snapshot.feedStatus} (${snapshot.feedAgeMs}ms)`}
          />
          <StatusBadge
            tone="info"
            label={`Mode: ${snapshot.sourceMode}`}
            className="hidden xl:inline-flex"
          />
          <button
            type="button"
            onClick={toggleModelViewMode}
            aria-label="Enter Model View"
            className="inline-flex min-h-[26px] items-center gap-1 rounded border border-fv-border bg-fv-secondary px-2 py-0.5 text-[11px] font-medium text-fv-text transition-colors hover:bg-white/10"
          >
            <Eye className="h-3 w-3 text-red-400" aria-hidden="true" />
            <span className="hidden md:inline">Model View</span>
          </button>
          <button
            type="button"
            onClick={() => void handleToggleFullscreen()}
            aria-pressed={isFullscreen}
            aria-label={isFullscreen ? 'Exit Fullscreen' : 'Enter Fullscreen'}
            className={`inline-flex min-h-[26px] items-center gap-1 rounded border px-2 py-0.5 text-[11px] font-medium transition-colors ${
              isFullscreen
                ? 'border-amber-500/60 bg-amber-950/50 text-amber-200'
                : 'border-fv-border bg-fv-secondary text-fv-text hover:bg-white/10'
            }`}
          >
            {isFullscreen ? (
              <Minimize2 className="h-3 w-3" aria-hidden="true" />
            ) : (
              <Maximize2 className="h-3 w-3" aria-hidden="true" />
            )}
            <span className="hidden xl:inline">{isFullscreen ? 'Exit FS' : 'Fullscreen'}</span>
          </button>
          <span className="hidden items-center gap-1 font-mono text-[11px] tabular-nums text-fv-muted 2xl:inline-flex">
            <Clock className="h-3 w-3" aria-hidden="true" />
            {formatUtcTimestamp(snapshot.timestampMs)}
          </span>
          <span className="hidden items-center gap-1.5 rounded border border-fv-border bg-fv-secondary/80 px-2.5 py-0.5 text-[11px] text-fv-text md:inline-flex">
            <ShieldCheck className="h-3.5 w-3.5 text-amber-500" aria-hidden="true" />
            Incident Commander
          </span>
        </div>
      </header>

      {/* Center Workspace Frame: Left Nav + Main */}
      <div className="flex min-h-0 min-w-0 flex-1 flex-col md:flex-row">
        <nav
          aria-label="Primary"
          className="flex shrink-0 flex-row gap-1 overflow-x-auto border-b border-white/[0.06] bg-[#0b0c10] p-2 md:w-40 md:flex-col md:border-b-0 md:border-r xl:w-44"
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
          className="min-h-0 min-w-0 flex-1 overflow-y-auto overflow-x-hidden p-3 focus:outline-none xl:p-4"
        >
          {children}
        </main>
      </div>

      {/* Persistent Bottom Replay Timeline (hidden on Dashboard to keep Story Bar as single transport) */}
      {!isDashboard && <ReplayTimelineBar snapshot={snapshot} />}
    </div>
  );
}
