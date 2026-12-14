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

const DOCK_MODULES = [
  { id: 'teams', label: 'Teams', icon: Users },
  { id: 'robots', label: 'Robots', icon: Bot },
  { id: 'objectives', label: 'Objectives', icon: Target },
  { id: 'events', label: 'Events', icon: Activity },
  { id: 'communications', label: 'Communications', icon: Radio },
  { id: 'medical', label: 'Medical', icon: HeartPulse },
  { id: 'logs', label: 'Logs', icon: ClipboardList },
  { id: 'settings', label: 'Settings', icon: Settings },
  { id: 'map', label: 'Map', icon: Map },
  { id: 'resources', label: 'Resources', icon: Box }
] as const;

export function TabletCommandDock() {
  return (
    <nav
      aria-label="Commander Tablet Modules (Placeholder Dock)"
      className="border-t border-[#2b313d] bg-[#0e1015] px-2.5 py-2"
    >
      <div className="grid grid-cols-5 gap-1.5 sm:grid-cols-10">
        {DOCK_MODULES.map((mod) => {
          const Icon = mod.icon;
          return (
            <button
              key={mod.id}
              type="button"
              disabled
              aria-disabled="true"
              title={`${mod.label} module placeholder — interactive controls unlock in Phase 12.2+`}
              className="flex cursor-not-allowed flex-col items-center justify-center gap-1 rounded-sm border border-[#262c37] bg-[#14171f] px-1.5 py-1.5 text-gray-400 opacity-80"
            >
              <Icon className="h-3.5 w-3.5 text-gray-300" aria-hidden="true" />
              <span className="truncate font-mono text-[9px] font-medium uppercase tracking-wide text-gray-300">
                {mod.label}
              </span>
            </button>
          );
        })}
      </div>
    </nav>
  );
}
