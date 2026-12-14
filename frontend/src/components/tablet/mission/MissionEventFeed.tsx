import {
  Activity,
  AlertOctagon,
  AlertTriangle,
  Cpu,
  Flame,
  Info,
  Shield,
  Users
} from 'lucide-react';
import type { DynamicEventType, DynamicIncidentEvent } from './missionTypes';

interface MissionEventFeedProps {
  readonly events: readonly DynamicIncidentEvent[];
}

function eventIcon(type: DynamicEventType) {
  switch (type) {
    case 'CRITICAL':
      return AlertOctagon;
    case 'HAZARD':
      return Flame;
    case 'WARNING':
      return AlertTriangle;
    case 'QNX':
      return Cpu;
    case 'TEAM':
      return Users;
    case 'SYSTEM':
      return Shield;
    case 'MISSION':
      return Activity;
    case 'INFORMATION':
    default:
      return Info;
  }
}

function eventRowStyle(severity: DynamicIncidentEvent['severity']): string {
  switch (severity) {
    case 'CRITICAL':
      return 'border-red-700/80 bg-[#1a0d10] text-red-200';
    case 'HIGH':
      return 'border-amber-700/80 bg-[#19130b] text-amber-200';
    case 'WARNING':
      return 'border-amber-600/50 bg-[#14110b] text-amber-300';
    case 'INFO':
    default:
      return 'border-[#222833] bg-[#0b0d12] text-gray-200';
  }
}

export function MissionEventFeed({ events }: MissionEventFeedProps) {
  return (
    <section
      aria-label="Mission Event Feed"
      className="rounded-sm border border-[#2b313d] bg-[#101319] p-2.5 font-mono"
    >
      <div className="mb-1.5 flex items-center justify-between border-b border-[#1f242e] pb-1 text-[10px]">
        <span className="font-bold uppercase tracking-wider text-gray-200">
          Live Mission Event Feed
        </span>
        <span className="text-[8px] text-gray-400">NEWEST ON TOP ({events.length})</span>
      </div>

      <div className="max-h-[260px] space-y-1.5 overflow-y-auto pr-1">
        {events.map((ev) => {
          const Icon = eventIcon(ev.type);
          return (
            <div
              key={ev.id}
              className={`rounded-sm border px-2 py-1.5 text-[9px] ${eventRowStyle(ev.severity)}`}
            >
              <div className="flex flex-wrap items-center justify-between gap-2">
                <div className="flex items-center gap-1.5 font-bold">
                  <Icon className="h-3 w-3 shrink-0" aria-hidden="true" />
                  <span>[{ev.timestampLabel}]</span>
                  <span>{ev.type}</span>
                  <span className="text-gray-400">• {ev.location}</span>
                </div>
                <span className="rounded-sm border border-current/40 px-1 text-[8px] uppercase">
                  {ev.lifecycle}
                </span>
              </div>
              <div className="mt-0.5 text-[9px] opacity-95">{ev.description}</div>
              {ev.affectedTeams.length > 0 && (
                <div className="mt-0.5 text-[8px] text-gray-400">
                  Teams: {ev.affectedTeams.join(', ')}
                </div>
              )}
            </div>
          );
        })}
      </div>
    </section>
  );
}
