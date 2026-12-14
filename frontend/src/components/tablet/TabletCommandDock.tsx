import { memo } from 'react';
import {
  Award,
  BarChart3,
  Box,
  FileText,
  HeartPulse,
  ListChecks,
  Map,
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

const DOCK_MODULES = [
  { id: 'decisions', label: 'Decisions', icon: ShieldAlert, enabled: true },
  { id: 'teams', label: 'Teams', icon: Users, enabled: true },
  { id: 'assignments', label: 'Assignments', icon: ListChecks, enabled: true },
  { id: 'resources', label: 'Resources', icon: Box, enabled: true },
  { id: 'medical', label: 'Medical', icon: HeartPulse, enabled: true },
  { id: 'communications', label: 'Communications', icon: Radio, enabled: true },
  { id: 'map', label: 'Map', icon: Map, enabled: true },
  { id: 'advisor', label: 'Advisor', icon: Radar, enabled: true },
  { id: 'objectives', label: 'Objectives', icon: Target, enabled: true },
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
  return (
    <nav
      aria-label="Commander Tablet Navigation Dock"
      className="border-t border-[#2b313d] bg-[#0e1015] px-2.5 py-2"
    >
      <div className="grid grid-cols-4 gap-1.5 sm:grid-cols-7">
        {DOCK_MODULES.map((mod) => {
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
              className={`relative flex flex-col items-center justify-center gap-1 rounded-sm border px-1.5 py-1.5 transition-colors focus-visible:outline focus-visible:outline-2 focus-visible:outline-blue-400 ${
                isActive
                  ? 'border-blue-500 bg-[#182235] text-white'
                  : mod.enabled
                    ? 'border-[#2c3442] bg-[#151821] text-gray-200 hover:border-blue-500/70'
                    : 'cursor-not-allowed border-[#262c37] bg-[#14171f] text-gray-400 opacity-75'
              }`}
            >
              <Icon
                className={`h-3.5 w-3.5 ${
                  mod.id === 'decisions' && pendingDecisionsCount > 0
                    ? 'animate-pulse text-amber-400'
                    : isActive
                      ? 'text-blue-400'
                      : 'text-gray-300'
                }`}
                aria-hidden="true"
              />
              <span className="truncate font-mono text-[9px] font-medium uppercase tracking-wide">
                {mod.label}
              </span>
              {badgeCount > 0 && (
                <span
                  className={`absolute right-1 top-1 rounded-sm px-1 font-mono text-[8px] font-bold text-white ${
                    mod.id === 'decisions'
                      ? 'bg-amber-600'
                      : mod.id === 'communications'
                        ? 'bg-red-600'
                        : 'bg-blue-600'
                  }`}
                >
                  {badgeCount}
                </span>
              )}
            </button>
          );
        })}
      </div>
    </nav>
  );
});
