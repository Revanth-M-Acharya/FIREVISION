import { memo, useState } from 'react';
import {
  Award,
  BarChart3,
  Box,
  FileText,
  HeartPulse,
  ListChecks,
  Map,
  MoreHorizontal,
  Radar,
  Radio,
  Settings,
  ShieldAlert,
  Target,
  Users
} from 'lucide-react';

export type TabletCenterModule =
  | 'map'
  | 'decisions'
  | 'advisor'
  | 'objectives'
  | 'analytics'
  | 'aar'
  | 'report'
  | 'teams'
  | 'assignments'
  | 'resources'
  | 'medical'
  | 'communications';

interface TabletCommandDockProps {
  readonly activeModule?: TabletCenterModule;
  readonly unreadRadioCount?: number;
  readonly activeTeamsCount?: number;
  readonly pendingDecisionsCount?: number;
  readonly activeObjectivesCount?: number;
  readonly onSelectModule?: (module: TabletCenterModule) => void;
}

const PRIMARY_MODULES = [
  { id: 'decisions', label: 'Decisions', icon: ShieldAlert, enabled: true },
  { id: 'map', label: 'Map', icon: Map, enabled: true },
  { id: 'teams', label: 'Teams', icon: Users, enabled: true },
  { id: 'communications', label: 'Communications', icon: Radio, enabled: true }
] as const;

const SECONDARY_MODULES = [
  { id: 'objectives', label: 'Objectives', icon: Target, enabled: true },
  { id: 'assignments', label: 'Assignments', icon: ListChecks, enabled: true },
  { id: 'resources', label: 'Resources', icon: Box, enabled: true },
  { id: 'medical', label: 'Medical', icon: HeartPulse, enabled: true },
  { id: 'advisor', label: 'Advisor', icon: Radar, enabled: true },
  { id: 'analytics', label: 'Analytics', icon: BarChart3, enabled: true },
  { id: 'aar', label: 'After Action Review', icon: Award, enabled: true },
  { id: 'report', label: 'Mission Report', icon: FileText, enabled: true },
  { id: 'settings', label: 'Settings', icon: Settings, enabled: false }
] as const;

export const TabletCommandDock = memo(function TabletCommandDock({
  activeModule = 'map',
  unreadRadioCount = 0,
  activeTeamsCount = 0,
  pendingDecisionsCount = 0,
  activeObjectivesCount = 0,
  onSelectModule
}: TabletCommandDockProps) {
  const [moreOpen, setMoreOpen] = useState(false);

  const renderDockButton = (mod: {
    readonly id: string;
    readonly label: string;
    readonly icon: typeof ShieldAlert;
    readonly enabled: boolean;
  }) => {
    const Icon = mod.icon;
    const isActive = mod.enabled && mod.id === activeModule;
    const badgeCount =
      mod.id === 'decisions'
        ? pendingDecisionsCount
        : mod.id === 'communications'
          ? unreadRadioCount
          : mod.id === 'teams'
            ? activeTeamsCount
            : mod.id === 'objectives'
              ? activeObjectivesCount
              : 0;
    return (
      <button
        key={mod.id}
        type="button"
        disabled={!mod.enabled}
        aria-disabled={!mod.enabled}
        aria-pressed={mod.enabled ? isActive : undefined}
        onClick={
          mod.enabled && onSelectModule
            ? () => onSelectModule(mod.id as TabletCenterModule)
            : undefined
        }
        title={mod.enabled ? `Switch to ${mod.label} view` : `${mod.label} — System Reserved`}
        className={`relative flex items-center justify-center gap-2 rounded px-3 py-2 text-xs font-medium transition-colors focus-visible:outline focus-visible:outline-2 focus-visible:outline-blue-400 ${
          isActive
            ? 'bg-blue-600 text-white'
            : mod.enabled
              ? 'bg-[#151821] text-gray-200 hover:bg-[#1b202c]'
              : 'cursor-not-allowed bg-[#12151c] text-gray-500 opacity-70'
        }`}
      >
        <Icon
          className={`h-4 w-4 shrink-0 ${
            mod.id === 'decisions' && pendingDecisionsCount > 0
              ? 'text-amber-300'
              : isActive
                ? 'text-white'
                : 'text-gray-300'
          }`}
          aria-hidden="true"
        />
        <span className="truncate">{mod.label}</span>
        {badgeCount > 0 && (
          <span
            className={`rounded-full px-1.5 py-0.5 font-mono text-[10px] font-bold text-white ${
              mod.id === 'decisions'
                ? 'bg-amber-600'
                : mod.id === 'communications'
                  ? 'bg-red-600'
                  : 'bg-blue-500'
            }`}
          >
            {badgeCount}
          </span>
        )}
      </button>
    );
  };

  return (
    <nav
      aria-label="Commander Tablet Navigation Dock"
      className="border-t border-[#232834] bg-[#0e1015] px-3 py-2"
    >
      {/* Primary Command Row */}
      <div className="grid grid-cols-5 gap-2">
        {PRIMARY_MODULES.map(renderDockButton)}
        <button
          type="button"
          aria-expanded={moreOpen}
          aria-label="More Tools"
          onClick={() => setMoreOpen((v) => !v)}
          className={`flex items-center justify-center gap-1.5 rounded px-3 py-2 text-xs font-medium transition-colors ${
            moreOpen ? 'bg-[#1d2536] text-white' : 'bg-[#151821] text-gray-300 hover:bg-[#1b202c]'
          }`}
        >
          <MoreHorizontal className="h-4 w-4" aria-hidden="true" />
          <span>More</span>
        </button>
      </div>

      {/* Collapsible Secondary Tools Drawer */}
      <div
        className={`grid grid-cols-3 gap-1.5 transition-all duration-150 sm:grid-cols-5 ${
          moreOpen ? 'mt-2 max-h-40 opacity-100' : 'max-h-0 overflow-hidden opacity-0'
        }`}
      >
        {SECONDARY_MODULES.map(renderDockButton)}
      </div>
    </nav>
  );
});
