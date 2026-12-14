import {
  Activity,
  Bot,
  Box,
  ClipboardList,
  HeartPulse,
  Map,
  Radio,
  Settings,
  Target,
  Users
} from 'lucide-react';

export type TabletCenterModule = 'map' | 'communications';

interface TabletCommandDockProps {
  readonly activeModule?: TabletCenterModule;
  readonly unreadRadioCount?: number;
  readonly onSelectModule?: (module: TabletCenterModule) => void;
}

const DOCK_MODULES = [
  { id: 'teams', label: 'Teams', icon: Users, enabled: false },
  { id: 'robots', label: 'Robots', icon: Bot, enabled: false },
  { id: 'objectives', label: 'Objectives', icon: Target, enabled: false },
  { id: 'events', label: 'Events', icon: Activity, enabled: false },
  { id: 'communications', label: 'Communications', icon: Radio, enabled: true },
  { id: 'medical', label: 'Medical', icon: HeartPulse, enabled: false },
  { id: 'logs', label: 'Logs', icon: ClipboardList, enabled: false },
  { id: 'settings', label: 'Settings', icon: Settings, enabled: false },
  { id: 'map', label: 'Map', icon: Map, enabled: true },
  { id: 'resources', label: 'Resources', icon: Box, enabled: false }
] as const;

export function TabletCommandDock({
  activeModule = 'map',
  unreadRadioCount = 0,
  onSelectModule
}: TabletCommandDockProps) {
  return (
    <nav
      aria-label="Commander Tablet Modules (Placeholder Dock)"
      className="border-t border-[#2b313d] bg-[#0e1015] px-2.5 py-2"
    >
      <div className="grid grid-cols-5 gap-1.5 sm:grid-cols-10">
        {DOCK_MODULES.map((mod) => {
          const Icon = mod.icon;
          const isActive = mod.enabled && mod.id === activeModule;
          const showBadge = mod.id === 'communications' && unreadRadioCount > 0;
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
              title={
                mod.enabled
                  ? `Switch to ${mod.label} view`
                  : `${mod.label} module placeholder — interactive controls unlock in Phase 12.4+`
              }
              className={`relative flex flex-col items-center justify-center gap-1 rounded-sm border px-1.5 py-1.5 transition-colors ${
                isActive
                  ? 'border-blue-500 bg-[#182235] text-white'
                  : mod.enabled
                    ? 'border-[#2c3442] bg-[#151821] text-gray-200 hover:border-blue-500/70'
                    : 'cursor-not-allowed border-[#262c37] bg-[#14171f] text-gray-400 opacity-75'
              }`}
            >
              <Icon
                className={`h-3.5 w-3.5 ${isActive ? 'text-blue-400' : 'text-gray-300'}`}
                aria-hidden="true"
              />
              <span className="truncate font-mono text-[9px] font-medium uppercase tracking-wide">
                {mod.label}
              </span>
              {showBadge && (
                <span className="absolute right-1 top-1 rounded-sm bg-red-600 px-1 font-mono text-[8px] font-bold text-white">
                  {unreadRadioCount}
                </span>
              )}
            </button>
          );
        })}
      </div>
    </nav>
  );
}
